#!/bin/bash
# run_applyNsource.sh <event list> [outdir] [scan dir] [pages]  (2026-11-06, multi-source step N3): the N-source correction
# (applytemplatesNsource.C, mode B) on events of the scan. Event list rows: "night file entry". Reads <scan dir>/nights/<night>/
# sources.root (finished nights only) and ../library/; writes <outdir>/ (default applied/).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
EV=$1; OUT=${2:-applied}; SCAN=${3:-scan_all}; PAGES=${4:-1}
[ -f "$EV" ] || { echo "no event list $EV"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p "$OUT/build" logs
# the scan files of the nights in the event list (finished nights: counts.txt exists)
awk '!/^#/{print $1}' "$EV" | sort -u | while read n; do [ -f $SCAN/nights/$n/counts.txt ] && echo $SCAN/nights/$n/sources.root; done > "$OUT/files.txt"
cp applytemplatesNsource.C fitNsource.h ../twoprimary/fit2primary.h run_applyNsource.sh "$EV" "$OUT/build/"
nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q \
  -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
  -e "gSystem->SetBuildDir(\"$OUT/build\", kTRUE)" \
  -e ".x applytemplatesNsource.C+(\"$OUT/files.txt\",\"$EV\",\"$OUT\",$PAGES)" 2>&1 | grep -v "Info in <TCanvas::Print>" | tee "logs/applyNsource_$(basename $OUT)_$(basename $EV .txt).log"
