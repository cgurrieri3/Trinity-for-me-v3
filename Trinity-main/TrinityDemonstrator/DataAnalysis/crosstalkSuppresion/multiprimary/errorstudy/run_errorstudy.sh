#!/bin/bash
# run_errorstudy.sh (Opus, 2026-11-10): ErrorStudy.C on the two dump re-runs (see its header). Log: logs/errorstudy.log
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")/.." || exit 1
RE=$XT_SIF
mkdir -p errorstudy/build_es
apptainer exec --bind $XT_BINDS "$RE" root -l -b -q -e 'gSystem->SetBuildDir("errorstudy/build_es", kTRUE)' \
  -e '.x errorstudy/ErrorStudy.C+' 2>&1 | grep -v 'Info in <TCanvas::Print>\|Info in <TUnixSystem::ACLiC>' > logs/errorstudy.log
tail -8 logs/errorstudy.log
