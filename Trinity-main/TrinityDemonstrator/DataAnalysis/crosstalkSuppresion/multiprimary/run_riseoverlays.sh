#!/bin/bash
# run_riseoverlays.sh (2026-11-09): raw source traces on top of each other, 10 events per M = 2..5 of the 10 PE run
# (pages_10PE/primaryM). Your request: "I dont want these traces adjusted I just want to see if the rise time on the traces is
# at the same time or if only the peaks are the same but the rise is different".
# Event choice (mine, 2026-11-09): per M, 10 nights spread evenly over that folder's nights (index.txt column 3, sorted:
# positions round(i (n-1) / 9), i = 0..9) and in each the first event of the folder's page order. NPER overrides the 10.
# Output: pages_10PE/rise_overlays/primaryM/event_<label>.png/.pdf, rise_overlays_primaryM.pdf (pages in index.txt order),
# index.txt (the numbers on the pages). Reads only scan_v2/nights/<night>/sources.root and pages_10PE/primaryM/.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
NPER=${NPER:-10}; OUT=pages_10PE/rise_overlays; MS=${MS:-"2 3 4 5"}
CONTAINER=$XT_SIF
mkdir -p $OUT/build
: > $OUT/events.txt
for M in $MS; do
  IDX=pages_10PE/primary$M/index.txt
  grep -v '^#' $IDX | awk '{print $3}' | sort -u > $OUT/build/nights_$M.txt
  n=$(wc -l < $OUT/build/nights_$M.txt)
  awk -v n=$n -v k=$NPER 'BEGIN{for(i = 0; i < k; i++) print int(i*(n-1)/(k-1) + 0.5) + 1}' | sort -un | while read pos; do
    night=$(sed -n "${pos}p" $OUT/build/nights_$M.txt)
    grep -v '^#' $IDX | awk -v nt=$night -v M=$M -v pw=$PWD '$3 == nt {print M, $3, $4, $5, $2, pw "/pages_10PE/primary" M "/event_" $2 "/summary.txt"; exit}'
  done >> $OUT/events.txt
done
echo "$(date '+%F %T') $(wc -l < $OUT/events.txt) events: $(awk '{print $1}' $OUT/events.txt | sort | uniq -c | tr '\n' ' ')"
cp riseoverlays.C $OUT/build/
( cd $OUT/build && apptainer exec --bind $XT_BINDS "$CONTAINER" root -l -b -q \
    -e ".x riseoverlays.C+(\"$PWD/../events.txt\",\"$PWD/..\",\"$(readlink -f ../../../scan_v2/nights)\")" ) 2>&1 \
    | grep -v "Info in <TCanvas::Print>\|^Info in <TUnixSystem::ACLiC>" > $OUT/riseoverlays.log
grep -E "CHECK|not in|summary has|no sources" $OUT/riseoverlays.log
for M in $MS; do
  D=$OUT/primary$M; [ -f $D/index.txt ] || continue
  pdfunite $(grep -v '^#' $D/index.txt | awk -v d=$D '{print d "/event_" $2 ".pdf"}') $D/rise_overlays_primary$M.pdf
  echo "primary$M: $(grep -vc '^#' $D/index.txt) pages -> $D/rise_overlays_primary$M.pdf"
done
