#!/bin/bash
# run_scanAllSignal.sh [OUT]  (2026-11-14, plan i-have-updates-on-dreamy-rain step 1.4b): every event passing rule a classed at the
# PI rule (trigger cell, 20 % / 240 ADC) + the old classes at 482 / 200 ADC + forced old events (scanAllSignal.C header). = ../multisiab/run_scanMultiSIAB.sh + AS_* / MS_FORCELIST. Reads ../templates/lists/<night>.txt
# (raw file lists), ../templates/burst_nights.txt and lists/forced_old.txt only; writes allsignal/<OUT>/. Resumable: a night with counts.txt is skipped.
# Needs a Kerberos ticket. Every setting is an MS_* variable here (copied to <OUT>/settings.txt).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
OUT=${1:-scan_test1}
cd "$(dirname "$(readlink -f "$0")")"
# ---------------- settings (can be overridden from the environment) ----------------
export MS_CUTHI=${MS_CUTHI:-482}             # ADC: the high cut (= 20 PE x 24.1), raw y = pedestal - raw
export MS_CUTLO=${MS_CUTLO:-200}             # ADC: the low cut; the brightest pixel must reach it
export MS_FLASHRULE=${MS_FLASHRULE:-3}       # flasher rule b: 3 = camera mean >= MS_FLASHMEAN or every quadrant lit; 2 / 1 = calibration script two-bias / single cut; 0 = quadrants only
export MS_FLASHMEAN=${MS_FLASHMEAN:-500}     # ADC: camera mean amplitude (the flasher calibration script's variable)
export MS_FLASHQ=${MS_FLASHQ:-100}           # ADC: every quadrant lit = the dimmest quadrant's median signal >= this ...
export MS_FLASHSIG=${MS_FLASHSIG:-3}         #   ... and >= this x the event noise (median pedestal rms; noise alone ends at about 2.7 x)
export MS_CAPFLASH=${MS_CAPFLASH:-3}         # flasher-decision examples stored per night and kind
export MS_SELDROOPMAX=${MS_SELDROOPMAX:-30}  # event health (scan2primary.C k)
export MS_FRACDROOPMAX=${MS_FRACDROOPMAX:-0.05}
export MS_SIGRATIOMAX=${MS_SIGRATIOMAX:-3.0}
export MS_FLATSKIP=${MS_FLATSKIP:-1}         # 1 = "20 flat channels" events left out
export MS_CAP=${MS_CAP:-5}                   # events stored per night, per OLD cut and set 1-3 (5 = scan_all; they are in the forced list too)
export MS_CAP0=${MS_CAP0:-0}                 #   set 0 (one SIAB)
export MS_VERBOSE=${MS_VERBOSE:-1}           # 1: stored events + the FindSources check; 2: every event
export MS_BURST=${MS_BURST:-../templates/burst_nights.txt}
export MS_FORCELIST=${MS_FORCELIST:-$PWD/lists/forced_old.txt}   # stored whatever the class: pages_v5 + multisiab step 3.4 events
export AS_PRIMADC=${AS_PRIMADC:-240}         # ADC raw: PI rule, trigger SIAB primaries >= this, other SIABs > this
export AS_PRIMFRAC=${AS_PRIMFRAC:-0.20}      # trigger SIAB primaries > this x its brightest pixel's raw clipped amplitude
export AS_CAP=${AS_CAP:-5}                   # events stored per night and NEW set 0-3
NIGHTFIRST=${NIGHTFIRST:-20241001}; NIGHTLAST=${NIGHTLAST:-20251231}   # data range (your decision 2026-11-04)
NIGHTSTRIDE=${NIGHTSTRIDE:-10}; FILESTRIDE=${FILESTRIDE:-8}
WORKERS=${WORKERS:-8}
NIGHTS_ONLY=${NIGHTS_ONLY:-}                 # e.g. "20241012 20241022" = only these nights
MAXFILES=${MAXFILES:-0}                      # > 0: only the first MAXFILES files of each night (tests)
# -----------------------------------------------------------------------------------
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
mkdir -p $OUT/nights $OUT/logs $OUT/filelists $OUT/build
env | grep '^MS_\|^AS_' | sort > $OUT/settings.txt
echo "NIGHTFIRST=$NIGHTFIRST NIGHTLAST=$NIGHTLAST NIGHTSTRIDE=$NIGHTSTRIDE FILESTRIDE=$FILESTRIDE WORKERS=$WORKERS NIGHTS_ONLY=$NIGHTS_ONLY MAXFILES=$MAXFILES started $(date '+%F %T')" >> $OUT/settings.txt
nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"$OUT/build\", kTRUE); gSystem->CompileMacro(\"scanAllSignal.C\",\"kO\")" > $OUT/logs/compile.log 2>&1
[ -f $OUT/build/scanAllSignal_C.so ] || { cat $OUT/logs/compile.log; exit 1; }
cp scanAllSignal.C ../multiprimary/fitNsource.h ../twoprimary/fit2primary.h $0 $OUT/build/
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
  nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->Load(\"$OUT/build/scanAllSignal_C.so\")" \
    -e "scanAllSignal(\"$OUT/filelists/$n.txt\",\"$d.tmp\",\"$n\")" 2>&1 | grep -v "does not exist" > $OUT/logs/$n.log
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
