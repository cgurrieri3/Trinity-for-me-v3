#!/bin/bash
# Phase 4, Step 5 (plan ~/.claude/plans/i-want-to-create-melodic-twilight.md): the whole all-pixel batch in one command, in order
#   1  saturated candidates of every pixel, scanned per pixel as P157 was (run_scan_sat_allpixels.sh, MODE=session,
#      `workers` pixels at once; P157 and P181 are done already and skipped)
#   2  glitch burst-night veto rebuilt with every pixel's scans (make_veto_glitchnights.sh)
#   3  every pixel through the chain, production settings (run_allpixels.sh prod library all, default stages, 8 workers;
#      finished stages are skipped, so P181 is not redone)
#   4  the library: packtemplates.C -> library/CrosstalkTemplates_v1.root, checked value by value (checklibrary.C)
#   5  the overlay pass (your choice: starts by itself after 4): run_allpixels.sh ... uover,sover -> /projects/.../crosstalk/overlays/
# Every step writes a timestamped line to $LOGS/allpixels/batch.log; per pixel run_allpixels.sh writes $LOGS/allpixels/progress.txt.
# A rerun resumes: every finished pixel / stage is skipped. Usage: ./run_batch_all.sh [workers=8]   Needs a Kerberos ticket.
# Children inherit the low priority (nice 10, ionice best-effort 7) set below.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
W=${1:-8}
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/templates; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
# observations run on this machine (2026-11-04): the whole batch at low CPU priority (nice 10) and the lowest best-effort
# disk priority; run_allpixels.sh also waits before a new pixel while less than MEMFREE_GB (5) GB of memory are available
renice -n 10 -p $$ > /dev/null; ionice -c2 -n7 -p $$ 2>/dev/null; export MEMFREE_GB=${MEMFREE_GB:-5}
LOG=$LOGS/allpixels/batch.log; mkdir -p $LOGS/allpixels
RE=$XT_SIF
B=$XT_BINDS
note(){ echo "$(date '+%F %T') $*" | tee -a $LOG; }
note "BATCH START (workers $W); home free $(df -h ~ | tail -1 | awk '{print $4}'), /projects free $(df -h /projects/cos-lab-aotte6 | tail -1 | awk '{print $4}')"
klist -s || { note "STOP: no valid Kerberos ticket"; exit 1; }
note "STEP 1 saturated scans start"
MODE=session ./run_scan_sat_allpixels.sh "$(seq -s ' ' 0 255)" $W > $LOGS/allpixels/batch_step1_satscan.out 2>&1
note "STEP 1 saturated scans done: $(ls pools_sat_list/*/done 2>/dev/null | wc -l) of 256 pixels"
note "STEP 2 glitch veto"
./make_veto_glitchnights.sh >> $LOG 2>&1
note "STEP 2 done: $(grep -vc '^#' burst_nights.txt) burst nights, pixels $(awk '!/^#/{print $1}' burst_nights.txt | sort -un | tr '\n' ' ')"
note "STEP 3 all pixels, production settings, $W workers"
./run_allpixels.sh prod library all umerge,ubuild,uapply,smerge,ssplit,sbuild,sapply,index,templates,images,ucorr,scorr,layout $W > $LOGS/allpixels/batch_step3.out 2>&1
NDONE=$(ls library/PrimaryPixel*/data/done_layout 2>/dev/null | wc -l); NFAIL=$(grep -c FAILED $LOGS/allpixels/batch_step3.out)
note "STEP 3 done: $NDONE of 256 pixels complete, $NFAIL failed stages ($LOGS/allpixels/batch_step3.out)"
note "STEP 4 library"
apptainer exec --bind $B "$RE" root -l -b -q "packtemplates.C+(\"library\",\"library/CrosstalkTemplates_v1.root\",\"all\")" > $LOGS/allpixels/batch_step4_pack.out 2>&1
apptainer exec --bind $B "$RE" root -l -b -q "checklibrary.C+(\"library/CrosstalkTemplates_v1.root\",\"library\",\"all\")" > $LOGS/allpixels/batch_step4_check.out 2>&1
note "STEP 4 done: $(grep 'packtemplates:' $LOGS/allpixels/batch_step4_pack.out); $(grep 'checklibrary:' $LOGS/allpixels/batch_step4_check.out)"
note "STEP 5 overlay pass"
./run_allpixels.sh prod library all uover,sover $W > $LOGS/allpixels/batch_step5.out 2>&1
note "STEP 5 done: $(ls library/PrimaryPixel*/data/done_sover 2>/dev/null | wc -l) of 256 pixels, $(grep -c FAILED $LOGS/allpixels/batch_step5.out) failed stages"
note "BATCH END; home free $(df -h ~ | tail -1 | awk '{print $4}'), /projects free $(df -h /projects/cos-lab-aotte6 | tail -1 | awk '{print $4}')"
