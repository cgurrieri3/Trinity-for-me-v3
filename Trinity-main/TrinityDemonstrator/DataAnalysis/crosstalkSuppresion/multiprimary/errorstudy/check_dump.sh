#!/bin/bash
# check_dump.sh (Opus, 2026-11-10): the dump re-runs must reproduce the step-4 result files exactly.
#   errorstudy/rerun_v4   (MP_ITERDROP 0) vs pages_v4       (the result, code 79841f8b)
#   errorstudy/rerun_iter (MP_ITERDROP 1) vs pages_v3_iter  (error-study comparison only, code 343ca95c)
# Per event folder (same primaryM/event_<label> path): summary.txt without its line-1 date, camera_pe.txt, iterdrop.txt (iter only) and the
# index.txt rows without the page number. Output: errorstudy/check_dump.txt
cd "$(dirname "$(readlink -f "$0")")/.." || exit 1
{ echo "# $(date '+%F %T') check_dump.sh"
for pair in "rerun_v4 pages_v4" "rerun_iter pages_v3_iter"; do set -- $pair; A=errorstudy/$1; B=$2
  na=$(find $A -mindepth 2 -maxdepth 2 -type d -name 'event_*' | wc -l); nb=$(find $B -mindepth 2 -maxdepth 2 -type d -name 'event_*' | wc -l)
  bad=0; nf=0
  for d in $(cd $A && ls -d primary*/event_*); do
    for f in summary.txt camera_pe.txt iterdrop.txt; do [ -f $B/$d/$f ] || [ -f $A/$d/$f ] || continue; nf=$((nf+1))
      if [ $f = summary.txt ]; then cmp -s <(sed '1s/^# applytemplatesNsource.C [0-9-]* [0-9:]*\.//' $A/$d/$f) <(sed '1s/^# applytemplatesNsource.C [0-9-]* [0-9:]*\.//' $B/$d/$f) || { bad=$((bad+1)); echo "  DIFF $B/$d/$f"; }
      elif [ $f = iterdrop.txt ]; then cmp -s <(tail -n +2 $A/$d/$f) <(tail -n +2 $B/$d/$f) || { bad=$((bad+1)); echo "  DIFF $B/$d/$f"; }
      else cmp -s $A/$d/$f $B/$d/$f || { bad=$((bad+1)); echo "  DIFF $B/$d/$f"; }; fi; done; done
  ia=$(cat $A/primary*/index.txt | grep -v '^#' | cut -d' ' -f2- | sort | md5sum | cut -c1-8); ib=$(cat $B/primary*/index.txt | grep -v '^#' | cut -d' ' -f2- | sort | md5sum | cut -c1-8)
  echo "$1 vs $2: event folders $na vs $nb; $nf result files compared, $bad differ; index rows md5 $ia vs $ib ($( [ $ia = $ib ] && echo identical || echo DIFFERENT))"
done; } > errorstudy/check_dump.txt 2>&1
cat errorstudy/check_dump.txt | tail -5
