#!/bin/bash
# run_dump.sh <run name> <MP_ITERDROP 0|1> [event list] [workers]   (Opus, 2026-11-09 23:5x; plan shimmying-beaming-squirrel step 5, error study)
# Re-runs the step-4 correction with errorstudy/dumpNsource.C (= applytemplatesNsource.C.bak20261109_iterdrop, md5 343ca95c, + a trace dump;
# see its header) WITHOUT pages: result files + corrected traces of every receiver pixel -> errorstudy/<run name>/primary%d/ + dump_chunk_??.root.
# Default event list = pages_v4/work/events.txt (all 3,178 primary2-5 events). Same arguments as run_pages.sh (XKFIT 1, secPE 20, library v1),
# PAGES 0, VERBOSE 0. Env as step 4: MP_XSHIFT 1, MP_QUADK 1 (code defaults). MP_ITERDROP=1 is the error-study comparison only (DECISIONS 54).
# Writes nothing outside errorstudy/<run name>/ and logs/dump_<run name>.log.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")/.." || exit 1
RUN=$1; ITER=$2; LIST=${3:-pages_v4/work/events.txt}; W=${4:-6}
[ -n "$RUN" ] && [ -n "$ITER" ] || { echo "usage: run_dump.sh <run name> <0|1> [event list] [workers]"; exit 1; }
O=errorstudy/$RUN; [ -e $O/DONE ] && { echo "$O already has DONE - give a new name"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p $O/work logs; cp $LIST $O/work/events.txt
cp errorstudy/dumpNsource.C fitNsource.h ../twoprimary/fit2primary.h errorstudy/run_dump.sh $O/work/
md5sum errorstudy/dumpNsource.C fitNsource.h ../twoprimary/fit2primary.h > $O/work/code_md5.txt
echo "$(date '+%F %T') $RUN: $(wc -l < $O/work/events.txt) events, MP_ITERDROP $ITER, $W workers" | tee $O/work/driver.log
rm -f $O/work/chunk_*; split -n l/$W -d $O/work/events.txt $O/work/chunk_
for c in $O/work/chunk_??; do k=$(basename $c)
  awk '{print $1}' $c | sort -u | while read n; do echo scan_all/nights/$n/sources.root; done > $c.files
  mkdir -p $O/work/build_$k
  ( MP_ITERDROP=$ITER MP_DUMP=$O/dump_ nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q \
      -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
      -e "gSystem->SetBuildDir(\"$O/work/build_$k\", kTRUE)" \
      -e ".x errorstudy/dumpNsource.C+(\"$c.files\",\"$c\",\"$O/primary%d\",0,0,\"../library/CrosstalkTemplates_v1.root\",1,0,0,\"_$k\",20)" \
      > $c.log 2>&1 ) &
done
wait
for d in $O/primary*/; do [ -n "$(ls $d/applied_summary_chunk_??.txt 2>/dev/null)" ] || continue
  head -1 $(ls $d/applied_summary_chunk_??.txt | head -1) | sed 's/^# label/# page label/' > $d/index.txt
  grep -hv '^#' $d/applied_summary_chunk_??.txt | sort -k2,2 -k3,3 -k4,4n | awk '{print NR, $0}' >> $d/index.txt; rm -f $d/applied_summary_chunk_??.txt; done
echo "$(date '+%F %T') $RUN done: $(cat $O/primary*/index.txt 2>/dev/null | grep -vc '^#') events; errors $(cat $O/work/chunk_??.log | grep -ciE '\berror\b|No space|crash|segment') ; WARNING $(cat $O/work/chunk_??.log | grep -c WARNING)" | tee -a $O/work/driver.log logs/dump_$RUN.log
touch $O/DONE
