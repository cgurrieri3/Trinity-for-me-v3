#!/bin/bash
# run_applyAllSignal.sh <event list> <outdir> [scan dir] [pages] [pdfs]  (2026-11-14; pages 2026-11-15, plan i-have-updates-on-dreamy-rain step 1.2):
# applyAllSignal.C (the model CrosstalkRemoval.h) on the events of the list ("night file entry"). Reads <scan dir>/nights/<night>/events.root
# (scanAllSignal.C, default scan_all) or sources.root (../multiprimary/scanNsource.C, for the regression) and ../library/; writes <outdir>/.
# Settings: the model's AS_* environment variables (CrosstalkRemoval.h header); AS_VERBOSE (cout 0/1/2, default 1).
# A copy of the code + the list goes to <outdir>/build/, the settings and md5s to <outdir>/settings.txt.
# pages 1 (AllSignalPages.h): per event PNG pages, + PDFs (pdfs, default 1); then merged here, one file per page kind, events in label
# (= time) order, inside an event the files in name order: <name>_camera.pdf, _quadrant.pdf, _fit.pdf, _K.pdf (per SIAB ksum_S<s> then krecv_S<s>),
# _Kquad.pdf (per quadrant kquad_Q<q> then krecv_Q<q>); <name> = the outdir's last folder name; index.txt = per event the first page in each.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/allsignal; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
EV=$1; OUT=$2; SCAN=${3:-scan_all}; PAGES=${4:-0}; PDFS=${5:-1}; VERB=${AS_VERBOSE:-1}
{ [ -f "$EV" ] && [ -n "$OUT" ]; } || { echo "usage: run_applyAllSignal.sh <event list> <outdir> [scan dir] [pages] [pdfs]"; exit 1; }
[ -e "$OUT/DONE" ] && { echo "run_applyAllSignal.sh: $OUT already has DONE - give a new folder"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p "$OUT/build" $LOGS
awk '!/^#/{print $1}' "$EV" | sort -u | while read n; do f=$SCAN/nights/$n/events.root; [ -f $f ] || f=$SCAN/nights/$n/sources.root; [ -f $f ] && echo $f; done > "$OUT/files.txt"
cp applyAllSignal.C CrosstalkRemoval.h AllSignalPages.h ../multiprimary/fitNsource.h ../twoprimary/fit2primary.h run_applyAllSignal.sh "$EV" "$OUT/build/"
echo "$(date '+%F %T') VERBOSE=$VERB PAGES=$PAGES SCAN=$SCAN EV=$EV $(env | grep '^AS_' | sort | tr '\n' ' ')PDFS=$PDFS md5 applyAllSignal.C $(md5sum applyAllSignal.C | cut -c1-8) CrosstalkRemoval.h $(md5sum CrosstalkRemoval.h | cut -c1-8) AllSignalPages.h $(md5sum AllSignalPages.h | cut -c1-8) fitNsource.h $(md5sum ../multiprimary/fitNsource.h | cut -c1-8)" >> "$OUT/settings.txt"
nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q \
  -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
  -e "gSystem->SetBuildDir(\"$OUT/build\", kTRUE)" \
  -e ".x applyAllSignal.C+(\"$OUT/files.txt\",\"$EV\",\"$OUT\",$PAGES,$VERB,\"../library/CrosstalkTemplates_v1.root\",$PDFS)" 2>&1 | grep -v "Info in <TCanvas::Print>" | tee "$LOGS/applyAllSignal_$(basename $OUT).log"
# merged PDFs (pages + pdfs on)
if [ "$PAGES" != 0 ] && [ "$PDFS" != 0 ]; then NAME=$(basename "$OUT")
  echo "# page label camera quadrant fit K Kquad (first page of the event in ${NAME}_<kind>.pdf; 0 = none)" > "$OUT/index.txt"
  for k in camera quadrant fit K Kquad; do : > "$OUT/build/pdf_$k.txt"; done
  for d in $(ls -d "$OUT"/event_* 2>/dev/null | sort -V); do row="$(basename $d | sed 's/^event_//')"
    for k in camera quadrant fit K Kquad; do case $k in camera) fl=$(ls $d/camera_before_after.pdf 2>/dev/null);; quadrant) fl=$(LC_ALL=C ls $d/quadrant_Q*.pdf 2>/dev/null);;
        fit) fl=$(LC_ALL=C ls $d/fit_S*.pdf 2>/dev/null);; K) fl=$(for s in $(LC_ALL=C ls $d/ksum_S*.pdf 2>/dev/null); do echo $s; r=${s/ksum_S/krecv_S}; [ -f $r ] && echo $r; done);;
        Kquad) fl=$(for s in $(LC_ALL=C ls $d/kquad_Q*.pdf 2>/dev/null); do echo $s; r=${s/kquad_Q/krecv_Q}; [ -f $r ] && echo $r; done);; esac
      first=$(( $(wc -l < "$OUT/build/pdf_$k.txt") + 1 )); [ -n "$fl" ] || first=0; [ -n "$fl" ] && echo "$fl" >> "$OUT/build/pdf_$k.txt"; row="$row $first"; done
    echo "$row" >> "$OUT/index.txt"; done
  for k in camera quadrant fit K Kquad; do [ -s "$OUT/build/pdf_$k.txt" ] || continue
    pdfunite $(cat "$OUT/build/pdf_$k.txt") "$OUT/${NAME}_$k.pdf" && echo "$(date '+%F %T') ${NAME}_$k.pdf $(wc -l < "$OUT/build/pdf_$k.txt") pages"; done
fi
date > "$OUT/DONE"
