#!/bin/bash
# run_plotSecondaries.sh [dir] [secPE] (2026-11-06): decision plot of the raw-20-PE secondaries (plotSecondaries.C), reads <dir>/sources_pool.txt.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
DIR=${1:-regression}; SEC=${2:-20}
RE=$XT_SIF
nice -n 10 apptainer exec --bind $XT_BINDS "$RE" root -l -b -q -e ".x plotSecondaries.C(\"$DIR\",$SEC)" 2>&1 | grep -v "Info in <TCanvas::Print>"
