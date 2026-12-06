#!/bin/bash
# run_regressNsource.sh [outdir] [secPE]  (2026-11-06, multi-source step N1): fitNsource.h checked on the two-primary pools.
# Reads ../twoprimary/<pool>/dataset/pairs.root, ../twoprimary/fit2primary.h and ../library/ only; writes <outdir>/ (default regression/).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
OUT=${1:-regression}; SEC=${2:-20}
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p "$OUT/build" logs; cp fitNsource.h regressNsource.C run_regressNsource.sh "$OUT/build/"
nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q \
  -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
  -e "gSystem->SetBuildDir(\"$OUT/build\", kTRUE)" \
  -e ".x regressNsource.C+(\"$OUT\",\"P116_P117_pool_satok,P252_P253_pool_satok,P45_P46_pool_satok,P196_P197_pool_satok,P12_P13_pool_satok\",\"../library/CrosstalkTemplates_v1.root\",$SEC)" 2>&1 \
  | tee "logs/regressNsource_$(basename $OUT).log"
