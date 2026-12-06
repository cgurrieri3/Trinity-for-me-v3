#!/bin/bash
# run_pages.sh [Ns] [outroot] [workers] [scan dir] [event list]  (2026-11-06): your request "make sure all the PDFs are findable in like
# primary 1,2,3,4,5 folders storing the before correction post correction pngs". Every stored event with N sources (N in Ns, default
# 1-5) -> <outroot>/primaryN/event_<night_hhmmss_part_E#>/ with before.png, after_same_scale.png, after_own_scale.png,
# camera_before_after.png, fit.png, ksum_explained.png (+ the same as .pdf), summary.txt, camera_pe.txt; then per folder:
#   index.txt (time order = page order of the PDFs), primaryN_before_after.pdf, primaryN_before.pdf, primaryN_after_same_scale.pdf,
#   primaryN_after_own_scale.pdf, primaryN_fit.pdf, primaryN_K.pdf, primaryN_quadrant.pdf (2026-11-08), primaryN_Kquad.pdf (2026-11-09, MP_XSHIFT/MP_QUADK on), primaryN_before_after_real_secondaries.pdf (only events whose
#   secondaries are all real, i.e. >= 20 PE after the other sources' crosstalk). Mode B as applytemplatesNsource.C.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
NS=${1:-"1 2 3 4 5"}; OUTROOT=${2:-pages}; W=${3:-6}; SCAN=${4:-scan_all}; LIST=${5:-}; PATTERN=${6:-primary%d}; SECPE=${7:-20}
# PATTERN (2026-11-06): folder name under OUTROOT, %d = N sources of the event (e.g. real4 = a fixed folder); SECPE = secondary cut (PE raw)
# GUARD (2026-11-09, your rule "just dont override them"): the old results pages/, pages_10PE/, pages_10PE_iter/ (and anything
# inside them) and any folder that already has a DONE file are never written; choose a new folder.
R=$(readlink -m "$OUTROOT"); for P in pages pages_10PE pages_10PE_iter; do case "$R/" in "$PWD/$P/"*)
  echo "run_pages.sh: $OUTROOT is inside the protected $P/ (old results are never overwritten) - give a new folder"; exit 1;; esac; done
[ -e "$OUTROOT/DONE" ] && { echo "run_pages.sh: $OUTROOT already has DONE - give a new folder"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p $OUTROOT/work logs
if [ -n "$LIST" ]; then cp $LIST $OUTROOT/work/events.txt
else cat $SCAN/nights/????????/candidates.txt | awk -v ns="$NS" 'BEGIN{split(ns, a, " "); for(i in a) want[a[i]] = 1} !/^#/ && $NF == 1 && ($8 in want) {print $1, $2, $3, $8}' | sort -k1,1 -k2,2 -k3,3n > $OUTROOT/work/events.txt; fi
echo "$(date '+%F %T') $(wc -l < $OUTROOT/work/events.txt) events (N in $NS), $W workers" | tee $OUTROOT/work/driver.log
rm -f $OUTROOT/work/chunk_*; split -n l/$W -d $OUTROOT/work/events.txt $OUTROOT/work/chunk_
cp applytemplatesNsource.C fitNsource.h ../twoprimary/fit2primary.h run_pages.sh $OUTROOT/work/
for c in $OUTROOT/work/chunk_??; do k=$(basename $c)
  awk '{print $1}' $c | sort -u | while read n; do echo $SCAN/nights/$n/sources.root; done > $c.files
  mkdir -p $OUTROOT/work/build_$k
  ( nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q \
      -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
      -e "gSystem->SetBuildDir(\"$OUTROOT/work/build_$k\", kTRUE)" \
      -e ".x applytemplatesNsource.C+(\"$c.files\",\"$c\",\"$OUTROOT/$PATTERN\",1,0,\"../library/CrosstalkTemplates_v1.root\",1,1,1,\"_$k\",$SECPE)" \
      2>&1 | grep -v "Info in <TCanvas::Print>" > $c.log ) &
done
wait
echo "$(date '+%F %T') corrections done; merging" | tee -a $OUTROOT/work/driver.log
for d in $(ls -d $OUTROOT/*/ | grep -v "/work/$"); do P=$(basename $d); [ -n "$(ls $d/applied_summary_chunk_??.txt 2>/dev/null)" ] || continue
  # summaries of the chunks -> one, in time order (= the events list order); page number = line number
  head -1 $(ls $d/applied_summary_chunk_??.txt | head -1) | sed 's/^# label/# page label/' > $d/index.txt
  grep -hv '^#' $d/applied_summary_chunk_??.txt | sort -k2,2 -k3,3 -k4,4n | awk '{print NR, $0}' >> $d/index.txt
  rm -f $d/applied_summary_chunk_??.txt
  for kind in camera_before_after:before_after before:before after_same_scale:after_same_scale after_own_scale:after_own_scale fit:fit ksum_explained:K kquad_explained:Kquad quadrant:quadrant; do
    f=${kind%%:*}; name=${kind##*:}
    files=$(awk '!/^#/{print $2}' $d/index.txt | while read l; do [ -f $d/event_$l/$f.pdf ] && echo $d/event_$l/$f.pdf; done)
    [ -n "$files" ] && pdfunite $files $d/${P}_$name.pdf
  done
  real=""; [ "$P" = primary1 ] || real=$(awk '!/^#/ && $23 == 0 && $6 > 1 {print $2}' $d/index.txt | while read l; do echo $d/event_$l/camera_before_after.pdf; done)
  [ "$P" != primary1 ] && [ -n "$real" ] && pdfunite $real $d/${P}_before_after_real_secondaries.pdf
  echo "$(date '+%F %T') $P: $(grep -vc '^#' $d/index.txt) events, $(ls $d/*.pdf | wc -l) merged PDFs" | tee -a $OUTROOT/work/driver.log
done
touch $OUTROOT/DONE
