#!/bin/bash
# run_applylist.sh <event list> <outdir> [workers] [scan dir] [secPE]  (2026-11-06): applytemplatesNsource.C WITHOUT pages on a list of
# events ("night file entry ..."), split over workers; <outdir>/applied_summary.txt + event_*/summary.txt (per-source PE after).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
LIST=$1; OUT=$2; W=${3:-6}; SCAN=${4:-scan_v2}; SECPE=${5:-20}
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p $OUT/work; cp $LIST $OUT/work/events.txt; rm -f $OUT/work/chunk_*; split -n l/$W -d $OUT/work/events.txt $OUT/work/chunk_
cp applytemplatesNsource.C fitNsource.h ../twoprimary/fit2primary.h run_applylist.sh $OUT/work/
for c in $OUT/work/chunk_??; do k=$(basename $c); awk '{print $1}' $c | sort -u | while read n; do echo $SCAN/nights/$n/sources.root; done > $c.files; mkdir -p $OUT/work/build_$k
  ( nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q \
      -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
      -e "gSystem->SetBuildDir(\"$OUT/work/build_$k\", kTRUE)" \
      -e ".x applytemplatesNsource.C+(\"$c.files\",\"$c\",\"$OUT\",0,0,\"../library/CrosstalkTemplates_v1.root\",1,0,0,\"_$k\",$SECPE)" > $c.log 2>&1 ) &
done; wait
head -1 $(ls $OUT/applied_summary_chunk_??.txt | head -1) > $OUT/applied_summary.txt; grep -hv '^#' $OUT/applied_summary_chunk_??.txt | sort -k2,2 -k3,3 -k4,4n >> $OUT/applied_summary.txt
rm -f $OUT/applied_summary_chunk_??.txt; echo "$(date '+%F %T') $(grep -vc '^#' $OUT/applied_summary.txt) events -> $OUT"
