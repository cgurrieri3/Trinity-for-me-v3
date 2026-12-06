#!/bin/bash
# make_writeup.sh (injection/Writeup, 2026-11-23): InjectionTest.pdf = make_numbers.sh (numbers, tables, figures from the runs already made)
# + LaTeX in $XT_LATEX_SIF. Logs in logs/.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"; mkdir -p logs
./make_numbers.sh || exit 1
L=$XT_LATEX_SIF
apptainer exec --bind "$PWD" "$L" latexmk -pdf -interaction=nonstopmode -halt-on-error InjectionTest.tex > logs/latex.log 2>&1 || { echo "LaTeX failed, see logs/latex.log"; tail -25 logs/latex.log; exit 1; }
grep -E "LaTeX Warning: (Reference|There were undefined|Citation)|Overfull|Undefined control" InjectionTest.log | head
echo "wrote $PWD/InjectionTest.pdf ($(pdfinfo InjectionTest.pdf | awk '/^Pages/{print $2}') pages)"
