#!/bin/bash
# run_after_v2.sh (2026-11-06): after scan_v2 (full nights). (1) "find more": every event stored for est_real >= 4 -> the N-source
# correction without pages (applied_v2_realest/) -> REAL sources per event (>= 20 PE after the other sources' fitted crosstalk) ->
# pages per real N >= 4 in pages/real_sources_fullscan/realN (index.txt + merged PDFs, as primaryN). (2) the 10 PE set: events stored
# for their N2 bin (secondaries >= 10 PE raw), N2 = 1..5 -> pages_10PE/primary1..5.
cd "$(dirname "$(readlink -f "$0")")"
SCAN=scan_v2; W=${W:-6}
cat $SCAN/nights/????????/candidates.txt | awk '!/^#/ && int($NF/2)%2 == 1 {print $1, $2, $3, $8}' | sort -k1,1 -k2,2 -k3,3n > list_v2_realest.txt
cat $SCAN/nights/????????/candidates.txt | awk '!/^#/ && int($NF/4)%2 == 1 && $12 >= 1 && $12 <= 5 {print $1, $2, $3, $12}' | sort -k1,1 -k2,2 -k3,3n > list_v2_10PE.txt
echo "$(date '+%F %T') find-more candidates $(wc -l < list_v2_realest.txt), 10 PE set $(wc -l < list_v2_10PE.txt)"
( ./run_pages.sh "x" pages_10PE $W $SCAN list_v2_10PE.txt "primary%d" 10 > logs/pages_10PE.log 2>&1 ) &
./run_applylist.sh list_v2_realest.txt applied_v2_realest $W $SCAN 20
for f in applied_v2_realest/event_*/summary.txt; do lab=$(basename $(dirname $f) | sed 's/^event_//'); awk -v L=$lab '/^(primary|secondary) /{n++; if($5>=20) r++} END{print L, n, r+0}' $f; done > applied_v2_realest/realN.txt
mkdir -p pages/real_sources_fullscan
for rn in $(awk '$3 >= 4 {print $3}' applied_v2_realest/realN.txt | sort -n | uniq); do
  awk -v r=$rn 'NR==FNR{if($3==r) want[$1]=1; next} !/^#/ && ($1 in want) {print $2, $3, $4, $5}' applied_v2_realest/realN.txt applied_v2_realest/applied_summary.txt | sort -k1,1 -k2,2 -k3,3n > pages/real_sources_fullscan/events_real$rn.txt
  n=$(wc -l < pages/real_sources_fullscan/events_real$rn.txt); w=$(( n < W ? n : W ))
  ./run_pages.sh "x" pages/real_sources_fullscan $w $SCAN pages/real_sources_fullscan/events_real$rn.txt real$rn 20 | tail -1
done
wait
echo "$(date '+%F %T') 10 PE set: $(tail -6 logs/pages_10PE.log | grep primary | tr '\n' ' ')"
touch AFTER_V2_DONE
