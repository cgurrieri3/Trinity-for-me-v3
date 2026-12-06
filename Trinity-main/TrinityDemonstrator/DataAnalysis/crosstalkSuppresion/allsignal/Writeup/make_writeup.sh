#!/bin/bash
# make_writeup.sh (allsignal/Writeup, 2026-11-16): builds CrosstalkRemoval.pdf (the note) and Flowchart.pdf / Flowchart.png.
#   ./make_writeup.sh            numbers + figures + LaTeX
#   ./make_writeup.sh --cost     also re-runs CostSplit.C on the two CorrectedData test files (-> build/cost_split.txt; ROOT container)
# Steps: 0 Kerberos check (/projects) | 1 (--cost) CostSplit.C | 1b CameraLayout.C (camera map, 2026-11-17) | 2 make_numbers.sh -> figures/fc_numbers.tex, tab_*.tex |
#        3 figures copied (decision plots, two example events) | 4 Flowchart (standalone, pdfcrop, png) | 5 the note (latexmk).
# LaTeX = $XT_LATEX_SIF (LATEX_CONTAINER overrides); ROOT = DataAnalysis/containers/rootandexact.sif.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
set -u
WD="$(dirname "$(readlink -f "$0")")"; AS="$WD/.."; cd "$WD"
CEDAR=/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator
ROOTC=$CEDAR/DataAnalysis/containers/rootandexact.sif
LATEX_CONTAINER=${LATEX_CONTAINER:-$XT_LATEX_SIF}
mkdir -p build figures/dp figures/ex logs

echo "== 0. /projects readable (Kerberos)"
ls "$CEDAR/DataAnalysis/CorrectedData/scripts" > /dev/null 2>&1 || { echo "cannot read /projects - run kinit"; exit 1; }

if [ "${1:-}" = --cost ]; then
  echo "== 1. CostSplit.C on the CorrectedData test files"
  O=/cedar/DataAnalysis/CorrectedData/Output
  { for x in "20241023/Merged_fc_cr_CoBo0_AsAd0_2024-10-23T04:32:12.658_0000.root R9b" "20260603/Merged_fc_cr_CoBo0_AsAd0_2026-06-03T06:03:56.762_0000.root R9a"; do
      set -- $x; apptainer exec --bind $CEDAR:/cedar,$XT_BINDS "$ROOTC" root -l -b -q "CostSplit.C(\"$O/$1\",\"$2\")" 2>&1 | grep -E '^R9'; done; } > build/cost_split.txt
  [ "$(wc -l < build/cost_split.txt)" -eq 20 ] || { echo "CostSplit.C: expected 20 lines"; cat build/cost_split.txt; exit 1; }
fi

echo "== 1b. camera map (CameraLayout.C: pixel, SIAB and quadrant positions from the model's CamBin / QuadOf, checks -> build/camera_layout.txt)"
apptainer exec --bind $CEDAR:/cedar,$XT_BINDS "$ROOTC" root -l -b -q \
  -e 'gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so")' \
  -e '.x CameraLayout.C+()' > logs/camera_layout.log 2>&1
grep -q '^checks failed 0$' build/camera_layout.txt && [ -f figures/CameraLayout_siabs.pdf ] && [ -f figures/CameraLayout_receivers.pdf ] \
  || { echo "CameraLayout.C failed, see logs/camera_layout.log"; tail -20 logs/camera_layout.log; exit 1; }

echo "== 2. numbers"
./make_numbers.sh || exit 1

echo "== 3. figures"
for f in page02_rms_per_class page03_rms_over_noise page04_rms_new_vs_old page05_K_per_class page06_K_vs_brightness page07_K_new_vs_old \
         page09_delays page10_by_night page11_provisional_KQ1 page12_HLED; do
  cp -p "$AS/decisionplots/png/$f.png" figures/dp/ || exit 1; done
E10=$AS/devset_v3/event_20241122_021734_0000_E10; E5=$AS/devset_v3/event_20241221_020803_0000_E5
for f in camera_before_after ksum_S2 kquad_Q2; do cp -p "$E10/$f.png" "figures/ex/E10_$f.png" || exit 1; done
for f in camera_before_after ksum_S15 ksum_S14; do cp -p "$E5/$f.png" "figures/ex/E5_$f.png" || exit 1; done
cp -p "$AS/dev/satfallback/ex2_on/event_20251219_042157_0000_E9/camera_before_after.png" figures/ex/E9sat_camera_before_after.png || exit 1   # Fig. sat (2026-11-20)
mkdir -p figures/edge && cp -p "$AS/edgecheck/EdgeArtefact.pdf" figures/edge/ || exit 1   # Fig. edge (2026-11-23, plotEdge.C)
md5sum figures/dp/*.png figures/ex/*.png figures/edge/*.pdf > build/figure_md5.txt

[ -f "$LATEX_CONTAINER" ] || { echo "No LaTeX container at $LATEX_CONTAINER"; exit 1; }
echo "== 4. flowchart"
apptainer exec --bind "$WD" "$LATEX_CONTAINER" latexmk -pdf -interaction=nonstopmode -halt-on-error -jobname=Flowchart Flowchart_standalone.tex > logs/latex_flowchart.log 2>&1 \
  || { echo "LaTeX (Flowchart) failed, see logs/latex_flowchart.log"; tail -20 logs/latex_flowchart.log; exit 1; }
apptainer exec --bind "$WD" "$LATEX_CONTAINER" pdfcrop --margins 10 Flowchart.pdf build/Flowchart_cropped.pdf > /dev/null && mv build/Flowchart_cropped.pdf Flowchart.pdf
[ "$(pdfinfo Flowchart.pdf | awk '/^Pages/{print $2}')" = 1 ] || { echo "Flowchart.pdf is not one page"; exit 1; }
pdftoppm -r 200 -png -singlefile Flowchart.pdf Flowchart
echo "== Wrote $WD/Flowchart.pdf and Flowchart.png"

echo "== 5. the note"
apptainer exec --bind "$WD" "$LATEX_CONTAINER" latexmk -pdf -interaction=nonstopmode -halt-on-error CrosstalkRemoval.tex > logs/latex_note.log 2>&1 \
  || { echo "LaTeX failed, see logs/latex_note.log and CrosstalkRemoval.log"; tail -25 logs/latex_note.log; exit 1; }
grep -E "LaTeX Warning: (Reference|There were undefined|Citation)|Overfull" CrosstalkRemoval.log | head -20 || true
echo "== Wrote $WD/CrosstalkRemoval.pdf ($(pdfinfo CrosstalkRemoval.pdf | awk '/^Pages/{print $2}') pages)"
