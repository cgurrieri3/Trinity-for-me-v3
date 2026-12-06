#!/bin/bash
# check_scan.sh [NEW] [OLD]  (2026-11-14, plan step 1.4c / R3): the new scan vs multisiab/scan_all, night by night.
#  1 old counts.txt lines (all but '#', NEW*, new_*, forced*) identical;  2 candidates.txt columns 1-29 identical;
#  3 totals: events_read 1,946,413, files_unreadable 612, forced_stored == forced_listed == 7097 (lists/forced_old.txt);
#  4 (CMP=1) every scan_all stored event in the new events.root with identical raw traces + old branches (cmp_events.C).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
NEW=${1:-scan_all}; OLD=${2:-../multisiab/scan_all}; CMP=${CMP:-1}
cd "$(dirname "$(readlink -f "$0")")"
RE=$XT_SIF
[ -f $NEW/DONE ] || echo "WARNING: $NEW/DONE missing"
nO=$(ls $OLD/nights | wc -l); nN=$(ls $NEW/nights/*/counts.txt 2>/dev/null | wc -l); echo "nights: old $nO, new with counts.txt $nN"
bc=0; bk=0; for d in $OLD/nights/*/; do n=$(basename $d)
  diff -q <(grep -v "^#" $d/counts.txt) <(grep -v "^#\|^NEW\|^new_\|^forced" $NEW/nights/$n/counts.txt 2>/dev/null) > /dev/null || { bc=$((bc+1)); echo "COUNTS DIFFER $n"; }
  diff -q <(grep -v "^#" $d/candidates.txt) <(grep -v "^#" $NEW/nights/$n/candidates.txt 2>/dev/null | cut -d' ' -f1-29) > /dev/null || { bk=$((bk+1)); echo "CANDIDATES DIFFER $n"; }
done; echo "old counts lines differ: $bc nights; candidates cols 1-29 differ: $bk nights"
cat $NEW/nights/*/counts.txt | awk '$1=="events_read"{e+=$2} $1=="files_unreadable"{u+=$2} $1=="forced_listed"{fl+=$2; fs+=$4} $1=="new_no_primary"{np+=$2} $1=="new_c_burst_night"{nb+=$2}
  $1~/^new_set/{p[$1]+=$2; s[$1]+=$4} $1=="NEW" && $3=="(events" && $5=="a-f):"{f0+=$7; f1+=$9; f2+=$11; m+=$NF}
  END{printf "events_read %d (want 1946413), files_unreadable %d (want 612), forced listed %d stored %d (want 7097)\nnew_no_primary %d, new_c_burst_night %d; new sets 0-3 passed %d %d %d %d stored %d %d %d %d\ntrigger (events passing a-f): fallback 0/1/2 = %d / %d / %d, cell SIAB == brightest SIAB %d\n",
  e, u, fl, fs, np, nb, p["new_set0"], p["new_set1"], p["new_set2"], p["new_set3"], s["new_set0"], s["new_set1"], s["new_set2"], s["new_set3"], f0, f1, f2, m}'
echo "nights with the most fallback 2 (passing a-f):"; for c in $NEW/nights/*/counts.txt; do awk -v n=$(basename $(dirname $c)) '$1=="NEW" && $5=="a-f):"{t=$7+$9+$11; if(t>0) printf "%s %d of %d (%.1f %%)\n", n, $11, t, 100*$11/t}' $c; done | sort -k2,2nr | head -8
grep -h "Error\|error:\|No space\|Permission denied" $NEW/logs/*.log 2>/dev/null | sort | uniq -c | head -5
if [ "$CMP" = 1 ]; then bad=0; for d in $OLD/nights/*/; do n=$(basename $d)
  r=$(apptainer exec --bind $XT_BINDS $RE root -l -b -q "cmp_events.C+(\"$d/events.root\",\"$NEW/nights/$n/events.root\")" 2>&1 | grep "^old stored")
  echo "$n $r" >> $NEW/logs/cmp_events.txt; echo "$r" | grep -q "missing 0; raw differ 0; old branches differ 0" || { bad=$((bad+1)); echo "EVENTS DIFFER $n: $r"; }
done; echo "events.root check: $bad nights differ (details $NEW/logs/cmp_events.txt)"; fi
