#!/bin/bash
# make_cookiepdf.sh (cookie/Writeup, 2026-11-20): CookieEvents.pdf = 100 sampled cookie events (cookiePlots.C pages) + numbers/tables (make_tables.sh).
# LaTeX in $XT_LATEX_SIF; the figures are the PDFs in ../sample_pages.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"; mkdir -p logs
./make_tables.sh || exit 1
L=$XT_LATEX_SIF
apptainer exec --bind "$(dirname "$PWD")" "$L" latexmk -pdf -interaction=nonstopmode -halt-on-error CookieEvents.tex > logs/latex.log 2>&1 || { echo "LaTeX failed, see logs/latex.log"; tail -20 logs/latex.log; exit 1; }
grep -E "LaTeX Warning: (Reference|There were undefined)|Overfull" CookieEvents.log | head
echo "wrote $PWD/CookieEvents.pdf ($(pdfinfo CookieEvents.pdf | awk '/^Pages/{print $2}') pages)"
