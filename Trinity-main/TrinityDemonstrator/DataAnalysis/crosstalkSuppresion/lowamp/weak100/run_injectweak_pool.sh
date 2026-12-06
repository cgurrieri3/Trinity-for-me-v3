#!/bin/bash
# run_injectweak_pool.sh <host list> <outdir>   (2026-11-27, lowamp/weak100)
# Same physics as run_injectweak.sh: the model COPY in model/ (frozen 1201fe87 + AS_WEAKADC, md5 check against model_MD5SUMS.txt), library v1,
# scan_all, injectAllSignal.C, nice 10 / ionice idle-ish. Only the scheduling differs (user 2026-11-27: "can this pick up the extra cores when
# the rsync finishes"): the work is cut into ONE UNIT PER (host, class) and a dispatcher keeps <slots> units running, starting the next one
# whenever one ends, so the number of cores used can change while it runs. Results do not depend on the cut: the random stream is per
# (host, class) (../../allsignal/injection/README.txt, "chunking does not change results").
#
# Slots: the number in $OUT/work/slots if that file exists (change it at any time: echo 22 > $OUT/work/slots; rm it for the automatic rule);
#        otherwise POOL_BUSY (default 16) while a pull_newdata.sh is running on this machine, POOL_FREE (default 20) once none is.
# Order: the hosts of POOL_FIRST first (default ../../allsignal/injection/lists/hosts_20.txt = the 20 pilot hosts, so their rows can be checked
#        early against out/inj_pilot20_w100), then the rest by the list's cost column 5 (largest first); a host's classes one after the other.
# Compile once (work/build), then every unit loads that library (no ACLiC in the units -> no rebuild race).
# Kerberos (the container is on /projects): kinit -R every 4 h; no new unit starts while klist -s fails (logged once per outage).
# Per unit: work/logs/<tag>.log (ROOT output), work/logs/<tag>.time (wall s, max RSS kB), work/done/<tag> when it ended with status 0.
# Progress: work/progress.txt (rewritten every 20 s), work/driver.log (slots changes, failures, renewals).
# Resume: RESUME=1 with the same outdir skips units that have work/done/<tag> (failed units are rerun).
# Weak primaries: export AS_WEAKADC=<floor ADC> AS_WEAKLIB=<CrosstalkTemplates_weak.root> as for run_injectweak.sh; unset = 1201fe87.
# Run detached:
#   ( AS_WEAKADC=100 AS_WEAKLIB=CrosstalkTemplates_weak100.root setsid nohup ./run_injectweak_pool.sh hosts_250_44V.txt out/<name> \
#       > logs/<name>.out 2>&1 < /dev/null & )
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
EV=$(readlink -f "$1"); OUT=$(readlink -m "$2"); CL=${INJ_CLASSES:-MQUP}; export AS_VERBOSE=${AS_VERBOSE:-0}
BUSY=${POOL_BUSY:-16}; FREE=${POOL_FREE:-20}; FIRST=${POOL_FIRST:-$XT_ROOT/allsignal/injection/lists/hosts_20.txt}
SCAN=$XT_ROOT/allsignal/scan_all; LIB=$XT_ROOT/library/CrosstalkTemplates_v1.root; SRC=$PWD/model/allsignal/injection
{ [ -f "$EV" ] && [ -n "$2" ]; } || { echo "usage: run_injectweak_pool.sh <host list> <outdir>"; exit 1; }
[ -e "$OUT" ] && [ "${RESUME:-0}" != 1 ] && { echo "run_injectweak_pool.sh: $OUT already exists - give a new folder (or RESUME=1)"; exit 1; }
(cd model && md5sum -c --quiet ../model_MD5SUMS.txt) || { echo "run_injectweak_pool.sh: model/ differs from model_MD5SUMS.txt - stop"; exit 1; }
[ -n "${AS_WEAKADC:-}" ] && { [ -f "${AS_WEAKLIB:-}" ] || { echo "run_injectweak_pool.sh: AS_WEAKADC set but AS_WEAKLIB is not a file"; exit 1; }; }
klist -s 2>/dev/null || { echo "run_injectweak_pool.sh: no valid Kerberos ticket - kinit first"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
EXACT='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so")'
WORK=$OUT/work; mkdir -p "$WORK"/units "$WORK"/logs "$WORK"/done logs; T0=$(date +%s)
log(){ echo "$(date '+%F %T') $*" >> "$WORK/driver.log"; }
cp model_MD5SUMS.txt "$EV" "$0" "$WORK/"
echo "$(date '+%F %T') EV=$EV POOL busy $BUSY free $FREE first $FIRST classes $CL RESUME=${RESUME:-0} SCAN=$SCAN $(env | grep -E '^(AS|INJ)_' | sort | tr '\n' ' ')SRC=$SRC model md5 $(md5sum model/allsignal/CrosstalkRemoval.h | cut -c1-8) (model_MD5SUMS.txt)" >> "$OUT/settings.txt"

# ---- units: tag class night file entry (pilot hosts first, then cost column 5 largest first)
awk 'NR == FNR { if(!/^#/ && NF >= 3) first[$1 " " $2 " " $3] = 1; next }
     !/^#/ && NF >= 3 { k = $1 " " $2 " " $3; print ((k in first) ? 1 : 0), (NF >= 5 ? $5 : 1), $1, $2, $3 }' "$FIRST" "$EV" | sort -s -k1,1nr -k2,2gr > "$WORK/hosts_order.txt"
NH=$(wc -l < "$WORK/hosts_order.txt")
awk -v CL=$CL '{ for(j = 1; j <= length(CL); j++){ c = substr(CL, j, 1); printf "%s%04d %s %s %s %s\n", c, NR, c, $3, $4, $5 } }' "$WORK/hosts_order.txt" > "$WORK/units.txt"
mapfile -t U < "$WORK/units.txt"; N=${#U[@]}
log "$NH hosts x classes $CL -> $N units ($(awk '$1 == 1' "$WORK/hosts_order.txt" | wc -l) pilot hosts first)"

# ---- compile once
BD=$WORK/build; mkdir -p "$BD"
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$EXACT" -e "gSystem->SetBuildDir(\"$BD\", kTRUE)" -e ".L $SRC/injectAllSignal.C+" > "$WORK/compile.log" 2>&1
SO=$(ls "$BD"/injectAllSignal_C.so 2>/dev/null)
[ -n "$SO" ] || { log "compile FAILED (work/compile.log)"; echo "compile failed, see $WORK/compile.log"; exit 1; }
log "compiled $SO"

# ---- dispatcher
slots(){ local s; s=$(cat "$WORK/slots" 2>/dev/null); if [[ $s =~ ^[0-9]+$ ]]; then echo $s; elif pgrep -f pull_newdata.sh > /dev/null; then echo $BUSY; else echo $FREE; fi; }
declare -A PIDS; next=0; lastRenew=$(date +%s); lastS=""; krbDown=0
launch(){ local t=$1 c=$2 n=$3 file=$4 e=$5; local L=$WORK/units/$t.txt f=$SCAN/nights/$3/events.root
  echo "$n $file $e" > "$L"; [ -f "$f" ] || { log "MISSING $f ($t)"; return; }; echo "$f" > "$L.files"
  ( INJ_CLASSES=$c nice -n 10 ionice -c2 -n7 /usr/bin/time -f "%e s wall, %M kB max RSS" -o "$WORK/logs/$t.time" \
      apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$EXACT" -e "gSystem->Load(\"$SO\")" \
      -e "injectAllSignal(\"$L.files\",\"$L\",\"$OUT\",\"$LIB\",\"_$t\")" > "$WORK/logs/$t.log" 2>&1 && touch "$WORK/done/$t" ) &
  PIDS[$t]=$!; }
while :; do
  for t in "${!PIDS[@]}"; do kill -0 ${PIDS[$t]} 2> /dev/null && continue; wait ${PIDS[$t]}; [ -e "$WORK/done/$t" ] || log "FAILED $t (work/logs/$t.log)"; unset "PIDS[$t]"; done
  now=$(date +%s); if (( now - lastRenew > 14400 )); then if kinit -R 2>> "$WORK/driver.log"; then log "kinit -R ok"; else log "kinit -R FAILED"; fi; lastRenew=$now; fi
  S=$(slots); [ "$S" != "$lastS" ] && log "slots $S"; lastS=$S
  while (( ${#PIDS[@]} < S && next < N )); do
    read -r t c n file e <<< "${U[$next]}"
    [ -e "$WORK/done/$t" ] && { next=$((next + 1)); continue; }
    if ! klist -s 2> /dev/null; then (( krbDown )) || log "no valid Kerberos ticket - holding new units"; krbDown=1; break; fi
    (( krbDown )) && log "Kerberos ticket valid again"; krbDown=0
    launch $t $c $n $file $e; next=$((next + 1))
  done
  echo "$(date '+%F %T') running ${#PIDS[@]} of $S slots, started $next of $N units, done $(ls "$WORK/done" | wc -l), elapsed $(( ($(date +%s) - T0)/60 )) min" > "$WORK/progress.txt"
  (( next >= N && ${#PIDS[@]} == 0 )) && break
  sleep 20
done
log "all units ended ($(( ($(date +%s) - T0)/60 )) min); merging"

# ---- merge + report (as run_injectweak.sh)
F=$(ls "$OUT"/injections_*.txt | head -1)
{ grep '^#' "$F"; cat "$OUT"/injections_*.txt | grep -v '^#' | sort -k1,1 -k2,2 -k15,15n; } > "$OUT/injections.txt"
{ echo "# label class reason"; cat "$OUT"/skipped_*.txt | grep -v '^#' | sort; } > "$OUT/skipped.txt"
NC=${#CL}; NF=$(( N - $(ls "$WORK/done" | wc -l) ))
{ echo "# run_injectweak_pool.sh report $(date '+%F %T'), wall $(( ($(date +%s) - T0)/60 )) min, $NH hosts, classes $CL, $N units"
  echo "rows: $(grep -vc '^#' "$OUT/injections.txt") (expected <= $(( NH * NC * ${INJ_NAMP:-10} )))"
  for ((i = 0; i < NC; i++)); do c=${CL:$i:1}; echo "  class $c: $(grep -v '^#' "$OUT/injections.txt" | awk -v c=$c '$2 == c' | wc -l) rows"; done
  echo "skipped: $(grep -vc '^#' "$OUT/skipped.txt")"; grep -v '^#' "$OUT/skipped.txt" | awk '{print $2, $3}' | sort | uniq -c | sed 's/^/  /'
  echo "units not done (failed or missing input): $NF$( (( NF )) && echo ' -> rerun with RESUME=1' )"
  echo "unit end lines: $(cat "$WORK"/logs/*.log | grep -c '^injectAllSignal: [0-9]* hosts,')"
  echo "CHECK inject FAIL lines: $(cat "$WORK"/logs/*.log | grep -c 'CHECK inject FAIL:'); CHECK inject ok lines: $(cat "$WORK"/logs/*.log | grep -c 'CHECK inject ok:') (only with INJ_VERBOSE 1)"
  echo "error / warning lines: $(cat "$WORK"/logs/*.log | grep -ci 'error\|warning')"
  echo "unit max RSS: $(cat "$WORK"/logs/*.time | grep 'max RSS' | awk '{print $4}' | sort -n | awk '{v[NR] = $1} END{printf "median %.0f MB, max %.0f MB", v[int((NR + 1)/2)]/1024, v[NR]/1024}')"
  echo "model CPU seconds (sum of sec1 + one sec0 per host and class): $(grep -v '^#' "$OUT/injections.txt" | awk '{print $1, $2, $(NF-2), $(NF-1)}' | awk '{s1 += $4; k = $1 " " $2; if(!(k in s0)){s0[k] = $3; t0 += $3}} END{printf "%.0f (%.2f CPU-h)", s1 + t0, (s1 + t0)/3600}')"
} > "$WORK/report.txt"
cat "$WORK/report.txt" | tee -a "$WORK/driver.log"
date > "$OUT/DONE"
