#!/bin/bash
# regress.sh <base run> <new run>  (2026-11-20, DECISIONS 110): AS_CYCLESTOP 0 must reproduce the model before the 2-cycle stop (47ade9fe).
# Per event: pixels.txt, rounds.txt, camera_pe.txt and the non-# lines of summary.txt identical; tables: siabs.txt, quadrants.txt identical,
# applied_summary.txt identical except column 16 (seconds). Prints one line per file kind: identical / differing count.
B=$1; N=$2
{ [ -d "$B" ] && [ -d "$N" ]; } || { echo "usage: regress.sh <base run> <new run>"; exit 1; }
for k in pixels rounds camera_pe summary; do same=0; diff=0; miss=0
  for d in "$B"/event_*; do e=$(basename $d); f=$d/$k.txt; g=$N/$e/$k.txt
    [ -f "$g" ] || { miss=$((miss+1)); continue; }
    if [ $k = summary ]; then cmp -s <(grep -v '^#' $f) <(grep -v '^#' $g); else cmp -s $f $g; fi && same=$((same+1)) || { diff=$((diff+1)); echo "  DIFF $e/$k.txt"; }
  done; echo "$k.txt: $same identical, $diff differ, $miss missing in new"; done
for t in siabs quadrants; do cmp -s "$B/$t.txt" "$N/$t.txt" && echo "$t.txt: identical" || echo "$t.txt: DIFFER"; done
cmp -s <(awk '{$16 = ""; print}' "$B/applied_summary.txt") <(awk '{$16 = ""; print}' "$N/applied_summary.txt") \
  && echo "applied_summary.txt: identical except seconds" || echo "applied_summary.txt: DIFFER (beyond seconds)"
