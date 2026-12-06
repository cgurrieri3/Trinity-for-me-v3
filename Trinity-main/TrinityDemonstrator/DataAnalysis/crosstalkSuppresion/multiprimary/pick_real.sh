#!/bin/bash
# pick_real.sh [summary] [out list] [Ns]  (2026-11-06): for each N the FIRST event in time order whose secondaries are ALL real
# (n_crosstalk_only_secondaries = 0: still >= 20 PE after the other sources' crosstalk), from an applied_summary.txt of
# applytemplatesNsource.C. Decision log 17: chosen so the 3-6 source pages show real multi-source events, not the 20 PE case.
cd "$(dirname "$(readlink -f "$0")")"
SUM=${1:-applied_all/applied_summary.txt}; OUT=${2:-samples_real_N3to6.txt}; NS=${3:-"3 4 5 6"}
echo "# pick_real.sh $(date '+%F %T'): first event per N with no crosstalk-only secondary, from $SUM" > $OUT
for N in $NS; do awk -v N=$N '!/^#/ && $5 == N && $22 == 0 {print $2, $3, $4, $5}' $SUM | sort -k1,1 -k2,2 -k3,3n | head -1 >> $OUT; done
cat $OUT
