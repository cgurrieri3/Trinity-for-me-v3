#!/bin/bash
# run_batchAllSignal.sh <event list> <outdir> [workers] [scan dir] [pages] [pdfs]  (2026-11-15, plan i-have-updates-on-dreamy-rain 1.2 / R5 / R7):
# the parallel driver for applyAllSignal.C (= ../multisiab/run_batchMultiSIAB.sh, changes marked NEW). The event list ("night file entry
# [group]", '#' lines skipped) is put in time order (night, file, entry); NEW: events are dealt ROUND-ROBIN to <workers> chunks (default 8),
# so slow events (flashes: every pixel a primary, 16 stages per SIAB) spread over the workers; each chunk keeps time order. Each chunk runs
# applyAllSignal.C on its own (build dir work/build_chunk_XX, tag _chunk_XX, log work/chunk_XX.log), all at the same time.
# Then the chunk tables are merged in time order: <outdir>/applied_summary.txt, siabs.txt, quadrants.txt (chunk files kept in
# work/chunk_tables/). With pages 1 + pdfs 1 (default) the per-event PDFs are merged, one file per page kind, events in time order:
#   <name>_camera.pdf, _quadrant.pdf (quadrant_Q*), _fit.pdf (fit_S*), _K.pdf (per SIAB ksum_S<s> then krecv_S<s>),
#   _Kquad.pdf (per quadrant kquad_Q<q> then krecv_Q<q>); <name> = the outdir's last folder name. index.txt = per event the first page in each.
# Settings: the model's AS_* environment variables (CrosstalkRemoval.h header; defaults = the PI's method), AS_VERBOSE (default 1).
# The outdir must not exist (results are never overwritten). Run detached, e.g.
#   ( setsid nohup ./run_batchAllSignal.sh lists/devset.txt devset 12 > ../logs/allsignal/batch_devset_nohup.out 2>&1 < /dev/null & )
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/allsignal; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
EV=$1; OUT=$2; W=${3:-8}; SCAN=${4:-scan_all}; PAGES=${5:-1}; PDFS=${6:-1}; VERB=${AS_VERBOSE:-1}; MERGE=${BATCH_MERGE:-1}    # BATCH_MERGE 0 (R7 cosmic, 2026-11-15): skip the merged PDFs + index.txt (per-event pages unchanged)
{ [ -f "$EV" ] && [ -n "$OUT" ]; } || { echo "usage: run_batchAllSignal.sh <event list> <outdir> [workers] [scan dir] [pages] [pdfs]"; exit 1; }
[ -e "$OUT" ] && { echo "run_batchAllSignal.sh: $OUT already exists - give a new folder (results are never overwritten)"; exit 1; }
klist -s 2>/dev/null || { echo "run_batchAllSignal.sh: no valid Kerberos ticket (the container is on /projects) - kinit first"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
NAME=$(basename "$OUT"); WORK=$OUT/work; T0=$(date +%s)
mkdir -p "$WORK" $LOGS
awk '!/^#/ && NF >= 3 {print $1, $2, $3}' "$EV" | sort -k1,1 -k2,2 -k3,3n | uniq > "$WORK/events.txt"
cp "$EV" "$WORK/eventlist_input.txt"
N=$(wc -l < "$WORK/events.txt"); [ "$W" -gt "$N" ] && W=$N
echo "$(date '+%F %T') VERBOSE=$VERB PAGES=$PAGES PDFS=$PDFS MERGE=$MERGE SCAN=$SCAN EV=$EV ($N events) WORKERS=$W $(env | grep '^AS_' | sort | tr '\n' ' ')md5 applyAllSignal.C $(md5sum applyAllSignal.C | cut -c1-8) CrosstalkRemoval.h $(md5sum CrosstalkRemoval.h | cut -c1-8) AllSignalPages.h $(md5sum AllSignalPages.h | cut -c1-8) fitNsource.h $(md5sum ../multiprimary/fitNsource.h | cut -c1-8)" >> "$OUT/settings.txt"
echo "$(date '+%F %T') $N events, $W workers -> $OUT" | tee "$WORK/driver.log"
for ((k = 0; k < W; k++)); do awk -v W=$W -v k=$k '(NR - 1) % W == k' "$WORK/events.txt" > "$WORK/chunk_$(printf %02d $k)"; done    # NEW: round-robin
cp applyAllSignal.C CrosstalkRemoval.h AllSignalPages.h ../multiprimary/fitNsource.h ../twoprimary/fit2primary.h run_batchAllSignal.sh "$WORK/"
for c in "$WORK"/chunk_??; do k=$(basename $c)
  awk '{print $1}' $c | sort -u | while read n; do f=$SCAN/nights/$n/events.root; [ -f $f ] || f=$SCAN/nights/$n/sources.root; [ -f $f ] && echo $f || echo "$(date '+%F %T') MISSING $SCAN/nights/$n" | tee -a "$WORK/driver.log" >&2; done > $c.files
  mkdir -p "$WORK/build_$k"
  ( nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q \
      -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
      -e "gSystem->SetBuildDir(\"$WORK/build_$k\", kTRUE)" \
      -e ".x applyAllSignal.C+(\"$c.files\",\"$c\",\"$OUT\",$PAGES,$VERB,\"../library/CrosstalkTemplates_v1.root\",$PDFS,\"_$k\")" \
      2>&1 | grep -v "Info in <TCanvas::Print>" > $c.log ) &
done
wait
echo "$(date '+%F %T') corrections done ($(( ($(date +%s) - T0)/60 )) min); merging" | tee -a "$WORK/driver.log"

# ---- tables in time order (as run_batchMultiSIAB.sh)
mkdir -p "$WORK/chunk_tables"
for t in applied_summary siabs quadrants; do ls "$OUT"/${t}_chunk_??.txt > /dev/null 2>&1 || continue
  head -1 $(ls "$OUT"/${t}_chunk_??.txt | head -1) > "$OUT/$t.txt"; mv "$OUT"/${t}_chunk_??.txt "$WORK/chunk_tables/"; done
if [ -f "$OUT/applied_summary.txt" ]; then
  awk 'NR == FNR {r[$1" "$2" "$3] = FNR; next} !/^#/ {print r[$2" "$3" "$4], $0}' "$WORK/events.txt" "$WORK"/chunk_tables/applied_summary_chunk_??.txt \
    | sort -k1,1n | cut -d' ' -f2- >> "$OUT/applied_summary.txt"
  for t in siabs quadrants; do [ -f "$OUT/$t.txt" ] || continue
    awk 'NR == FNR {if(!/^#/) r[$1] = ++i; next} !/^#/ {print r[$1], ++j, $0}' "$OUT/applied_summary.txt" "$WORK"/chunk_tables/${t}_chunk_??.txt \
      | sort -k1,1n -k2,2n | cut -d' ' -f3- >> "$OUT/$t.txt"; done
fi
NW=$(grep -vc '^#' "$OUT/applied_summary.txt" 2>/dev/null || echo 0)

# ---- merged PDFs + index.txt (first page of each event in each; 0 = no such page)
if [ "$PAGES" != 0 ] && [ "$PDFS" != 0 ] && [ "$MERGE" != 0 ] && [ "$NW" -gt 0 ]; then
  echo "# page label night file entry camera_page quadrant_page fit_page K_page Kquad_page (in ${NAME}_camera.pdf, _quadrant.pdf, _fit.pdf, _K.pdf, _Kquad.pdf; 0 = no such page)" > "$OUT/index.txt"
  for k in camera quadrant fit K Kquad; do : > "$WORK/pdf_$k.txt"; done
  awk '!/^#/{print $1, $2, $3, $4}' "$OUT/applied_summary.txt" | while read l n f e; do d=$OUT/event_$l; row="$l $n $f $e"
    for k in camera quadrant fit K Kquad; do
      case $k in camera) fl=$(ls $d/camera_before_after.pdf 2>/dev/null);; quadrant) fl=$(LC_ALL=C ls $d/quadrant_Q*.pdf 2>/dev/null);; fit) fl=$(LC_ALL=C ls $d/fit_S*.pdf 2>/dev/null);;
        K) fl=$(for s in $(LC_ALL=C ls $d/ksum_S*.pdf 2>/dev/null); do echo $s; r=${s/ksum_S/krecv_S}; [ -f $r ] && echo $r; done);;
        Kquad) fl=$(for s in $(LC_ALL=C ls $d/kquad_Q*.pdf 2>/dev/null); do echo $s; r=${s/kquad_Q/krecv_Q}; [ -f $r ] && echo $r; done);; esac
      first=$(( $(wc -l < "$WORK/pdf_$k.txt") + 1 )); [ -n "$fl" ] || first=0; [ -n "$fl" ] && echo "$fl" >> "$WORK/pdf_$k.txt"; row="$row $first"; done
    echo "$row"; done | awk '{print NR, $0}' >> "$OUT/index.txt"
  for k in camera quadrant fit K Kquad; do [ -s "$WORK/pdf_$k.txt" ] || continue
    pdfunite $(cat "$WORK/pdf_$k.txt") "$OUT/${NAME}_$k.pdf" && echo "$(date '+%F %T') ${NAME}_$k.pdf $(wc -l < "$WORK/pdf_$k.txt") pages" | tee -a "$WORK/driver.log"; done
fi

# ---- report
MISS=$(awk 'NR == FNR {if(!/^#/) w[$2" "$3" "$4] = 1; next} !(($1" "$2" "$3) in w)' "$OUT/applied_summary.txt" "$WORK/events.txt" 2>/dev/null | wc -l)
ERR=$(cat "$WORK"/chunk_??.log | grep -i 'error\|segmentation\|break' | grep -vc 'no primaries')
WARN=$(cat "$WORK"/chunk_??.log | grep -c '^WARNING')
echo "$(date '+%F %T') DONE $NAME: $N events listed, $NW written, $MISS not written, $(ls -d "$OUT"/event_* 2>/dev/null | wc -l) event folders; error lines in chunk logs: $ERR, WARNING lines: $WARN; $(du -sh "$OUT" | cut -f1); $(( ($(date +%s) - T0)/60 )) min" | tee -a "$WORK/driver.log"
cp "$WORK/driver.log" "$LOGS/batch_${NAME}.log"
touch "$OUT/DONE"
