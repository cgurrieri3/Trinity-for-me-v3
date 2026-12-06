#!/bin/bash
# run_batchInject.sh <host list> <outdir> [workers, default 16] [scan dir]  (2026-11-17, plan ~/.claude/plans/okay-create-a-plan-soft-reef.md step 2/3):
# parallel driver for injectAllSignal.C. Work is split BY CLASS (INJ_CLASSES, default MQUP): workers/#classes chunks per class; inside a class the
# hosts are dealt slowest-first (list column 5 = the R7 run time, LPT: next host to the least-loaded chunk), so slow events spread out. Each chunk =
# one root process (build dir work/build_<c><k>, tag _<c><k>, log work/chunk_<c><k>.log) writing injections_<c><k>.txt, skipped_<c><k>.txt,
# traces_<c><k>.root. At the end: injections.txt + skipped.txt merged (rows sorted by label, class, slot), work/report.txt, DONE.
# The random draws are per (host, class), so the result does not depend on the chunking. Settings INJ_* / AS_* (AS_VERBOSE default 0).
# INJ_SRC (2026-11-24) = the folder holding injectAllSignal.C, default . ; frozen_1201fe87/allsignal/injection = the model as batch250 ran it
# (master ../CrosstalkRemoval.h moved on). The md5 check is on INJ_SRC/../CrosstalkRemoval.h.
# The outdir must not exist. Run detached:  ( setsid nohup ./run_batchInject.sh lists/hosts_20.txt pilot20 16 > logs/batch_pilot20_nohup.out 2>&1 < /dev/null & )
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
EV=$1; OUT=$2; W=${3:-16}; SCAN=${4:-../scan_all}; CL=${INJ_CLASSES:-MQUP}; export AS_VERBOSE=${AS_VERBOSE:-0}
{ [ -f "$EV" ] && [ -n "$OUT" ]; } || { echo "usage: run_batchInject.sh <host list> <outdir> [workers] [scan dir]"; exit 1; }
[ -e "$OUT" ] && { echo "run_batchInject.sh: $OUT already exists - give a new folder (results are never overwritten)"; exit 1; }
SRC=$(readlink -f "${INJ_SRC:-.}")
M=$(md5sum $SRC/../CrosstalkRemoval.h | cut -c1-8); [ "$M" = 1201fe87 ] || { echo "run_batchInject.sh: CrosstalkRemoval.h md5 $M, not the frozen 1201fe87 - stop"; exit 1; }
klist -s 2>/dev/null || { echo "run_batchInject.sh: no valid Kerberos ticket (the container is on /projects) - kinit first"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
WORK=$OUT/work; mkdir -p "$WORK" logs; T0=$(date +%s)
NC=${#CL}; WC=$(( W / NC )); [ $WC -lt 1 ] && WC=1
awk '!/^#/ && NF >= 3 {print $1, $2, $3, (NF >= 5 ? $5 : 1)}' "$EV" | sort -k4,4gr > "$WORK/hosts_by_cost.txt"
NH=$(wc -l < "$WORK/hosts_by_cost.txt")
cp $SRC/injectAllSignal.C $SRC/../CrosstalkRemoval.h $SRC/../../multiprimary/fitNsource.h $SRC/../../twoprimary/fit2primary.h run_batchInject.sh "$EV" "$WORK/"
echo "$(date '+%F %T') EV=$EV ($NH hosts) WORKERS=$W classes $CL ($WC chunks each) SCAN=$SCAN $(env | grep -E '^(AS|INJ)_' | sort | tr '\n' ' ')SRC=$SRC md5 injectAllSignal.C $(md5sum $SRC/injectAllSignal.C | cut -c1-8) CrosstalkRemoval.h $M fitNsource.h $(md5sum $SRC/../../multiprimary/fitNsource.h | cut -c1-8) fit2primary.h $(md5sum $SRC/../../twoprimary/fit2primary.h | cut -c1-8)" >> "$OUT/settings.txt"
# LPT: slowest host first to the chunk with the least load (load = R7 seconds + 1)
awk -v K=$WC '{ b = 0; for(k = 1; k < K; k++) if(L[k] < L[b]) b = k; L[b] += $4 + 1; print b, $1, $2, $3 }' "$WORK/hosts_by_cost.txt" > "$WORK/assign.txt"
echo "$(date '+%F %T') $NH hosts x classes $CL -> $(( NC * WC )) chunks" | tee "$WORK/driver.log"
for ((i = 0; i < NC; i++)); do c=${CL:$i:1}
  for ((k = 0; k < WC; k++)); do t=${c}$(printf %02d $k); L=$WORK/hosts_$t.txt
    awk -v k=$k '$1 == k {print $2, $3, $4}' "$WORK/assign.txt" | sort -k1,1 -k2,2 -k3,3n > $L; [ -s $L ] || continue
    awk '{print $1}' $L | sort -u | while read n; do f=$SCAN/nights/$n/events.root; [ -f $f ] && echo $f || echo "$(date '+%F %T') MISSING $f" | tee -a "$WORK/driver.log" >&2; done > $L.files
    mkdir -p "$WORK/build_$t"
    ( INJ_CLASSES=$c nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q \
        -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
        -e "gSystem->SetBuildDir(\"$WORK/build_$t\", kTRUE)" \
        -e ".x $SRC/injectAllSignal.C+(\"$L.files\",\"$L\",\"$OUT\",\"../../library/CrosstalkTemplates_v1.root\",\"_$t\")" > "$WORK/chunk_$t.log" 2>&1 ) &
  done
done
wait
echo "$(date '+%F %T') chunks done ($(( ($(date +%s) - T0)/60 )) min); merging" | tee -a "$WORK/driver.log"
F=$(ls "$OUT"/injections_*.txt | head -1)
{ grep '^#' "$F"; cat "$OUT"/injections_*.txt | grep -v '^#' | sort -k1,1 -k2,2 -k15,15n; } > "$OUT/injections.txt"
{ echo "# label class reason"; cat "$OUT"/skipped_*.txt | grep -v '^#' | sort; } > "$OUT/skipped.txt"
{ echo "# run_batchInject.sh report $(date '+%F %T'), wall $(( ($(date +%s) - T0)/60 )) min, $NH hosts, classes $CL"
  echo "rows: $(grep -vc '^#' "$OUT/injections.txt") (expected <= $(( NH * NC * ${INJ_NAMP:-10} )))"
  for ((i = 0; i < NC; i++)); do c=${CL:$i:1}; echo "  class $c: $(grep -v '^#' "$OUT/injections.txt" | awk -v c=$c '$2 == c' | wc -l) rows"; done
  echo "skipped: $(grep -vc '^#' "$OUT/skipped.txt")"; grep -v '^#' "$OUT/skipped.txt" | awk '{print $2, $3}' | sort | uniq -c | sed 's/^/  /'
  echo "chunk end lines:"; grep -h "^injectAllSignal: [0-9]" "$WORK"/chunk_*.log | sed 's/^/  /'
  echo "CHECK inject FAIL lines: $(cat "$WORK"/chunk_*.log | grep -c 'CHECK inject FAIL:'); CHECK inject ok lines: $(cat "$WORK"/chunk_*.log | grep -c 'CHECK inject ok:') (only with INJ_VERBOSE 1)"
  echo "error / warning lines: $(cat "$WORK"/chunk_*.log | grep -ci 'error\|warning')"
  echo "model CPU seconds (sum of sec1 + one sec0 per host and class): $(grep -v '^#' "$OUT/injections.txt" | awk '{print $1, $2, $(NF-2), $(NF-1)}' | awk '{s1 += $4; k = $1 " " $2; if(!(k in s0)){s0[k] = $3; t0 += $3}} END{printf "%.0f (%.2f CPU-h)", s1 + t0, (s1 + t0)/3600}')"
} > "$WORK/report.txt"
cat "$WORK/report.txt" | tee -a "$WORK/driver.log"
date > "$OUT/DONE"
