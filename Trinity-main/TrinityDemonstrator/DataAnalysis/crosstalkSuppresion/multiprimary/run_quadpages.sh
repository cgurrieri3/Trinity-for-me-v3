#!/bin/bash
# run_quadpages.sh [workers]  (2026-11-08): your request "i need those quad plots for all the multiprimaries". Adds quadrant.png +
# quadrant.pdf (applytemplatesNsource.C PAGES 2 = the quadrant page only; every other file of the event folder is left as it is)
# to every event folder of the multi-source page sets made before the quadrant page existed, then merges <folder>_quadrant.pdf per
# folder in index.txt order (= the page order of the folder's other merged PDFs). The fit is re-run per event; it is deterministic
# (2026-11-08: re-runs reproduce summary.txt and camera_pe.txt exactly), so the page matches the event's other pages.
#   pages/primary1-5                 scan_all, secondaries >= 20 PE raw, folder by N   (pages/work/events.txt)
#   pages/real_sources/realN         scan_all, 20 PE, one folder per real N            (pages/real_sources/events_realN.txt)
#   pages/real_sources_fullscan/realN scan_v2, 20 PE, one folder per real N            (pages/real_sources_fullscan/events_realN.txt)
#   pages_10PE/primary1-5            scan_v2, secondaries >= 10 PE raw, folder by N    (pages_10PE/work/events.txt)
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
W=${1:-10}
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p logs

# quadrant pages for one event list: <list> <scan dir> <outdir, %d = N> <secPE> <work dir>
quad(){ LIST=$1; SCAN=$2; PAT=$3; SEC=$4; WD=$5
  mkdir -p $WD; cp $LIST $WD/events.txt; rm -f $WD/chunk_*; n=$(wc -l < $WD/events.txt); w=$(( n < W ? n : W ))
  split -n l/$w -d $WD/events.txt $WD/chunk_
  cp applytemplatesNsource.C fitNsource.h run_quadpages.sh $WD/
  for c in $WD/chunk_??; do k=$(basename $c)
    awk '{print $1}' $c | sort -u | while read nt; do echo $SCAN/nights/$nt/sources.root; done > $c.files
    mkdir -p $WD/build_$k
    ( nice -n 10 ionice -c2 -n7 timeout 2400 apptainer exec --bind $BINDS "$RE" root -l -b -q \
        -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
        -e "gSystem->SetBuildDir(\"$WD/build_$k\", kTRUE)" \
        -e ".x applytemplatesNsource.C+(\"$c.files\",\"$c\",\"$PAT\",2,0,\"../library/CrosstalkTemplates_v1.root\",1,0,1,\"\",$SEC)" \
        2>&1 | grep -v "Info in <TCanvas::Print>" > $c.log ) &
  done; wait
  echo "$(date '+%F %T') $PAT: $n events, $(cat $WD/chunk_??.log | grep -c '^wrote') quadrant pages written" | tee -a logs/quadpages.log
  # 2026-11-08: a worker is stopped after 40 min (ROOT hung on very short dash patterns in a test); report any older page
  find ${PAT/\%d/?} -maxdepth 2 -path '*/event_*/quadrant.pdf' ! -newer $WD/events.txt 2>/dev/null | head -20 | sed 's/^/NOT REDRAWN /' | tee -a logs/quadpages.log; }

# merged PDF of one folder, index.txt order
merge(){ d=$1; P=$(basename $d)
  files=$(awk '!/^#/{print $2}' $d/index.txt | while read l; do [ -f $d/event_$l/quadrant.pdf ] && echo $d/event_$l/quadrant.pdf; done)
  [ -n "$files" ] && pdfunite $files $d/${P}_quadrant.pdf
  echo "$(date '+%F %T') $d: $(grep -vc '^#' $d/index.txt) events, $(echo $files | wc -w) quadrant pages -> ${P}_quadrant.pdf" | tee -a logs/quadpages.log; }

echo "$(date '+%F %T') start, $W workers" | tee logs/quadpages.log
quad pages/work/events.txt scan_all "pages/primary%d" 20 pages/work_quad
for N in 1 2 3 4 5; do merge pages/primary$N; done
for f in pages/real_sources/events_real*.txt; do r=$(basename $f .txt | sed 's/events_//')
  quad $f scan_all pages/real_sources/$r 20 pages/real_sources/work_quad_$r; merge pages/real_sources/$r; done
for f in pages/real_sources_fullscan/events_real*.txt; do r=$(basename $f .txt | sed 's/events_//')
  quad $f scan_v2 pages/real_sources_fullscan/$r 20 pages/real_sources_fullscan/work_quad_$r; merge pages/real_sources_fullscan/$r; done
quad pages_10PE/work/events.txt scan_v2 "pages_10PE/primary%d" 10 pages_10PE/work_quad
for N in 1 2 3 4 5; do merge pages_10PE/primary$N; done
echo "$(date '+%F %T') all done" | tee -a logs/quadpages.log
touch QUADPAGES_DONE
