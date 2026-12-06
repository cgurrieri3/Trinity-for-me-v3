#!/bin/bash
# run_redrawpages.sh [workers]  (2026-11-08): your requests "the lines on these plots primary#_before_after.pdf I dont like the thick
# lines keep all lines the same smaller thickness" and "the quarent plots lines are to thick have them be like they were in the
# 2primary care". Redraws EVERY page of every event folder (applytemplatesNsource.C PAGES 4: camera_before_after, before,
# after_same_scale, after_own_scale, fit, ksum_explained, quadrant; png + pdf) with the camera traces at one thin width and the PDF
# line scale 0.6 (PDFs now look like the PNGs). summary.txt, camera_pe.txt and index.txt are not touched. Then re-merges every folder
# PDF in index.txt order: <P>_before_after, _before, _after_same_scale, _after_own_scale, _fit, _K, _quadrant, and where they exist
# <P>_before_after_real_secondaries.pdf (index column 23 = 0, N > 1) and <P>_before_after_K_measured.pdf (K finite). Each merged PDF
# must keep its old page count (checked, logged).
# Same sets and event lists as run_quadpages.sh. The fit is re-run per event; it is deterministic, so the numbers are unchanged.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
W=${1:-10}
RE=$XT_SIF
BINDS=$XT_BINDS
LOG=logs/redrawpages.log; mkdir -p logs

cam(){ LIST=$1; SCAN=$2; PAT=$3; SEC=$4; WD=$5
  mkdir -p $WD; cp $LIST $WD/events.txt; rm -f $WD/chunk_*; n=$(wc -l < $WD/events.txt); w=$(( n < W ? n : W ))
  split -n l/$w -d $WD/events.txt $WD/chunk_
  cp applytemplatesNsource.C fitNsource.h run_redrawpages.sh $WD/
  for c in $WD/chunk_??; do k=$(basename $c)
    awk '{print $1}' $c | sort -u | while read nt; do echo $SCAN/nights/$nt/sources.root; done > $c.files
    mkdir -p $WD/build_$k
    ( nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q \
        -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
        -e "gSystem->SetBuildDir(\"$WD/build_$k\", kTRUE)" \
        -e ".x applytemplatesNsource.C+(\"$c.files\",\"$c\",\"$PAT\",4,0,\"../library/CrosstalkTemplates_v1.root\",1,1,1,\"\",$SEC)" \
        2>&1 | grep -v "Info in <TCanvas::Print>" > $c.log ) &
  done; wait
  echo "$(date '+%F %T') $PAT: $n events, $(cat $WD/chunk_??.log | grep -c '^wrote ') redrawn" | tee -a $LOG; }

pages(){ LC_ALL=C grep -ac '/Type */Page[^s]' "$1" 2>/dev/null || echo 0; }
mergeone(){ d=$1; out=$2; page=$3; sel=$4   # sel = awk condition on index.txt rows
  [ -f $out ] || [ "$5" = new ] || return 0
  old=$(pages $out)
  files=$(awk "!/^#/ && ($sel) {print \$2}" $d/index.txt | while read l; do [ -f $d/event_$l/$page.pdf ] && echo $d/event_$l/$page.pdf; done)
  [ -n "$files" ] || return 0
  pdfunite $files $out.tmp && mv $out.tmp $out
  new=$(pages $out); [ "$old" = "$new" ] && s=ok || s="PAGE COUNT CHANGED (was $old)"
  echo "$(date '+%F %T') $out: $new pages $s" | tee -a $LOG; }
merge(){ d=$1; P=$(basename $d)
  mergeone $d $d/${P}_before_after.pdf camera_before_after 1 new
  mergeone $d $d/${P}_before.pdf before 1 new
  mergeone $d $d/${P}_after_same_scale.pdf after_same_scale 1 new
  mergeone $d $d/${P}_after_own_scale.pdf after_own_scale 1 new
  mergeone $d $d/${P}_fit.pdf fit 1 new
  mergeone $d $d/${P}_K.pdf ksum_explained 1 new
  mergeone $d $d/${P}_quadrant.pdf quadrant 1 new
  mergeone $d $d/${P}_before_after_real_secondaries.pdf camera_before_after '$23 == 0 && $6 > 1'
  mergeone $d $d/${P}_before_after_K_measured.pdf camera_before_after '$9 != "nan" && $9 != "-nan"'; }

echo "$(date '+%F %T') start, $W workers" | tee $LOG
cam pages/work/events.txt scan_all "pages/primary%d" 20 pages/work_redraw
for N in 1 2 3 4 5; do merge pages/primary$N; done
for f in pages/real_sources/events_real*.txt; do r=$(basename $f .txt | sed 's/events_//')
  cam $f scan_all pages/real_sources/$r 20 pages/real_sources/work_redraw_$r; merge pages/real_sources/$r; done
for f in pages/real_sources_fullscan/events_real*.txt; do r=$(basename $f .txt | sed 's/events_//')
  cam $f scan_v2 pages/real_sources_fullscan/$r 20 pages/real_sources_fullscan/work_redraw_$r; merge pages/real_sources_fullscan/$r; done
cam pages_10PE/work/events.txt scan_v2 "pages_10PE/primary%d" 10 pages_10PE/work_redraw
for N in 1 2 3 4 5; do merge pages_10PE/primary$N; done
echo "$(date '+%F %T') all done" | tee -a $LOG
touch REDRAWPAGES_DONE
