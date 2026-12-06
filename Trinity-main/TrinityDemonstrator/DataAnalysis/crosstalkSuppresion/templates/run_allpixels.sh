#!/bin/bash
# Phase 4 (plan ~/.claude/plans/i-want-to-create-melodic-twilight.md): the per-pixel chain for any source pixel, the SAME macros
# and arguments as P157's drivers (run_merge_pixel.sh, run_buildtemplates.sh, run_select_sat.sh / run_extend_sat.sh merge,
# run_split10_sat.sh, run_buildtemplates_sat.sh, applytemplates_camera.C, applytemplates_sat.C), which are not touched.
#
# Usage: ./run_allpixels.sh <profile> <outroot> "<pixel> [<pixel> ...]" [stages] [workers]
#   profile  old  = P157's original settings (Step 3 check: must reproduce response157/, response157sat/, held-out summaries)
#            prod = your settings of 2026-11-04 (pedestal 0-99, 10% held-out, no hand vetoes, nights 20241001-20251231,
#                   glitch burst-night veto, MAXRUN 4, LOWSTAT 10, flat-state events left out, step 7 flag-only, no saturated
#                   noise cut)
#   outroot  e.g. library (-> library/PrimaryPixel<NNN>/data/...) or chaincheck_old
#   stages   comma list, default all: umerge,ubuild,uapply,smerge,ssplit,sbuild,sapply (data) and index,templates,images,uplots,
#            ucorr,scorr,layout (the library folders figures/, templates/, images/, gifs/ next to data/). The overlays are a
#            separate later pass (your choice 2026-11-04): stages uover,sover write to /projects/.../DataAnalysis/crosstalk/overlays/
#            and link library/PrimaryPixel<NNN>/figures/overlays to it
#   workers  pixels run in parallel (default 1); every stage of one pixel runs on the same worker, back to back
# Every stage writes <dir>/data/done_<stage> and one line "<stage> <seconds> <events>" to <dir>/data/timing.txt; a stage with
# its done file is skipped on a rerun (delete the file to redo it). Logs: <dir>/data/logs/<stage>.log
# Needs a Kerberos ticket.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
PROFILE=$1; OUTROOT=$2; PIXELS=$3; STAGES=${4:-umerge,ubuild,uapply,smerge,ssplit,sbuild,sapply,index,templates,images,ucorr,scorr,layout}; W=${5:-1}
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/templates; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
[ -n "$PIXELS" ] || { echo "usage: $0 <old|prod> <outroot> \"<pixels>\" [stages] [workers]"; exit 1; }
[ "$PIXELS" = all ] && PIXELS=$(seq -s ' ' 0 255)
# ---------------- settings ----------------
# 2026-11-23 (DECISIONS 111, for building a missing saturated template from events a CorrectedData run flagged; defaults = library v1):
#   SATPOOLS=<folder>  the per-pixel saturated pools read by smerge/index (default pools_sat_list; run_scan_sat_allpixels.sh POOLS=)
#   XT_NIGHTLAST=<YYYYMMDD>  end of the prod night range (default 20251231)
SATPOOLS=${SATPOOLS:-pools_sat_list}
case $PROFILE in
  old)  PEDFIRST=150; PEDLAST=219; HELDOUTEVERY=0; UVETO=veto.txt; SVETO=""; NIGHTFIRST=0; NIGHTLAST=99999999
        REJSIGMA=6; REJMINPE=10; NOISEMAX=1.5; MAXRUN=0; LOWSTAT=0; FLATSKIP=0; STEP7FLAG=0 ;;
  prod) PEDFIRST=0; PEDLAST=99; HELDOUTEVERY=10; UVETO=veto_glitchnights.txt; SVETO=veto_glitchnights.txt; NIGHTFIRST=20241001; NIGHTLAST=${XT_NIGHTLAST:-20251231}
        REJSIGMA=6; REJMINPE=10; MAXRUN=4; LOWSTAT=10
        FLATSKIP=1     # flat-state events flagged and left out (your decision 2026-11-04)
        STEP7FLAG=1    # step 7 rejects nothing; events beyond max(6 sigma, 10 PE) are flagged in step7_flagged.txt (your decision 2026-11-04)
        NOISEMAX=1e9   # saturated quadrant noise cut off (your decision 2026-11-04; the unsaturated case-3 cut CASE3NOISEMAX stays 1.5)
        [ -f veto_glitchnights.txt ] || { echo "prod needs veto_glitchnights.txt"; exit 1; } ;;
  *) echo "profile must be old or prod"; exit 1 ;;
