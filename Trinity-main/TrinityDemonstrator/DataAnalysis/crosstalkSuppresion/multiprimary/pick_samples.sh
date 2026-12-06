#!/bin/bash
# pick_samples.sh [scan dir] [out list] [Ns]  (2026-11-06): for each N the FIRST stored event in time order (night, file, entry)
# among the nights the scan has finished. Writes "night file entry N" rows. (Decision log entry 9.)
cd "$(dirname "$(readlink -f "$0")")"
SCAN=${1:-scan_all}; OUT=${2:-samples_N2to6.txt}; NS=${3:-"2 3 4 5 6"}
echo "# pick_samples.sh $(date '+%F %T'): first stored event per N (time order) among $(ls $SCAN/nights/*/counts.txt 2>/dev/null | wc -l) finished nights of $SCAN" > $OUT
for N in $NS; do
  cat $SCAN/nights/????????/candidates.txt 2>/dev/null | awk -v N=$N '!/^#/ && $NF == 1 && $8 == N {print $1, $2, $3, $8}' | sort -k1,1 -k2,2 -k3,3n | head -1 >> $OUT
done
cat $OUT
