#!/bin/bash
# make_changes.sh <old version folder> [name]   (allsignal/Writeup, 2026-11-23)
# A copy of the note that marks every change since an earlier version (latexdiff): added text blue and underlined, removed
# text red and struck through. The old version folder holds that version's CrosstalkRemoval.tex and fc_numbers.tex, e.g.
# build/v20261120 (saved before the 23 November update). Run after ./make_writeup.sh (it needs the new figures/fc_numbers.tex).
#   ./make_changes.sh build/v20261120            -> CrosstalkRemoval_changes_since_20261120.pdf
# The note prints its numbers through macros (figures/fc_numbers.tex), and latexdiff cannot see a macro whose value changed,
# so every number macro is first replaced by its value - the old note with the old values, the new note with the new values
# (build/changes/old_expanded.tex, new_expanded.tex). \dec{n} stays a macro (decision line numbers, unchanged for old decisions).
# The flowchart is a finished PDF inside the note, so its changes are listed on the first page instead of marked.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
set -u
WD="$(dirname "$(readlink -f "$0")")"; cd "$WD"
OLD=${1:?usage: make_changes.sh <old version folder> [name]}; TAG=$(basename "$OLD" | sed 's/^v//'); NAME=${2:-CrosstalkRemoval_changes_since_$TAG}
LATEX_CONTAINER=${LATEX_CONTAINER:-$XT_LATEX_SIF}
for f in "$OLD/CrosstalkRemoval.tex" "$OLD/fc_numbers.tex" CrosstalkRemoval.tex figures/fc_numbers.tex; do [ -r "$f" ] || { echo "make_changes: cannot read $f"; exit 1; }; done
B=build/changes; mkdir -p $B logs
expand(){ python3 - "$1" "$2" "$3" <<'EOF'
import re, sys
tex, nums, out = sys.argv[1:4]
vals = {}
for l in open(nums):
    m = re.match(r'\\def\\([A-Za-z]+)\{(.*)\}%', l)
    if m: vals[m.group(1)] = m.group(2)
s = open(tex).read()
head, body = s.split('\\begin{document}', 1)
n = 0
for k in sorted(vals, key=len, reverse=True):
    pat = re.compile(r'\\' + k + r'(?![A-Za-z@])')
    body, c = pat.subn(lambda m: vals[k], body); n += c
open(out, 'w').write(head + '\\begin{document}' + body)
print(f"{tex}: {n} macro uses replaced by their values ({len(vals)} macros in {nums})")
EOF
}
expand "$OLD/CrosstalkRemoval.tex" "$OLD/fc_numbers.tex" $B/old_expanded.tex || exit 1
expand CrosstalkRemoval.tex figures/fc_numbers.tex $B/new_expanded.tex || exit 1
apptainer exec --bind "$WD" "$LATEX_CONTAINER" latexdiff --type=UNDERLINE --math-markup=whole --append-textcmd=src --append-safecmd=tool,dec,XRh $B/old_expanded.tex $B/new_expanded.tex > $NAME.tex 2> logs/latexdiff.log \
  || { echo "latexdiff failed, see logs/latexdiff.log"; tail logs/latexdiff.log; exit 1; }
# first-page note: what the marks mean, which version is compared, the flowchart changes
DATEOLD=$(grep -m1 -o '\\date{[^}]*}' "$OLD/CrosstalkRemoval.tex" | sed 's/\\date{//; s/}//')
# CHANGES_FLOW (2026-11-24): the flowchart sentence of that note; default = the 23 November one (vs build/v20261120)
FLOW=${CHANGES_FLOW:-'The flowchart (Fig.~\ref{fig:flow}) is shown in its new form; it changed in box 4d (the quadrant step uses the 2-cycle stop too) and in the round box (iv) (the 2-cycle stop).'}
python3 - "$NAME.tex" "$DATEOLD" "$FLOW" <<'EOF'
import sys
p, d, flow = sys.argv[1:4]; s = open(p).read()
note = (r'\noindent\fbox{\parbox{\dimexpr\textwidth-2\fboxsep-2\fboxrule}{\small\textbf{Copy with the changes marked} since the version '
        r'of ' + d + r': \DIFadd{added text}, \DIFdel{removed text}. Numbers, code lines and their sources are compared by value. '
        + flow + r' The note itself, without marks: \texttt{CrosstalkRemoval.pdf}.}}'
        '\n\\vspace{6pt}\n\n')
key = r'\thispagestyle{empty}'
assert s.count(key) == 1, 'no \\thispagestyle{empty}'
s = s.replace(key, key + '\n' + note, 1)
open(p, 'w').write(s)
EOF
apptainer exec --bind "$WD" "$LATEX_CONTAINER" latexmk -pdf -interaction=nonstopmode -halt-on-error $NAME.tex > logs/latex_changes.log 2>&1 \
  || { echo "LaTeX failed, see logs/latex_changes.log"; tail -25 logs/latex_changes.log; exit 1; }
echo "make_changes: wrote $WD/$NAME.pdf ($(pdfinfo $NAME.pdf | awk '/^Pages/{print $2}') pages); additions $(grep -c '\\DIFadd' $NAME.tex) / deletions $(grep -c '\\DIFdel' $NAME.tex) marks"
