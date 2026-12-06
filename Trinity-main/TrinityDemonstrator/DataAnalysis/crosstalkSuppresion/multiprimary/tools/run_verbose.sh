#!/bin/bash
# run_verbose.sh <events: night file entry N> <log> (2026-11-09, step 1 of the shift + K_Q plan): applytemplatesNsource.C with VERBOSE 1
# and PAGES 0 (no page, no result file is written) on scan_all, secondaries >= 20 PE raw; MP_XSHIFT / MP_QUADK from the environment.
# Prints the delta scan of every mode-B round and the CHECK line (continuous scan at -10/0/+10 ns = delta -1/0/+1).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")/.."
EV=$(readlink -f "$1"); LOG=$(readlink -m "$2"); W=$(mktemp -d tools/verbose_work.XXXX)
RE=$XT_SIF
BINDS=$XT_BINDS
awk '{print "scan_all/nights/" $1 "/sources.root"}' $EV | sort -u > $W/files.txt; mkdir -p $W/aclic
apptainer exec --bind $BINDS "$RE" root -l -b -q \
  -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
  -e "gSystem->SetBuildDir(\"$W/aclic\", kTRUE)" \
  -e ".x applytemplatesNsource.C+(\"$W/files.txt\",\"$EV\",\"$W/out\",0,1,\"../library/CrosstalkTemplates_v1.root\",1,0,0,\"\",20)" 2>&1 \
  | grep -v "^Info in" > "$LOG"
rm -rf $W; echo "$(date '+%F %T') MP_XSHIFT ${MP_XSHIFT:-2} MP_QUADK ${MP_QUADK:-1}: $(grep -c '^==== ' $LOG) events -> $LOG"
