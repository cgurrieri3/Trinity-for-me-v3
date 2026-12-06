#!/bin/bash
# census_run5to4.sh (2026-11-23, DECISIONS 113 "always converting 5 down to 4"): for the pixels WITHOUT a run-4 template in library v1, the
# build events v1 left out only for a floor run > 4 (library/PrimaryPixel<NNN>/data/response_sat/floorrun_over_max.txt, column 5 = build)
# = what the builder switch SAT_RUN5TO4=1 would add to their run 4 today -> run5to4_census.txt
L=$(dirname "$(readlink -f "$0")")/../../library
for d in $L/PrimaryPixel*/data/response_sat; do
  ls $d | grep -q 'run4' && continue
  f=$d/floorrun_over_max.txt; [ -f $f ] && grep -v '^#' $f | awk '$5 == "build"' | wc -l || echo 0
done | awk '{n++; s+=$1; if($1>=1)a++; if($1>=10)b++} END{printf "run5to4 pixels_without_run4 %d build_events_run5plus %d pixels_with_1plus %d pixels_with_10plus %d\n", n, s, a, b}'