esac
# UCAP (environment, 2026-11-04, your choice "only applying the 1000 to new starts"): the unsaturated merge keeps at most UCAP
# images, chosen by mergepulses.C round-robin over the nights (version 1's way); unset = every candidate
SPLIT=1500; SNMIN=3; CASE3NOISEMAX=1.5                                         # as run_buildtemplates.sh
SAMEBIN_PE=4; NEIGHBOUR_PE=10; ELSEWHERE_PE=14; TAKE_ALL=1000000               # as run_merge_pixel.sh / run_select_sat.sh
ARCHIVE=/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output
RE=$XT_SIF
BINDS=$XT_BINDS,/tmp:/tmp
INC='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include");'
FILTER='does not exist\|Info in <TCanvas::Print>\|png file .* has been created\|Info in <TUnixSystem::ACLiC>'
export SATPOOLS PROFILE OUTROOT STAGES PEDFIRST PEDLAST HELDOUTEVERY UVETO SVETO NIGHTFIRST NIGHTLAST REJSIGMA REJMINPE NOISEMAX MAXRUN LOWSTAT FLATSKIP STEP7FLAG
export XTALK_FASTMARKERS=1   # plot macros draw event points as small dots: ROOT's batch PNG renderer needs ~350x longer for filled
                             # circles (one 256-panel page of 1959 events took > 45 min); unset = the old look
