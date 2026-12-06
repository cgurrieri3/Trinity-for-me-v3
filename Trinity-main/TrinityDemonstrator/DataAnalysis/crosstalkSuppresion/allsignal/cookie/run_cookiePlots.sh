#!/bin/bash
# run_cookiePlots.sh <candidates> <outdir> [nFlash 50] [nNoFlash 50] (allsignal/cookie, 2026-11-20): cookiePlots.C -> <outdir>/page_NNN.png/.pdf,
# pages.txt, events.txt; cout -> <outdir>.log (CHECK / FAIL lines). Writeup/make_cookiepdf.sh builds CookieEvents.pdf from them.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
LIST=$1; OUT=$2; NF=${3:-50}; NO=${4:-50}
cd "$(dirname "$(readlink -f "$0")")"
[ -f "$LIST" ] || { echo "no list $LIST"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
D="$PWD/$OUT"; [ -d "$D" ] && rm -r "$D"; mkdir -p build "$D"
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"build\", kTRUE)" -e ".x cookiePlots.C+(\"$LIST\",\"$D\",$NF,$NO)" 2>&1 | grep -v "^Info in" > "$D.log"
tail -1 "$D.log"; grep -c CHECK "$D.log"
