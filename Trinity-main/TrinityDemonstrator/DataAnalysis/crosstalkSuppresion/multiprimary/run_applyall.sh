#!/bin/bash
# run_applyall.sh [scan dir] [outdir] [workers] [Nmin]  (2026-11-06, multi-source step N4): the N-source correction (no pages)
# on EVERY stored event with N >= Nmin of the finished nights, split over workers; summaries joined in <outdir>/applied_summary.txt.
cd "$(dirname "$(readlink -f "$0")")"
SCAN=${1:-scan_all}; OUT=${2:-applied_all}; W=${3:-6}; NMIN=${4:-2}
mkdir -p $OUT logs
cat $SCAN/nights/????????/candidates.txt | awk -v m=$NMIN '!/^#/ && $NF == 1 && $8 >= m {print $1, $2, $3, $8}' | sort -k1,1 -k2,2 -k3,3n > $OUT/events.txt
echo "$(date '+%F %T') $(wc -l < $OUT/events.txt) events (N >= $NMIN), $W workers" | tee $OUT/driver.log
split -n l/$W -d $OUT/events.txt $OUT/chunk_
for c in $OUT/chunk_??; do ( nice -n 10 ./run_applyNsource.sh $c ${c}_out $SCAN 0 > ${c}.log 2>&1 ) & done
wait
head -1 $(ls -d $OUT/chunk_??_out | head -1)/applied_summary.txt > $OUT/applied_summary.txt
for c in $OUT/chunk_??_out; do grep -v "^#" $c/applied_summary.txt >> $OUT/applied_summary.txt; done
echo "$(date '+%F %T') done: $(grep -vc '^#' $OUT/applied_summary.txt) events" | tee -a $OUT/driver.log
touch $OUT/DONE
