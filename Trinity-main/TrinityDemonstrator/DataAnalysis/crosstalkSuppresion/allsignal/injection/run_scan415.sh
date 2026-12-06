#!/bin/bash
# run_scan415.sh [OUT, default scan415] [WORKERS, default 9]  (2026-11-24, user: "the same plots but for 41.5 volts, keep them separate"):
# store the raw traces of every 41.5 V host candidate, so injectAllSignal.C can read them like ../scan_all/nights/<night>/events.root.
# Only ~6 cosmic events at 41.5 V were stored by scan_all (caps per night), so this re-reads just the files that hold the candidates.
# Candidates (lists/hosts415_eligible.txt, made here from ../scan_all/nights/*/candidates.txt, which read every file of every night):
#   bias_V (col 11) == 41.5, failed (col 16) == ok (passes rules b-f, incl. the flasher rule), nPrim (col 40, PI rule) 1-16 as the 44 V hosts,
#   burst_new (col 42) == 0.
# How: the scan macro as scan_all ran it (frozen_1201fe87/allsignal/scanAllSignal.C 55a72043 + fitNsource.h 3f1d1c9e), MS_FORCELIST = the
# candidates and every cap 0, so ONLY the forced events are stored (scanAllSignal.C:19-20 forced bit 65536, caps :197-207); other settings =
# scan_all/settings.txt. File lists = only the files holding a candidate (full night order of ../../lists/<night>.txt). candidates.txt /
# counts.txt in OUT therefore cover those files only - use scan_all for night totals. Resumable per night (counts.txt). Needs a Kerberos ticket.
# Check after: every candidate stored (counts.txt forced_listed == forced_stored), and the scan_all-stored 41.5 V hosts have identical raw traces.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
OUT=${1:-scan415}; WORKERS=${2:-9}
klist -s 2>/dev/null || { echo "run_scan415.sh: no valid Kerberos ticket - kinit first"; exit 1; }
FZ=$PWD/frozen_1201fe87/allsignal
M=$(md5sum $FZ/scanAllSignal.C | cut -c1-8); [ "$M" = 55a72043 ] || { echo "run_scan415.sh: frozen scanAllSignal.C md5 $M, not 55a72043 - stop"; exit 1; }
EL=lists/hosts415_eligible.txt
{ echo "# 41.5 V host candidates (run_scan415.sh, $(date '+%F %T')) from ../scan_all/nights/*/candidates.txt: bias 41.5, failed ok, nPrim 1-16, burst_new 0"
  echo "# columns: night file entry nPrim brightest_ADC"
  awk '!/^#/ && $11 == 41.5 && $16 == "ok" && $40 >= 1 && $40 <= 16 && $42 == 0 {print $1, $2, $3, $40, $5}' ../scan_all/nights/*/candidates.txt | sort -k1,1 -k2,2 -k3,3n; } > $EL
echo "$(date '+%F %T') $(grep -vc '^#' $EL) candidates in $(grep -v '^#' $EL | awk '{print $1, $2}' | sort -u | wc -l) files, $(grep -v '^#' $EL | awk '{print $1}' | sort -u | wc -l) nights"
# settings = scan_all/settings.txt, caps 0, forced = the candidates
export MS_CUTHI=482 MS_CUTLO=200 MS_FLASHRULE=3 MS_FLASHMEAN=500 MS_FLASHQ=100 MS_FLASHSIG=3 MS_SELDROOPMAX=30 MS_FRACDROOPMAX=0.05 MS_SIGRATIOMAX=3.0
export MS_FLATSKIP=1 MS_VERBOSE=1 MS_BURST=$(readlink -f ../../burst_nights.txt) AS_PRIMADC=240 AS_PRIMFRAC=0.20
export MS_CAP=0 MS_CAP0=0 MS_CAPFLASH=0 AS_CAP=0 MS_FORCELIST=$PWD/$EL
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
mkdir -p $OUT/nights $OUT/logs $OUT/filelists $OUT/build
env | grep '^MS_\|^AS_' | sort > $OUT/settings.txt; echo "scanAllSignal.C $M (frozen_1201fe87) started $(date '+%F %T')" >> $OUT/settings.txt
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"$PWD/$OUT/build\", kTRUE); gSystem->CompileMacro(\"$FZ/scanAllSignal.C\",\"kO\")" > $OUT/logs/compile.log 2>&1
SO=$(ls $OUT/build/*scanAllSignal_C.so 2>/dev/null | head -1); [ -n "$SO" ] || SO=$(find $OUT/build -name 'scanAllSignal_C.so' | head -1)
[ -n "$SO" ] || { cat $OUT/logs/compile.log; exit 1; }
cp $0 $EL $OUT/build/
NIGHTS=$(grep -v '^#' $EL | awk '{print $1}' | sort -u)
run_night() { local n=$1 d=$OUT/nights/$1
  [ -f $d/counts.txt ] && return 0
  grep -F -f <(grep -v '^#' $EL | awk -v n=$n '$1 == n {print $2}' | sort -u) ../../lists/$n.txt > $OUT/filelists/$n.txt
  local t0=$(date +%s)
  nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->Load(\"$SO\")" \
    -e "scanAllSignal(\"$OUT/filelists/$n.txt\",\"$d.tmp\",\"$n\")" 2>&1 | grep -v "does not exist" > $OUT/logs/$n.log
  if [ -f $d.tmp/counts.txt ]; then rm -rf $d; mv $d.tmp $d; fi
  echo "$(date '+%F %T') $n: $(wc -l < $OUT/filelists/$n.txt) files; $(grep -h '^night' $OUT/logs/$n.log | tail -1) [$(( $(date +%s) - t0 )) s]" >> $OUT/logs/driver.log
}
for n in $NIGHTS; do
  while [ $(jobs -rp | wc -l) -ge $WORKERS ]; do wait -n; done
  run_night $n &
done
wait
{ echo "$(date '+%F %T') done: $(ls $OUT/nights/*/counts.txt 2>/dev/null | wc -l) of $(echo "$NIGHTS" | wc -l) nights"
  for n in $NIGHTS; do echo "  $n $(grep -h '^forced_listed' $OUT/nights/$n/counts.txt 2>/dev/null)"; done; } | tee -a $OUT/logs/driver.log
touch $OUT/DONE
