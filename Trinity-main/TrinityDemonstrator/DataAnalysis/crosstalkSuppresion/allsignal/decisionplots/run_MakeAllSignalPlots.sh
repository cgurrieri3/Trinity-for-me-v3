#!/bin/bash
# run_MakeAllSignalPlots.sh  (2026-11-15, plan i-have-updates-on-dreamy-rain step 1.7 / R8): decision plots of the PI crosstalk method.
# 1. uniform4_labels.txt = the uniform every-4th subset (DECISIONS 93): ../lists/cosmic.txt sorted -k1,1 -k2,2 -k3,3n, rows NR % 4 == 1,
#    as labels <night>_<hhmmss>_<part>_E<entry> (same label rule as run_applyAllSignal.sh / devset_table.sh). Same rows in the C locale (checked).
# 2. MakeAllSignalPlots.C in the container -> AllSignalDecisionPlots.pdf, png/, decision_numbers.txt (log: logs/MakeAllSignalPlots.log).
# DP_VERBOSE 0/1/2 (cout detail, see the macro header).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
RE=$XT_SIF
klist -s 2>/dev/null || { echo "run_MakeAllSignalPlots.sh: no Kerberos ticket (the container is on /projects) - kinit first"; exit 1; }
mkdir -p logs build; rm -f png/page*.png      # this macro's own pages only (renumbered pages would leave stale files)
{ echo "# uniform every-4th subset: ../lists/cosmic.txt sort -k1,1 -k2,2 -k3,3n, NR % 4 == 1 ($(date '+%F %T'))"
  awk '!/^#/' ../lists/cosmic.txt | sort -k1,1 -k2,2 -k3,3n | awk 'NR % 4 == 1 { split($2, a, "T"); t = substr(a[2], 1, 8); gsub(":", "", t); n = split($2, b, "_"); p = substr(b[n], 1, 4); print $1"_"t"_"p"_E"$3 }'
} > uniform4_labels.txt
echo "uniform4_labels.txt: $(grep -vc '^#' uniform4_labels.txt) labels"
echo "$(date '+%F %T') DP_VERBOSE=${DP_VERBOSE:-0} md5 MakeAllSignalPlots.C $(md5sum MakeAllSignalPlots.C | cut -c1-8)" >> settings.txt
DP_VERBOSE=${DP_VERBOSE:-0} nice -n 10 apptainer exec --bind $XT_BINDS "$RE" root -l -b -q \
  -e "gSystem->SetBuildDir(\"$PWD/build\", kTRUE)" -e ".x MakeAllSignalPlots.C+" 2>&1 | grep -v "Info in <TCanvas::Print>\|Info in <TCanvas::SaveAs>" | tee logs/MakeAllSignalPlots.log
