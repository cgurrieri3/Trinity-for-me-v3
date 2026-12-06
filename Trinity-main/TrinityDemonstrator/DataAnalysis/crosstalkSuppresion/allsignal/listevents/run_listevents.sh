#!/bin/bash
# run_listevents.sh  (crosstalkremoval/allsignal/listevents, new 2026-11-24)
#   run_listevents.sh pick <N> <out.csv>      pickSims.C: N random triggered 20260924_taudavid showers (one per file, PS_SEED), not already in EventGifs.txt
#   run_listevents.sh extract <list.csv> <name>  extractListEvents.C: the list's Test entries -> scan_<name>/nights/<night>/events.root (+ sims made
#                                              data-like, XS_* settings) and scan_<name>/events.txt ("night file entry" for ../run_applyAllSignal.sh), index.txt
# Then:  cd .. && ./run_applyAllSignal.sh listevents/scan_<name>/events.txt listevents/out_<name> listevents/scan_<name> 1 1
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
RE=$XT_SIF
BINDS=$XT_BINDS
GIFLIST=/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MakeThingsPretty/EventGiFs/EventGifs.txt
SIMDIR=/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/simdata/sofiadata/20260924_taudavid
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so")'
mkdir -p logs build
case "$1" in
  pick) N=$2; OUTC=$3; { [ -n "$N" ] && [ -n "$OUTC" ]; } || { echo "usage: run_listevents.sh pick <N> <out.csv>"; exit 1; }
    ls $SIMDIR/*/CARE/Tilt_90.000000/*_tdem.root > build/simfiles.txt
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"$PWD/build\", kTRUE)" \
      -e ".x pickSims.C+(\"build/simfiles.txt\",\"$GIFLIST\",$N,\"$OUTC\")" 2>&1 | grep -v "^Info" | tee logs/pick_$(basename $OUTC .csv).log ;;
  extract) L=$2; NAME=$3; { [ -f "$L" ] && [ -n "$NAME" ]; } || { echo "usage: run_listevents.sh extract <list.csv> <name>"; exit 1; }
    S=scan_$NAME; [ -e $S/events.txt ] && { echo "$S exists - give a new name"; exit 1; }; mkdir -p $S; cp extractListEvents.C pickSims.C run_listevents.sh "$L" $S/
    echo "$(date '+%F %T') list $L $(env | grep '^XS_' | sort | tr '\n' ' ')md5 extractListEvents.C $(md5sum extractListEvents.C | cut -c1-8)" > $S/settings.txt
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"$PWD/build\", kTRUE)" \
      -e ".x extractListEvents.C+(\"$L\",\"$S\",\"$S/events.txt\",\"$S/index.txt\")" 2>&1 | grep -v "^Info" | tee logs/extract_$NAME.log ;;
  *) echo "usage: run_listevents.sh pick <N> <out.csv> | extract <list.csv> <name>"; exit 1 ;;
esac
