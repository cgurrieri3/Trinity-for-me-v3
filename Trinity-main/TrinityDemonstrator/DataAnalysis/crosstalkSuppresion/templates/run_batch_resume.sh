#!/bin/bash
# Phase 4, Step 5, resumed 2026-11-04 with the 1000-event cap (your choice: "only applying the 1000 to new starts").
# run_batch_all.sh was stopped after step 2 while step 3 ran; only its driver processes were stopped, the pixels it had started
# (listed in pixels_started_before_cap.txt) keep running with every candidate. This script:
#   3b  runs the pixels NOT started yet through the chain with UCAP=1000 (run_allpixels.sh; the slot guard keeps at most 10
#       pixels at once, the earlier ones included), then waits until the earlier pixels have finished too
#   4   packs and checks the library        5  the overlay pass (starts by itself)
# Same low priority as run_batch_all.sh (nice 10, ionice best-effort 7, memory guard 5 GB). Usage: ./run_batch_resume.sh [workers=10]
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
W=${1:-10}
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/templates; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
renice -n 10 -p $$ > /dev/null; ionice -c2 -n7 -p $$ 2>/dev/null
export MEMFREE_GB=${MEMFREE_GB:-5} UCAP=1000 MAXPIX=$W
LOG=$LOGS/allpixels/batch.log
RE=$XT_SIF
B=$XT_BINDS
note(){ echo "$(date '+%F %T') $*" | tee -a $LOG; }
active(){ ps -eo pid,ppid,args | awk '$3=="bash" && $4=="-c" && $5=="one_pixel"{p[$1]=$2} END{n=0; for(k in p) if(!(p[k] in p)) n++; print n}'; }
klist -s || { note "STOP: no valid Kerberos ticket"; exit 1; }
NEW=$(for p in $(seq 0 255); do grep -qx $p pixels_started_before_cap.txt || echo $p; done | tr '\n' ' ')
note "STEP 3b resumed with the 1000-event cap for the $(echo $NEW | wc -w) pixels not started yet; $(wc -l < pixels_started_before_cap.txt) pixels started before keep every candidate"
./run_allpixels.sh prod library "$NEW" umerge,ubuild,uapply,smerge,ssplit,sbuild,sapply,index,templates,images,ucorr,scorr,layout $W > $LOGS/allpixels/batch_step3b.out 2>&1
while [ $(active) -gt 0 ]; do sleep 60; done                       # the pixels started before the cap
NDONE=$(ls library/PrimaryPixel*/data/done_layout 2>/dev/null | wc -l); NFAIL=$(cat $LOGS/allpixels/batch_step3.out $LOGS/allpixels/batch_step3b.out | grep -c FAILED)
note "STEP 3 done: $NDONE of 256 pixels complete, $NFAIL failed stages ($LOGS/allpixels/batch_step3.out, batch_step3b.out)"
note "STEP 4 library"
apptainer exec --bind $B "$RE" root -l -b -q "packtemplates.C+(\"library\",\"library/CrosstalkTemplates_v1.root\",\"all\")" > $LOGS/allpixels/batch_step4_pack.out 2>&1
apptainer exec --bind $B "$RE" root -l -b -q "checklibrary.C+(\"library/CrosstalkTemplates_v1.root\",\"library\",\"all\")" > $LOGS/allpixels/batch_step4_check.out 2>&1
note "STEP 4 done: $(grep 'packtemplates:' $LOGS/allpixels/batch_step4_pack.out); $(grep 'checklibrary:' $LOGS/allpixels/batch_step4_check.out)"
note "STEP 5 overlay pass"
./run_allpixels.sh prod library all uover,sover $W > $LOGS/allpixels/batch_step5.out 2>&1
note "STEP 5 done: $(ls library/PrimaryPixel*/data/done_sover 2>/dev/null | wc -l) of 256 pixels, $(grep -c FAILED $LOGS/allpixels/batch_step5.out) failed stages"
note "BATCH END; home free $(df -h ~ | tail -1 | awk '{print $4}'), /projects free $(df -h /projects/cos-lab-aotte6 | tail -1 | awk '{print $4}')"
