#!/bin/bash
# run_plotInjection.sh <indir> [examples per class, default 5] [ADC per photoelectron, default 25] [title tag]  (2026-11-17; args 3-4 2026-11-24):
# plotInjection.C on <indir>/injections.txt + traces*.root -> <indir>/InjectionValidation_{M,Q,U,P}.pdf, Examples_{M,Q,U,P}.pdf, injection_numbers.txt
# (header of plotInjection.C). ADC per photoelectron g sets the grey dashed Poisson lines (44 V: 25, user; 41.5 V: 12.5). Tag e.g. "41.5 V hosts".
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
IN=$1; NEX=${2:-5}; G=${3:-25}; TAG=${4:-}; [ -f "$IN/injections.txt" ] || { echo "usage: run_plotInjection.sh <indir with injections.txt> [examples] [ADC per pe] [tag]"; exit 1; }
klist -s 2>/dev/null || { echo "run_plotInjection.sh: no valid Kerberos ticket (the container is on /projects) - kinit first"; exit 1; }
RE=$XT_SIF
mkdir -p "$IN/build_plot"; cp plotInjection.C run_plotInjection.sh "$IN/build_plot/"
echo "$(date '+%F %T') plotInjection.C md5 $(md5sum plotInjection.C | cut -c1-8) examples $NEX adc_per_pe $G tag '$TAG'" >> "$IN/settings_plot.txt"
apptainer exec --bind $XT_BINDS "$RE" root -l -b -q -e "gSystem->SetBuildDir(\"$IN/build_plot\", kTRUE)" \
  -e ".x plotInjection.C+(\"$IN\",$NEX,$G,\"$TAG\")" 2>&1 | grep -v "Info in <TCanvas::Print>" | tee "$IN/log_plot.txt"
