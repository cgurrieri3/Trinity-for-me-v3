#!/bin/bash
# run_scanNsource.sh [OUT]  (2026-11-06, multi-source step N2): events with several sources in the brightest pixel's SIAB.
# Reads ../templates/lists/<night>.txt (raw file lists) and ../templates/burst_nights.txt only; writes multiprimary/<OUT>/. Resumable: a night
# with counts.txt is skipped. Needs a Kerberos ticket. Every setting is an MP_* variable here (copied to <OUT>/settings.txt).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
OUT=${1:-scan_all}
cd "$(dirname "$(readlink -f "$0")")"
# ---------------- settings (can be overridden from the environment) ----------------
export MP_SECPE=${MP_SECPE:-20}              # PE: primary at least this; secondaries = SIAB pixels >= this RAW, connected (FindSources)
export MP_OUTPE=${MP_OUTPE:-20}              # PE: no pixel outside the primary's SIAB at or above this
export MP_SELDROOPMAX=${MP_SELDROOPMAX:-30}  # event health (scan2primary.C k)
export MP_FRACDROOPMAX=${MP_FRACDROOPMAX:-0.05}
export MP_SIGRATIOMAX=${MP_SIGRATIOMAX:-3.0}
export MP_FLATSKIP=${MP_FLATSKIP:-1}         # 1 = "20 flat channels" events left out
export MP_CAP1=${MP_CAP1:-2}                 # events stored per night: N = 1
export MP_CAPN=${MP_CAPN:-5}                 #   N = 2..6 (each)
export MP_CAP7=${MP_CAP7:-5}                 #   N >= 7
export MP_PRINTEACH=${MP_PRINTEACH:-1}
export MP_BURST=${MP_BURST:-../templates/burst_nights.txt}
NIGHTFIRST=${NIGHTFIRST:-20241001}; NIGHTLAST=${NIGHTLAST:-20251231}   # data range (your decision 2026-11-04)
NIGHTSTRIDE=${NIGHTSTRIDE:-10}; FILESTRIDE=${FILESTRIDE:-8}
WORKERS=${WORKERS:-6}
NIGHTS_ONLY=${NIGHTS_ONLY:-}                 # e.g. "20241012" = only these nights
MAXFILES=${MAXFILES:-0}                      # > 0: only the first MAXFILES files of each night (tests)
# -----------------------------------------------------------------------------------
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
mkdir -p $OUT/nights $OUT/logs $OUT/filelists $OUT/build
env | grep '^MP_' | sort > $OUT/settings.txt
echo "NIGHTFIRST=$NIGHTFIRST NIGHTLAST=$NIGHTLAST NIGHTSTRIDE=$NIGHTSTRIDE FILESTRIDE=$FILESTRIDE WORKERS=$WORKERS NIGHTS_ONLY=$NIGHTS_ONLY MAXFILES=$MAXFILES started $(date '+%F %T')" >> $OUT/settings.txt
nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"$OUT/build\", kTRUE); gSystem->CompileMacro(\"scanNsource.C\",\"kO\")" > $OUT/logs/compile.log 2>&1
[ -f $OUT/build/scanNsource_C.so ] || { cat $OUT/logs/compile.log; exit 1; }
cp scanNsource.C fitNsource.h ../twoprimary/fit2primary.h $0 $OUT/build/
ALL=$(ls ../templates/lists/*.txt | xargs -n1 basename | sed 's/\.txt$//' | awk -v a=$NIGHTFIRST -v b=$NIGHTLAST '$1>=a && $1<=b' | sort)
[ -n "$NIGHTS_ONLY" ] && ALL=$(echo $NIGHTS_ONLY | tr ' ' '\n')
NIGHTS=$(echo "$ALL" | awk -v s=$NIGHTSTRIDE '{n[NR-1]=$1} END{for(o=0;o<s;o++) for(i=o;i<NR;i+=s) print n[i]}')
echo "$NIGHTS" > $OUT/nights_order.txt
echo "$(date '+%F %T') $(echo "$NIGHTS" | wc -l) nights, $WORKERS workers" | tee -a $OUT/logs/driver.log
run_night() { local n=$1 d=$OUT/nights/$1
  [ -f $d/counts.txt ] && return 0
  awk -v s=$FILESTRIDE '{f[NR-1]=$0} END{for(o=0;o<s;o++) for(i=o;i<NR;i+=s) print f[i]}' ../templates/lists/$n.txt > $OUT/filelists/$n.txt
  [ "$MAXFILES" -gt 0 ] && { head -n $MAXFILES $OUT/filelists/$n.txt > $OUT/filelists/$n.tmp; mv $OUT/filelists/$n.tmp $OUT/filelists/$n.txt; }
  local t0=$(date +%s)
  nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->Load(\"$OUT/build/scanNsource_C.so\")" \
    -e "scanNsource(\"$OUT/filelists/$n.txt\",\"$d.tmp\",\"$n\")" 2>&1 | grep -v "does not exist" > $OUT/logs/$n.log
  if [ -f $d.tmp/counts.txt ]; then rm -rf $d; mv $d.tmp $d; fi
  echo "$(date '+%F %T') $n: $(grep -h '^night' $OUT/logs/$n.log | tail -1) [$(( $(date +%s) - t0 )) s]" >> $OUT/logs/driver.log
}
for n in $NIGHTS; do
  while [ $(jobs -rp | wc -l) -ge $WORKERS ]; do wait -n; done
  run_night $n &
done
wait
echo "$(date '+%F %T') done: $(ls $OUT/nights/*/counts.txt 2>/dev/null | wc -l) nights" | tee -a $OUT/logs/driver.log
touch $OUT/DONE
