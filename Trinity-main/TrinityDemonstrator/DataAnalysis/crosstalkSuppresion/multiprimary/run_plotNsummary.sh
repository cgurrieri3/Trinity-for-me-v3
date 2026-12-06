#!/bin/bash
# run_plotNsummary.sh [dir] (2026-11-06): N4 decision plots (plotNsummary.C) from <dir>/applied_summary.txt
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
DIR=${1:-applied_all}
RE=$XT_SIF
nice -n 10 apptainer exec --bind $XT_BINDS "$RE" root -l -b -q -e ".x plotNsummary.C+(\"$DIR\")" 2>&1 | grep -v "Info in <TCanvas::Print>\|Info in <TUnixSystem"
