#!/bin/bash
# run_plotFlat.sh <event list> <out.pdf> (allsignal/flatcheck, 2026-11-17): plotFlat.C on a list "night file entry [label]".
# Pages go to <out>_pages/page_NNN.png (open from the chat) + page_NNN.pdf, joined into <out.pdf> (pdfunite); cout -> <out>.log (CHECK lines).
# PF_CHECK=1: also the MakeCamera comparison of the first event's rms map (event-plots skill: make_event_plots.sh + ComparePng.C) -> <out>_pages/check/.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
LIST=$1; PDF=$2
cd "$(dirname "$(readlink -f "$0")")"
[ -f "$LIST" ] || { echo "no list $LIST"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
D="$PWD/${PDF%.pdf}_pages"; rm -rf "$D"; mkdir -p build "$D"
PF_CHECK=${PF_CHECK:-0} apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"build\", kTRUE)" -e ".x plotFlat.C+(\"$LIST\",\"$D\")" 2>&1 | grep -v "^Info in" > "${PDF%.pdf}.log"
tail -1 "${PDF%.pdf}.log"
ls "$D"/page_*.pdf > /dev/null 2>&1 || { echo "no pages written"; tail -20 "${PDF%.pdf}.log"; exit 1; }
pdfunite "$D"/page_*.pdf "$PDF" && echo "$PDF: $(pdfinfo "$PDF" | awk '/^Pages/{print $2}') pages; PNG pages in $D"
if [ "${PF_CHECK:-0}" = 1 ]; then
  SK=$XT_EVENTPLOTS; C="$D/check"
  [ -n "$SK" ] || { echo "PF_CHECK=1 needs XT_EVENTPLOTS (folder with make_event_plots.sh + ComparePng.C, see paths.sh)"; exit 1; }
  H=$(grep -o 'hist [^ ]*' "${PDF%.pdf}.log" | head -1 | cut -d' ' -f2 | tr -d ')')
  echo "Output,Title,Histogram,File,Zaxis" > "$C/list.txt"; echo "check_makecamera,flatcheck,$H,$C/check_rms.root,PE" >> "$C/list.txt"
  "$SK/make_event_plots.sh" "$C/list.txt" "$C" > "$C/make_event_plots.log" 2>&1
  apptainer exec --bind /tmp:/tmp,$XT_BINDS "$RE" root -l -b -q "$SK/ComparePng.C(\"$C/check_new.png\",\"$C/check_makecamera.png\")" 2>&1 | grep -v "^Processing" | tee "$C/compare.txt"
fi