export UCAP MAXPIX SPLIT SNMIN CASE3NOISEMAX SAMEBIN_PE NEIGHBOUR_PE ELSEWHERE_PE TAKE_ALL ARCHIVE RE BINDS INC FILTER
mkdir -p $OUTROOT $LOGS/allpixels
echo "$(date '+%F %T') run_allpixels.sh $PROFILE $OUTROOT [$PIXELS] stages $STAGES workers $W" >> $LOGS/allpixels/runs.txt
# compile every macro once before the workers start (ACLiC then only loads the up-to-date .so)
for m in buildtemplates.C buildtemplates_sat.C applytemplates_camera.C applytemplates_sat.C linearity.C pixeloverlays.C combinedtraces.C crosstalkimagepng.C floorruncorrelation.C cameraimages.C maketemplatefiles.C heldoutdiag.C paircorrelation_many.C pixeloverlays_many.C; do
  apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" -e "gSystem->CompileMacro(\"$m\", \"k\")" > $LOGS/allpixels/compile_${m%.C}.log 2>&1
done

one_pixel() {
  # memory guard (2026-11-04, observations run on this machine): a worker starts its next pixel only while at least
  # MEMFREE_GB (default 5) GB are available; it waits (checking every 60 s) otherwise
  # slot guard (2026-11-04, when the 1000-event cap was switched on for pixels not started yet): at most MAXPIX pixels at once,
  # counting pixels of an earlier driver that are still running (top-level "bash -c one_pixel N" processes)
  # (a pixel waiting here sleeps; one whose top-level process has a "sleep" child is waiting, not working, and is not counted)
  active() { ps -eo pid,ppid,args | awk '$3=="bash" && $4=="-c" && $5=="one_pixel"{p[$1]=$2} $3=="sleep"{sl[$2]=1}
                                        END{n=0; for(k in p) if(!(p[k] in p) && !(k in sl)) n++; print n}'; }
  while [ $(active) -gt ${MAXPIX:-999} ]; do sleep $((50 + RANDOM % 20)); done
  while [ $(awk '/MemAvailable/{print int($2/1048576)}' /proc/meminfo) -lt ${MEMFREE_GB:-5} ]; do sleep 60; done
  PIXEL=$1; P=$(printf "P%03d" $PIXEL); D=$OUTROOT/PrimaryPixel$(printf "%03d" $PIXEL)/data; mkdir -p $D/logs
  [ -f $D/settings.txt ] || echo "profile $PROFILE; unsaturated sample cap ${UCAP:-none (every candidate)}; started $(date '+%F %T')" > $D/settings.txt
  inrange() { awk -v a=$NIGHTFIRST -v b=$NIGHTLAST '{n=$0; sub(/.*\//,"",n); if(n+0 >= a && n+0 <= b) print}'; }
  stage() { local s=$1; shift; [[ ",$STAGES," == *",$s,"* ]] || return 0; [ -f $D/done_$s ] && return 0
    # retry (2026-11-05): the NFS service ticket of /projects lapsed for ~10 min (15:21-15:31) and every stage started then
    # failed with "Permission denied"; such a failure is retried after 5 min, up to 3 times
    local t0=$(date +%s) st try
    for try in 1 2 3 4; do "$@" > $D/logs/$s.log 2>&1; st=$?
      [ $st -eq 0 ] && break; grep -q "Permission denied" $D/logs/$s.log || break
      [ $try -lt 4 ] && { echo "$P: stage $s hit Permission denied (try $try), retrying in 5 min" >> $D/logs/retries.log; sleep 300; }
    done
    echo "$s $(( $(date +%s) - t0 )) $(stage_events $s)" >> $D/timing.txt
    [ $st -eq 0 ] && date '+%F %T' > $D/done_$s || echo "$P: stage $s FAILED (exit $st), see $D/logs/$s.log"; }
  stage_events() { case $1 in umerge) grep -vc '^#' $D/images_unsat/index.txt 2>/dev/null ;; smerge) grep -vc '^#' $D/images_sat/index.txt 2>/dev/null ;;
                   index) echo "$(grep -vc '^#' $D/index_build_used_unsat.txt 2>/dev/null)+$(grep -vc '^#' $D/index_build_used_sat.txt 2>/dev/null)" ;;
                   *) echo - ;; esac; }
  # ---- unsaturated ----
  s_umerge() {   # run_merge_pixel.sh: dirs = pool/<night> of nights_scanned.txt (here also inside the night range)
    for n in $(cat nights_scanned.txt); do [ -f pool/$n/index.txt ] && echo pool/$n; done | inrange > $D/dirs_unsat.txt
    rm -rf $D/images_unsat
    apptainer exec --bind $BINDS "$RE" root -l -b -q \
      'mergepulses.C("'$D/dirs_unsat.txt'","'$D/images_unsat'","'$D/template_source_unsat.txt'",'${UCAP:-$TAKE_ALL}','$TAKE_ALL',1.0,0,4096,-400,510,20,4075,true,"lists",30,0.05,3.0,"'$UVETO'","'$ARCHIVE'",true,'$NEIGHBOUR_PE,$ELSEWHERE_PE',true,'$SAMEBIN_PE,$PIXEL')' \
      2>&1 | grep -v "does not exist"; [ -s $D/images_unsat/index.txt ]; }
  s_ubuild() { apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" \
      "buildtemplates.C+($PIXEL,\"$D/images_unsat/index.txt\",\"$D/response_unsat\",$PEDFIRST,$PEDLAST,$SPLIT,$REJSIGMA,$REJMINPE,$SNMIN,$CASE3NOISEMAX,230,250,rawpath::kArchive,$HELDOUTEVERY,$FLATSKIP,$STEP7FLAG)" \
      2>&1 | grep -v "$FILTER"; [ -s $D/response_unsat/events.txt ]; }
  s_uapply() { apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" \
      "applytemplates_camera.C+($PIXEL,\"$D/response_unsat\",\"$D/applied_unsat\",$PEDFIRST,$PEDLAST,$SPLIT)" \
      2>&1 | grep -v "$FILTER"; [ -s $D/applied_unsat/heldout_summary.txt ]; }
  # ---- saturated ----
  s_smerge() {   # run_select_sat.sh + run_extend_sat.sh: its own AllSaturated scan (pools_sat_list/P<NNN>/) + its search-pool nights
    local L=$D/lists_sat; rm -rf $L; mkdir -p $L
    [ -f $SATPOOLS/$P/done ] || { echo "no $SATPOOLS/$P (run_scan_sat_allpixels.sh)"; return 1; }
    cp $SATPOOLS/$P/lists/*.txt $L/
    { for n in $(cat $SATPOOLS/$P/nights.txt); do d=$SATPOOLS/$P/pool/$n
        [ -s $d/index.txt ] && [ $(grep -vc '^#' $d/index.txt) -gt 0 ] && echo $d; done
      for d in pool_sat_search/*/; do n=$(basename $d)
        [ $PROFILE = old ] && grep -qx $n pool_sat_search_added_after_20261103.txt && continue
        [ -s $d/index.txt ] && awk -v p=$PIXEL '!/^#/ && $5==p {f=1} END{exit !f}' $d/index.txt || continue
        cp lists_sat_search/$n.txt $L/; echo pool_sat_search/$n; done
    } | inrange | awk '{n=$0; sub(/.*\//,"",n); print n, $0}' | sort | awk '{print $2}' > $D/dirs_sat.txt
    rm -rf $D/images_sat
    apptainer exec --bind $BINDS "$RE" root -l -b -q \
      'mergepulses.C("'$D/dirs_sat.txt'","'$D/images_sat'","'$D/template_source_sat.txt'",'$TAKE_ALL','$TAKE_ALL',1.0,0,4096,-400,510,-1,4075,true,"'$L'",30,0.05,3.0,"'$SVETO'","'$ARCHIVE'",true,'$NEIGHBOUR_PE,$ELSEWHERE_PE',true,'$SAMEBIN_PE,$PIXEL')' \
      2>&1 | grep -v "does not exist"; [ -s $D/images_sat/index.txt ]; }
  s_ssplit() {   # run_split10_sat.sh: all nights in time order, every 10th held out
    local IMG=$D/images_sat
    awk '!/^#/ && NF{ n=$NF; gsub(/[()]/,"",n); sub(/.*\//,"",n); print n }' $IMG/index.txt | sort | uniq -c \
      | awk '{k++; print $2, $1, (k%10==0 ? "heldout10" : "build90")}' > $IMG/.side
    for w in build90 heldout10; do
      awk -v w=$w '$3==w{print $1, $2}' $IMG/.side > $IMG/.w
      { echo "# $P SATURATED, $IMG/ nights $( [ $w = build90 ] && echo 'USED TO BUILD' || echo 'HELD OUT (never in an overlay or template)' ): $(wc -l < $IMG/.w) nights, $(awk '{s+=$2} END{print s+0}' $IMG/.w) events"
        echo "# 10% split (run_split10_sat.sh's rule, run_allpixels.sh): all $IMG/ nights in time order, every 10th night held out, the rest build"
        echo "# night  events"; cat $IMG/.w; } > $IMG/nights_$w.txt
      { grep '^#' $IMG/index.txt
        awk 'FNR==NR{k[$1]=1; next} !/^#/ && NF{ n=$NF; gsub(/[()]/,"",n); sub(/.*\//,"",n); if(n in k) print }' $IMG/.w $IMG/index.txt
      } > $IMG/index_$w.txt
    done
    rm -f $IMG/.side $IMG/.w
    for w in build90 heldout10; do echo "index_$w: $(grep -vc '^#' $IMG/index_$w.txt) images, $(grep -vc '^#' $IMG/nights_$w.txt) nights"; done; }
  s_sbuild() { apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" \
      "buildtemplates_sat.C+($PIXEL,\"$D/images_sat/index_build90.txt\",\"$D/images_sat/index_heldout10.txt\",\"$D/response_sat\",$PEDFIRST,$PEDLAST,$REJSIGMA,$REJMINPE,$SNMIN,$NOISEMAX,rawpath::kArchive,$MAXRUN,$LOWSTAT,$FLATSKIP,$STEP7FLAG)" \
      2>&1 | grep -v "$FILTER"; [ -s $D/response_sat/events.txt ]; }
  s_sapply() { apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" \
      "applytemplates_sat.C+($PIXEL,-1,\"$D/response_sat\",\"$D/images_sat/index_build90.txt\",\"$D/applied_sat\",\"\",$PEDFIRST,$PEDLAST,2,0,230,250,rawpath::kArchive,0)" \
      2>&1 | grep -v "$FILTER"; [ -s $D/applied_sat/heldout_summary.txt ]; }
  # ---- the library folders (plan Step 6): figures/, templates/, images/, gifs/ next to data/ ----
  local L=$(dirname $D); local F=$L/figures
  s_index() {   # build events that made the templates (flat-state events are not in them), floor runs, receivers, display pair
    awk 'FNR==NR{ if(!/^#/ && $5=="build") k[$1]=1; next } /^#/ || ($1 in k)' $D/response_unsat/events.txt $D/images_unsat/index.txt > $D/index_build_used_unsat.txt
    awk 'FNR==NR{ if(!/^#/ && $5=="build" && $NF=="-") k[$1]=1; next } /^#/ || ($1 in k)' $D/response_sat/events.txt $D/images_sat/index.txt > $D/index_build_used_sat.txt
    { echo "# $P saturated candidates: file event floor_run ($SATPOOLS/$P/pool/*/saturation.txt + pool_sat_search/*/saturation.txt), run_allpixels.sh"
      cat $SATPOOLS/$P/pool/*/saturation.txt pool_sat_search/*/saturation.txt 2>/dev/null | awk -v p=$PIXEL '!/^#/ && $5==p {print $2, $4, $6}'; } > $D/floorruns_sat.txt
    grep '^# u_ns' $D/response_unsat/templates_mates_low_linear.txt | tr ' ' '\n' | grep '^P' | tr -d P | paste -sd, > $D/receivers_mates.txt
    grep '^# u_ns' $D/response_unsat/templates_quadrant_linear.txt | tr ' ' '\n' | grep '^P' | tr -d P | paste -sd, > $D/receivers_quadrant.txt
    awk '!/^#/ && $5=="SIAB_mate"{print $1, $10}' $D/response_unsat/proportionality.txt | sort -k2 -gr | head -1 | awk '{print $1}' > $D/display_pair.txt
    awk '!/^#/ && $5=="quadrant"{print $1, $13}' $D/response_unsat/proportionality.txt | sort -k2 -gr | head -1 | awk '{print $1}' >> $D/display_pair.txt
    echo "build used: $(grep -vc '^#' $D/index_build_used_unsat.txt) unsaturated, $(grep -vc '^#' $D/index_build_used_sat.txt) saturated; display pair $(tr '\n' ' ' < $D/display_pair.txt)"
    [ -s $D/receivers_mates.txt ] && [ -s $D/receivers_quadrant.txt ]; }
  s_templates() { apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" \
      "maketemplatefiles.C+($PIXEL,\"$D/response_unsat\",\"$D/response_sat\",\"$L/templates\")" 2>&1 | grep -v "$FILTER"; ls $L/templates/P*.txt > /dev/null; }
  s_images() {  # every build event used for the templates, log + linear, no GIF
    for k in unsaturated saturated; do local idx=$D/index_build_used_${k:0:5}.txt; [ $k = saturated ] && idx=$D/index_build_used_sat.txt; [ $k = unsaturated ] && idx=$D/index_build_used_unsat.txt
      rm -rf $L/images/$k; mkdir -p $L/images/$k
      apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" \
        "crosstalkimagepng.C+(\"$idx\",\"$L/images/$k/log\",\"\",0,1,\"$L/images/$k/selected_images.txt\",230,250,40,rawpath::kArchive,\"$L/images/$k/linear\")" 2>&1 | grep -v "$FILTER" | tail -3
    done; ls $L/images/unsaturated/log > /dev/null; }
  OVROOT=$XT_OVERLAYS   # your choice 2026-11-04
  ovjobs() {    # the overlay variants of one chain as pixeloverlays_many.C jobs: all 256 in ADC, normalised for the source + 63 receivers,
                # and (unsaturated) the 1500 ADC split versions; one read of the events for all of them
    local idx=$1 out=$2 cb=$3 R64="$PIXEL,$(cat $D/receivers_mates.txt),$(cat $D/receivers_quadrant.txt)" ALL=$(seq -s, 0 255)
    echo "$PIXEL $idx $out $PEDFIRST $PEDLAST $ALL 0 0 1e9 $cb"
    for nm in 1 2; do [ $cb = 1 ] && [ $nm = 1 ] && continue; echo "$PIXEL $idx $out $PEDFIRST $PEDLAST $R64 $nm 0 1e9 $cb"; done
    if [ $cb = 0 ]; then for rg in "0 $SPLIT" "$SPLIT 1e9"; do for nm in 0 1 2; do echo "$PIXEL $idx $out $PEDFIRST $PEDLAST $R64 $nm $rg $cb"; done; done; fi; }
  linkoverlays() { mkdir -p $F; [ -L $F/overlays ] || { [ -d $F/overlays ] && rm -rf $F/overlays; ln -s $OVROOT/$(basename $L) $F/overlays; }; }
  s_ucorr() {   # unsaturated correlation plots (in the batch)
    local idx=$D/index_build_used_unsat.txt C=$F/correlation/unsaturated; mkdir -p $C
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "linearity.C+($PIXEL,\"$idx\",\"$C\",$PEDFIRST,$PEDLAST)" 2>&1 | grep -v "$FILTER" | tail -2
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "pixeloverlays.C+($PIXEL,\"$idx\",\"$C\",$PEDFIRST,$PEDLAST,230,250,rawpath::kArchive,\"none\",0,0,1e9,0)" 2>&1 | grep -v "$FILTER" | tail -1
    rmdir $C/overlays 2>/dev/null
    { for r in $(tr , ' ' < $D/receivers_mates.txt); do for rg in "0 1e9" "0 $SPLIT" "$SPLIT 1e9"; do echo "$C/linearity$PIXEL.txt $PIXEL $r $C $rg - -"; done; done
      for r in $(tr , ' ' < $D/receivers_quadrant.txt); do for rg in "0 1e9" "0 $SPLIT" "$SPLIT 1e9"; do echo "$C/correlation${PIXEL}_all256_events.txt $PIXEL $r $C $rg - -"; done; done; } > $D/paircorr_unsat_jobs.txt
    apptainer exec --bind $BINDS "$RE" root -l -b -q "paircorrelation_many.C+(\"$D/paircorr_unsat_jobs.txt\")" 2>&1 | grep "paircorrelation_many"
    ls $C/correlation_P*_vs_P$PIXEL.png > /dev/null; }
  s_scorr() {   # saturated correlation plots, combined unsaturated + saturated, floor run on x (in the batch; needs ucorr)
    local idx=$D/index_build_used_sat.txt C=$F/correlation/saturated M=$F/correlation/combined FR=$D/floorruns_sat.txt CU=$F/correlation/unsaturated; mkdir -p $C $M
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "linearity.C+($PIXEL,\"$idx\",\"$C\",$PEDFIRST,$PEDLAST)" 2>&1 | grep -v "$FILTER" | tail -2
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "pixeloverlays.C+($PIXEL,\"$idx\",\"$C\",$PEDFIRST,$PEDLAST,230,250,rawpath::kArchive,\"none\",0,0,1e9,1)" 2>&1 | grep -v "$FILTER" | tail -1
    rmdir $C/overlays 2>/dev/null
    { for r in $(tr , ' ' < $D/receivers_mates.txt); do echo "$C/linearity$PIXEL.txt $PIXEL $r $C 0 1e9 - -"; echo "$C/linearity$PIXEL.txt $PIXEL $r $C 0 1e9 - $FR"
        for rg in "0 1e9" "$SPLIT 1e9"; do echo "$CU/linearity$PIXEL.txt $PIXEL $r $M $rg $C/linearity$PIXEL.txt -"; echo "$CU/linearity$PIXEL.txt $PIXEL $r $M $rg $C/linearity$PIXEL.txt $FR"; done; done
      for r in $(tr , ' ' < $D/receivers_quadrant.txt); do echo "$C/correlation${PIXEL}_all256_events.txt $PIXEL $r $C 0 1e9 - -"; echo "$C/correlation${PIXEL}_all256_events.txt $PIXEL $r $C 0 1e9 - $FR"
        for rg in "0 1e9" "$SPLIT 1e9"; do echo "$CU/correlation${PIXEL}_all256_events.txt $PIXEL $r $M $rg $C/correlation${PIXEL}_all256_events.txt -"; echo "$CU/correlation${PIXEL}_all256_events.txt $PIXEL $r $M $rg $C/correlation${PIXEL}_all256_events.txt $FR"; done; done; } > $D/paircorr_sat_jobs.txt
    apptainer exec --bind $BINDS "$RE" root -l -b -q "paircorrelation_many.C+(\"$D/paircorr_sat_jobs.txt\")" 2>&1 | grep "paircorrelation_many"
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "floorruncorrelation.C+($PIXEL,\"$C/linearity$PIXEL.txt\",\"$FR\",\"$C\",\"$(cat $D/receivers_mates.txt)\",0)" 2>&1 | grep -v "$FILTER" | tail -1
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "floorruncorrelation.C+($PIXEL,\"$C/correlation${PIXEL}_all256_events.txt\",\"$FR\",\"$C\",\"$(cat $D/receivers_quadrant.txt)\",1)" 2>&1 | grep -v "$FILTER" | tail -1
    ls $C/correlation_P*_vs_P$PIXEL.png > /dev/null; }
  s_uover() {   # unsaturated overlays -> /projects (the later overlay pass), one read of the events, + the combined traces
    local idx=$D/index_build_used_unsat.txt O=$OVROOT/$(basename $L)/unsaturated; mkdir -p $O
    ovjobs $idx $O 0 > $D/overlay_unsat_jobs.txt
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "pixeloverlays_many.C+(\"$D/overlay_unsat_jobs.txt\")" 2>&1 | grep "pixeloverlays_many\|not readable" | tail -2
    mv $O/overlays/* $O/ 2>/dev/null; rmdir $O/overlays 2>/dev/null
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "combinedtraces.C+($PIXEL,\"$idx\",\"$O\",$PEDFIRST,$PEDLAST,$(sed -n 1p $D/display_pair.txt),$(sed -n 2p $D/display_pair.txt))" 2>&1 | grep -v "$FILTER" | tail -1
    linkoverlays; ls $O/overlay_P$(printf %03d $PIXEL).png > /dev/null; }
  s_sover() {   # saturated overlays -> /projects, one read
    local idx=$D/index_build_used_sat.txt O=$OVROOT/$(basename $L)/saturated; mkdir -p $O
    ovjobs $idx $O 1 > $D/overlay_sat_jobs.txt
    apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "pixeloverlays_many.C+(\"$D/overlay_sat_jobs.txt\")" 2>&1 | grep "pixeloverlays_many\|not readable" | tail -2
    mv $O/overlays/* $O/ 2>/dev/null; rmdir $O/overlays 2>/dev/null
    linkoverlays; ls $O/overlay_P$(printf %03d $PIXEL).png > /dev/null; }
  s_layout() {  # template pages, held-out diagnostic, camera before/after of 3 held-out events, empty gifs/
    mkdir -p $F/responses/unsaturated $F/responses/saturated $L/gifs
    cp $D/response_unsat/*.png $F/responses/unsaturated/; cp $D/response_sat/*.png $F/responses/saturated/
    apptainer exec --bind $BINDS "$RE" root -l -b -q "heldoutdiag.C+($PIXEL,\"$D\",\"$F/responses\")" 2>&1 | grep heldoutdiag
    # camera before / after: the unsaturated held-out events with the median and the largest mates rms after; the saturated median
    local imgs="$(grep -v '^#' $D/applied_unsat/heldout_summary.txt | sort -k7 -g | awk '{a[NR]=$1} END{print a[int((NR+1)/2)], a[NR]}')"
    for i in $imgs; do for mode in 0 1; do apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "cameraimages.C+(\"$D/applied_unsat/image$i\",$mode)" > /dev/null 2>&1; done
      for f in $D/applied_unsat/image$i/camera_before_after*.png; do [ -f $f ] && cp $f $F/responses/unsaturated/image${i}_$(basename $f); done; done
    local simg="$(grep -v '^#' $D/applied_sat/heldout_summary.txt | sort -k7 -g | awk '{a[NR]=$1} END{print a[int((NR+1)/2)]}')"
    for i in $simg; do for mode in 0 1; do apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "cameraimages.C+(\"$D/applied_sat/image$i\",$mode)" > /dev/null 2>&1; done
      for f in $D/applied_sat/image$i/camera_before_after*.png; do [ -f $f ] && cp $f $F/responses/saturated/image${i}_$(basename $f); done; done
    ls $F/responses/heldout_diagnostic.png > /dev/null; }
  stage umerge s_umerge; stage ubuild s_ubuild; stage uapply s_uapply
  stage smerge s_smerge; stage ssplit s_ssplit; stage sbuild s_sbuild; stage sapply s_sapply
  stage index s_index; stage templates s_templates; stage images s_images; stage ucorr s_ucorr; stage scorr s_scorr; stage layout s_layout
  stage uover s_uover; stage sover s_sover
  echo "$(date '+%F %T') $P done: $(tr '\n' ';' < $D/timing.txt)" >> $LOGS/allpixels/progress.txt
}
export -f one_pixel
echo $PIXELS | tr ' ' '\n' | xargs -P "$W" -I{} bash -c 'one_pixel {}'
