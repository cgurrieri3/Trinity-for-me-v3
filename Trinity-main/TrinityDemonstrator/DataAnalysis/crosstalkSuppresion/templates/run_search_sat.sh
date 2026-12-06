#!/bin/bash
# SEARCH for more saturated-source images (your request 2026-11-03: "I would like to search for more saturated pixel in
# 157 ... begin a search"; "i want to ensure that what is seen with 48 continues with more"). Reads EVERY event of the
# files the saturated-trace scan (~/trypeakprediction/Data/AllSaturated) did not read:
#   the 13 nights of the 159 it skipped (their lists/ files), the 27 files of the 159 nights it missed, and every
#   readable merged night in neither set (lists_sat_search/, 306 nights, 62,016 files; 38 night folders are not readable
#   for us: lists_sat_search_unreadable_nights.txt).
# Rules: exactly run_select_sat.sh's scan (run_scan.sh's relaxed rules + SATURATEDSOURCE), but ANY source pixel
# (SOURCEPIXEL -1), so the pool holds every pixel's saturated candidates; P157 is chosen at the merge.
# Output: pool_sat_search/<night>/ (index.txt, crosstalk_checks.txt, saturation.txt, pulse_NNNN.txt),
#         $LOGS/<night>_search_sat.log. Finished nights are skipped, so it can be restarted.
# Usage: ./run_search_sat.sh <workers>    Needs a Kerberos ticket.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
W=${1:-10}
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/templates; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
export TMPDIR=$XT_TMP APPTAINER_TMPDIR=$XT_TMP; mkdir -p $TMPDIR
unset SINGULARITY_BIND APPTAINER_BIND SINGULARITY_BINDPATH APPTAINER_BINDPATH
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
DOMFRAC=0.30; SIABFRAC=0.50; AMIN=200; HEADROOM=100   # as run_scan.sh and run_select_sat.sh
export RE BINDS SETUP DOMFRAC SIABFRAC AMIN HEADROOM
mkdir -p pool_sat_search $LOGS
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->CompileMacro("buildtemplate.C", "kO")' > $LOGS/compile_buildtemplate_search_sat.log 2>&1
run_one() { night=$1
  grep -q 'pulses averaged' "$LOGS/${night}_search_sat.log" 2>/dev/null && return
  apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->Load("buildtemplate_C.so")' \
    -e "buildtemplate(\"lists_sat_search/${night}.txt\",\"pool_sat_search/$night.txt\",\"Test\",1000000,10.0,40,51,\"pool_sat_search/$night\",$AMIN,$HEADROOM,230,250,8,1,$DOMFRAC,0,0,-1,false,$SIABFRAC,true,\"\")" \
    2>&1 | grep -v "does not exist" > "$LOGS/${night}_search_sat.log"
  echo "$(date +%H:%M) $night: $(grep -c . pool_sat_search/$night/index.txt 2>/dev/null) lines, P157: $(awk '!/^#/ && $5==157' pool_sat_search/$night/index.txt 2>/dev/null | wc -l)"
}
export -f run_one
ls lists_sat_search | sed 's/\.txt$//' | sort | xargs -P "$W" -I{} bash -c 'run_one {}'
echo "search finished $(date): $(ls -d pool_sat_search/*/ | wc -l) nights; P157 candidates: $(cat pool_sat_search/*/index.txt | awk '!/^#/ && $5==157' | wc -l); all pixels: $(cat pool_sat_search/*/index.txt | grep -vc '^#')"
