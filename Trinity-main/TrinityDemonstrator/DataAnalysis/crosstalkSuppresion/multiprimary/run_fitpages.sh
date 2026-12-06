#!/bin/bash
# run_fitpages.sh [workers]  (2026-11-08): your request "why no after put them in". Redraws fit.png + fit.pdf of every event folder
# (applytemplatesNsource.C PAGES 5 = the fit page only, nothing else written): the after-correction curve (data - the other
# sources' crosstalk) now in every panel, header on 3 lines. Then <folder>_fit.pdf merged again in index.txt order.
# Sets as run_quadpages.sh: pages/primary1-5, pages/real_sources/realN, pages/real_sources_fullscan/realN, pages_10PE/primary1-5.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
W=${1:-10}
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p logs

# fit pages for one event list: <list> <scan dir> <outdir, %d = N> <secPE> <work dir>
quad(){ LIST=$1; SCAN=$2; PAT=$3; SEC=$4; WD=$5
  mkdir -p $WD; cp $LIST $WD/events.txt; rm -f $WD/chunk_*; n=$(wc -l < $WD/events.txt); w=$(( n < W ? n : W ))
  split -n l/$w -d $WD/events.txt $WD/chunk_
  cp applytemplatesNsource.C fitNsource.h run_fitpages.sh $WD/
  for c in $WD/chunk_??; do k=$(basename $c)
    awk '{print $1}' $c | sort -u | while read nt; do echo $SCAN/nights/$nt/sources.root; done > $c.files
    mkdir -p $WD/build_$k
    ( nice -n 10 ionice -c2 -n7 timeout 2400 apptainer exec --bind $BINDS "$RE" root -l -b -q \
        -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
        -e "gSystem->SetBuildDir(\"$WD/build_$k\", kTRUE)" \
        -e ".x applytemplatesNsource.C+(\"$c.files\",\"$c\",\"$PAT\",5,0,\"../library/CrosstalkTemplates_v1.root\",1,0,1,\"\",$SEC)" \
        2>&1 | grep -v "Info in <TCanvas::Print>" > $c.log ) &
  done; wait
  echo "$(date '+%F %T') $PAT: $n events, $(cat $WD/chunk_??.log | grep -c '^wrote') fit pages written" | tee -a logs/fitpages.log
  # 2026-11-08: a worker is stopped after 40 min (ROOT hung on very short dash patterns in a test); report any older page
  find ${PAT/\%d/?} -maxdepth 2 -path '*/event_*/fit.pdf' ! -newer $WD/events.txt 2>/dev/null | head -20 | sed 's/^/NOT REDRAWN /' | tee -a logs/fitpages.log; }

# merged PDF of one folder, index.txt order
merge(){ d=$1; P=$(basename $d)
  files=$(awk '!/^#/{print $2}' $d/index.txt | while read l; do [ -f $d/event_$l/fit.pdf ] && echo $d/event_$l/fit.pdf; done)
  [ -n "$files" ] && pdfunite $files $d/${P}_fit.pdf
  echo "$(date '+%F %T') $d: $(grep -vc '^#' $d/index.txt) events, $(echo $files | wc -w) fit pages -> ${P}_fit.pdf" | tee -a logs/fitpages.log; }

echo "$(date '+%F %T') start, $W workers" | tee logs/fitpages.log
quad pages/work/events.txt scan_all "pages/primary%d" 20 pages/work_fit
for N in 1 2 3 4 5; do merge pages/primary$N; done
for f in pages/real_sources/events_real*.txt; do r=$(basename $f .txt | sed 's/events_//')
  quad $f scan_all pages/real_sources/$r 20 pages/real_sources/work_fit_$r; merge pages/real_sources/$r; done
for f in pages/real_sources_fullscan/events_real*.txt; do r=$(basename $f .txt | sed 's/events_//')
  quad $f scan_v2 pages/real_sources_fullscan/$r 20 pages/real_sources_fullscan/work_fit_$r; merge pages/real_sources_fullscan/$r; done
quad pages_10PE/work/events.txt scan_v2 "pages_10PE/primary%d" 10 pages_10PE/work_fit
for N in 1 2 3 4 5; do merge pages_10PE/primary$N; done
echo "$(date '+%F %T') all done" | tee -a logs/fitpages.log
touch FITPAGES_DONE
