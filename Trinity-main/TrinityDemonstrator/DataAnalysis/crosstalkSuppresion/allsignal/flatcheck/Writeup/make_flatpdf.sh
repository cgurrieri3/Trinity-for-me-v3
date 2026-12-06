#!/bin/bash
# make_flatpdf.sh (flatcheck/Writeup, 2026-11-17): FlatPixels.pdf = the flat-pixel plots, tables (make_tables.sh) and text files in one PDF.
# 2026-11-20: + Section 2 sample events (make_samples.sh, pages from PF_SAMPLE=1 ../run_plotFlat.sh samples_flat_list.txt samples_flat.pdf).
# LaTeX in $XT_LATEX_SIF; the figures are the PDFs in ../timeline, ../overlay, ../samples_pages.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"; mkdir -p logs
./make_tables.sh || exit 1
./make_samples.sh || exit 1   # Section 2 (sample events), 2026-11-20
L=$XT_LATEX_SIF
apptainer exec --bind "$(dirname "$PWD")" "$L" latexmk -pdf -interaction=nonstopmode -halt-on-error FlatPixels.tex > logs/latex.log 2>&1 || { echo "LaTeX failed, see logs/latex.log"; tail -20 logs/latex.log; exit 1; }
grep -E "LaTeX Warning: (Reference|There were undefined)|Overfull" FlatPixels.log | head
echo "wrote $PWD/FlatPixels.pdf ($(pdfinfo FlatPixels.pdf | awk '/^Pages/{print $2}') pages)"
