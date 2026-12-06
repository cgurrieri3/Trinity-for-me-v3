#!/bin/bash
# run_cookieScan.sh [OUT] (allsignal/cookie, 2026-11-20): cookieScan.C on every night of the data range, same raw file lists as the full
# scan (../../lists/<night>.txt, Test tree every entry, HLED tree every CK_HLEDSTRIDE-th (4)). Resumable: a night with counts.txt is skipped. Needs a Kerberos ticket.
#   WORKERS (8), NIGHTS_ONLY ("20241012 ..."), CK_VERBOSE (0/1), CK_HLEDSTRIDE (4)
# Output <OUT>/nights/<night>/{counts,files,hist,state,unknown}.txt (cookieScan.C v2), logs/<night>.log, logs/driver.log; DONE when every night ran.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
OUT=${1:-scan_full}
cd "$(dirname "$(readlink -f "$0")")"
NIGHTFIRST=${NIGHTFIRST:-20241001}; NIGHTLAST=${NIGHTLAST:-20251231}   # the data range (decision 2026-11-04), = run_scanAllSignal.sh
WORKERS=${WORKERS:-8}; NIGHTS_ONLY=${NIGHTS_ONLY:-}; export CK_VERBOSE=${CK_VERBOSE:-0} CK_HLEDSTRIDE=${CK_HLEDSTRIDE:-4}
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
mkdir -p $OUT/nights $OUT/logs $OUT/build
ls /projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output > /dev/null 2>&1 || { echo "cannot read /projects - run kinit"; exit 1; }
nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"$OUT/build\", kTRUE); gSystem->CompileMacro(\"cookieScan.C\",\"kO\")" > $OUT/logs/compile.log 2>&1
[ -f $OUT/build/cookieScan_C.so ] || { cat $OUT/logs/compile.log; exit 1; }
cp cookieScan.C $0 $OUT/build/
ALL=$(ls ../../lists/*.txt | xargs -n1 basename | sed 's/\.txt$//' | awk -v a=$NIGHTFIRST -v b=$NIGHTLAST '$1>=a && $1<=b' | sort)
[ -n "$NIGHTS_ONLY" ] && ALL=$(echo $NIGHTS_ONLY | tr ' ' '\n')
echo "$(date '+%F %T') $(echo "$ALL" | wc -l) nights, $WORKERS workers, CK_HLEDSTRIDE $CK_HLEDSTRIDE" | tee -a $OUT/logs/driver.log
run_night() { local n=$1 d=$OUT/nights/$1
  [ -f $d/counts.txt ] && return 0
  local t0=$(date +%s)
  nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->Load(\"$OUT/build/cookieScan_C.so\")" \
    -e "cookieScan(\"$PWD/../../lists/$n.txt\",\"$d.tmp\",\"$n\")" 2>&1 | grep -v "does not exist" > $OUT/logs/$n.log
  if [ -f $d.tmp/counts.txt ]; then rm -rf $d; mv $d.tmp $d; fi
  echo "$(date '+%F %T') $n: $(grep -h '^night' $OUT/logs/$n.log | tail -1) [$(( $(date +%s) - t0 )) s]" >> $OUT/logs/driver.log
}
for n in $ALL; do
  while [ $(jobs -rp | wc -l) -ge $WORKERS ]; do wait -n; done
  run_night $n &
done
wait
echo "$(date '+%F %T') done: $(ls $OUT/nights/*/counts.txt 2>/dev/null | wc -l) nights" | tee -a $OUT/logs/driver.log
touch $OUT/DONE
