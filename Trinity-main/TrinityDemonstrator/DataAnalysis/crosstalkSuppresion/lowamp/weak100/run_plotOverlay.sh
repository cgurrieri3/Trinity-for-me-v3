#!/bin/bash
# run_plotOverlay.sh <basedir> <overlaydir> <outdir> [ADC per pe, default 25] [title tag] [overlay name] [base name]   (2026-11-27)
# plotInjectionOverlay.C: the 14 InjectionValidation pages of <basedir>/injections.txt with <overlaydir>/injections.txt in RED on top
# -> <outdir>/InjectionValidation_{M,Q,U,P}.pdf, injection_numbers.txt (base), injection_numbers_overlay.txt. Writes nothing in <basedir>/<overlaydir>.
# Same container/flags as ../../allsignal/injection/run_plotInjection.sh.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
B=$1; O=$2; OUT=$3; G=${4:-25}; TAG=${5:-}; ON=${6:-weak >= 100 ADC templates, 20 pilot hosts}; BN=${7:-batch250}
[ -f "$B/injections.txt" ] && [ -f "$O/injections.txt" ] && [ -n "$OUT" ] || { echo "usage: run_plotOverlay.sh <basedir> <overlaydir> <outdir> [ADC per pe] [tag] [overlay name] [base name]"; exit 1; }
[ "$(readlink -f "$OUT")" = "$(readlink -f "$B")" ] || [ "$(readlink -f "$OUT")" = "$(readlink -f "$O")" ] && { echo "run_plotOverlay.sh: outdir must differ from both inputs"; exit 1; }
klist -s 2>/dev/null || { echo "run_plotOverlay.sh: no valid Kerberos ticket (the container is on /projects) - kinit first"; exit 1; }
RE=$XT_SIF
mkdir -p "$OUT/build_plot"; cp -p plotInjectionOverlay.C run_plotOverlay.sh "$OUT/build_plot/"
echo "$(date '+%F %T') plotInjectionOverlay.C md5 $(md5sum plotInjectionOverlay.C | cut -c1-8) base $B overlay $O adc_per_pe $G tag '$TAG' overlay '$ON' base '$BN'" >> "$OUT/settings_plot.txt"
apptainer exec --bind $XT_BINDS "$RE" root -l -b -q -e "gSystem->SetBuildDir(\"$OUT/build_plot\", kTRUE)" \
  -e ".x plotInjectionOverlay.C+(\"$B\",\"$O\",\"$OUT\",$G,\"$TAG\",\"$ON\",\"$BN\")" 2>&1 | grep -v "Info in <TCanvas::Print>" | tee "$OUT/log_plot.txt"
