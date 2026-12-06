#!/bin/bash
# Phase 4, Step 2: SATURATED candidates of each source pixel from the AllSaturated list, scanned PER PIXEL exactly as
# P157 was (your rule 2026-11-04: "any prior work in pixels that is not run like how 157 was run should not be used").
# For each pixel this is steps 1-2 of run_select_sat.sh <pixel>, unchanged (same awk, same buildtemplate.C arguments:
# DOMFRAC 0.30, SIABFRAC 0.50, AMIN 200, HEADROOM 100, SATURATEDSOURCE true, SOURCEPIXEL = the pixel, EVENTLIST = its
# listed entries); only the output folders move to pools_sat_list/P<NNN>/ so nothing of run_select_sat.sh's own outputs
# (lists157sat/, events157sat/, pool157sat/, nights157sat.txt) is touched. The merge (run_select_sat.sh step 3) is done
# later by run_allpixels.sh together with pool_sat_search/, as run_extend_sat.sh merged P157's two pools.
#   pools_sat_list/P<NNN>/lists/<night>.txt    the raw files (full paths)
#   pools_sat_list/P<NNN>/events/<night>.txt   "<file> <entry>"
#   pools_sat_list/P<NNN>/nights.txt
#   pools_sat_list/P<NNN>/pool/<night>/        index.txt, crosstalk_checks.txt, saturation.txt, pulses (buildtemplate.C)
#   pools_sat_list/P<NNN>/timing.txt           wall time, events, files, nights (for the all-pixel time estimate)
#   pools_sat_list/P<NNN>/done                 written last; a pixel with it is skipped on a rerun
# Usage: ./run_scan_sat_allpixels.sh "<pixel> [<pixel> ...]" [workers]    Needs a Kerberos ticket.
#   MODE=session (environment; 2026-11-04): each pixel's nights are scanned in ONE ROOT session (the same buildtemplate.C call
#   per night, one after another) instead of one container per night, and `workers` pixels run at once. The container start
#   per night was most of the 75 s per pixel. Default MODE=nights = as before (one container per night, `workers` nights at once).
#   POOLS=<folder> (environment, default pools_sat_list): where the per-pixel folders go.
#   SATLIST=<file> (environment, 2026-11-23): the candidate list ("<night> <merged file> <Test entry> <pixel> [...]"), default AllSaturated_pulse_list.txt.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
PIXELS=$1; W=${2:-8}; MODE=${MODE:-nights}; POOLS=${POOLS:-pools_sat_list}
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/templates; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
SATLIST=${SATLIST:-$PWD/AllSaturated_pulse_list.txt}   # SATLIST (environment, 2026-11-23, DECISIONS 111): another candidate list in the same format, e.g. this list + events a CorrectedData run flagged (SatTemplateSuggest.sh); default = the list library v1 was built from
ARCHIVE=/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output
RE=$XT_SIF
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
DOMFRAC=0.30; SIABFRAC=0.50; AMIN=200; HEADROOM=100   # as run_select_sat.sh (= run_scan.sh)
export RE BINDS SETUP DOMFRAC SIABFRAC AMIN HEADROOM
mkdir -p $LOGS/allpixels $POOLS
export MODE POOLS W SATLIST ARCHIVE
# buildtemplate.C compiled once, as run_select_sat.sh does (ACLiC skips it when buildtemplate_C.so is up to date)
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->CompileMacro("buildtemplate.C", "kO")' > $LOGS/allpixels/compile_buildtemplate_satscan.log 2>&1
scan_pixel() {
  PIXEL=$1; P=$(printf "P%03d" $PIXEL); D=$POOLS/$P
  if [ -f $D/done ]; then echo "$P: done already, skipped"; return; fi
  T0=$(date +%s)
  L=$D/lists; EV=$D/events; POOL=$D/pool
  rm -rf $D; mkdir -p $L $EV $POOL
  # ---- 1. candidates (run_select_sat.sh step 1) ----
  awk -v p=$PIXEL -v a=$ARCHIVE -v L=$L -v E=$EV '!/^#/{ for(i=4;i<=NF;i++) if($i==p){ print $2, $3 > E"/"$1".txt"; print a"/"$1"/"$2 > L"/"$1".tmp"; n++ } }
    END{ print n" candidate events" }' $SATLIST > /dev/null
  for f in $L/*.tmp; do sort -u $f > ${f%.tmp}.txt; rm $f; done
  ls $L | sed 's/\.txt//' | sort > $D/nights.txt
  NEV=$(cat $EV/*.txt | wc -l); NFI=$(cat $L/*.txt | wc -l); NNI=$(wc -l < $D/nights.txt)
  echo "$P saturated candidates: $NEV events, $NFI files, $NNI nights"
  # ---- 2. scan (run_select_sat.sh step 2, same buildtemplate.C call per night) ----
  bt_call() { echo "buildtemplate(\"$L/${1}.txt\",\"$POOL/$1.txt\",\"Test\",1000000,10.0,40,51,\"$POOL/$1\",$AMIN,$HEADROOM,230,250,8,1,$DOMFRAC,0,0,$PIXEL,false,$SIABFRAC,true,\"$EV/${1}.txt\");"; }
  if [ "$MODE" = session ]; then
    { echo "{"; for night in $(cat $D/nights.txt); do bt_call $night; done; echo "}"; } > $D/scan_session.C
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->Load("buildtemplate_C.so")' $D/scan_session.C 2>&1 | grep -v "does not exist" > $LOGS/allpixels/${P}_satscan_session.log
  else
    run_one() { night=$1
      apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->Load("buildtemplate_C.so")' \
        -e "buildtemplate(\"$L/${night}.txt\",\"$POOL/$night.txt\",\"Test\",1000000,10.0,40,51,\"$POOL/$night\",$AMIN,$HEADROOM,230,250,8,1,$DOMFRAC,0,0,$PIXEL,false,$SIABFRAC,true,\"$EV/${night}.txt\")" \
        2>&1 | grep -v "does not exist" > "$LOGS/allpixels/${P}_satscan_${night}.log"
    }
    export -f run_one; export PIXEL L EV POOL P
    cat $D/nights.txt | xargs -P "$W" -I{} bash -c 'run_one {}'
  fi
  grep -h "SATURATEDSOURCE:\|rejected events:\|rejected outliers:\|crosstalkremoval rejected:\|pulses averaged\|images with crosstalk whose" $LOGS/allpixels/${P}_satscan_*.log > $LOGS/allpixels/${P}_satscan_lines.txt
  NKEPT=$(cat $POOL/*/index.txt 2>/dev/null | grep -vc '^#')
  T1=$(date +%s)
  { echo "# $P saturated per-pixel scan (run_scan_sat_allpixels.sh), mode $MODE, workers $W"
    echo "# seconds events files nights kept"
    echo "$((T1-T0)) $NEV $NFI $NNI $NKEPT"; } > $D/timing.txt
  echo "$P scan: $NKEPT images kept in $POOL/, $((T1-T0)) s"
  date '+%F %T' > $D/done
}
export -f scan_pixel
if [ "$MODE" = session ]; then echo $PIXELS | tr ' ' '\n' | xargs -P "$W" -I{} bash -c 'scan_pixel {}'
else for PIXEL in $PIXELS; do scan_pixel $PIXEL; done; fi
