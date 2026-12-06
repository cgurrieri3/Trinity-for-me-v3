#!/bin/bash
# Phase 4, Step 1 inputs for the decision plots (plan ~/.claude/plans/i-want-to-create-melodic-twilight.md): P157 rebuilt with
# the PRODUCTION settings you chose on 2026-11-04 (pedestal samples 0-99, no hand vetoes, 10% held-out = every 10th night),
# plus the variants the decision pages compare. Nothing outside decisionplots/ is written; response157*/ etc. untouched.
#   prod/PrimaryPixel157/data/   the P157 samples with the production settings (run_allpixels.sh prod, merges + 10% split)
#   response157_ped0/            buildtemplates.C, pedestal 0-99, HELDOUTEVERY 10, step 7 at 6 sigma / 10 PE (as P157)
#   response157_ped0_norej/      the same with step 7 off (REJMINPE 1e9), for "templates with vs without the rejected events"
#   response157sat_ped0/         buildtemplates_sat.C, pedestal 0-99, index_build90 / index_heldout10 of the prod samples (every 10th night), noise cut 1.5x,
#                                MAXRUN 4, LOWSTAT 10
#   response157sat_ped0_noise3/  noise cut 3x;   response157sat_ped0_noisenone/  noise cut off (NOISEMAX 1e9)
#   response157sat_ped0_norej/   noise cut 1.5x, step 7 off
#   applied157_ped0_heldout/     applytemplates_camera.C on every unsaturated held-out event (pedestal 0-99)
#   applied157sat_ped0/          applytemplates_sat.C "all" on every saturated held-out event (pedestal 0-99)
# FLATSKIP 1 in every build (your decision 2026-11-04: flat-state events flagged and left out).
# Usage: decisionplots/run_decision_builds.sh    (from anywhere; it works in templates/). Needs a Kerberos ticket.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")/.."
D=decisionplots
RE=$XT_SIF
BINDS=$XT_BINDS,/tmp:/tmp
INC='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include");'
ARCHIVE=/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output
FILTER='does not exist\|Info in <TCanvas::Print>\|png file .* has been created\|Info in <TUnixSystem::ACLiC>'
PEDFIRST=0; PEDLAST=99
mkdir -p $D/logs
T0=$(date +%s)
# ---- 1. the samples: run_allpixels.sh prod decisionplots/prod 157 umerge,smerge,ssplit (2026-11-04 17:2x: nights 20241001-20251231,
#      no hand vetoes, glitch-night veto, 20251224 readable again, search night 20250125 added) ----
P=decisionplots/prod/PrimaryPixel157/data
for f in $P/images_unsat/index.txt $P/images_sat/index_build90.txt $P/images_sat/index_heldout10.txt; do [ -f $f ] || { echo "missing $f"; exit 1; }; done
# ---- 2. compile once, then the builds in parallel ----
for m in buildtemplates.C buildtemplates_sat.C applytemplates_camera.C applytemplates_sat.C; do
  apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" -e "gSystem->CompileMacro(\"$m\", \"k\")" > $D/logs/compile_${m%.C}.log 2>&1
done
U="$P/images_unsat/index.txt"
B="$P/images_sat/index_build90.txt"; H="$P/images_sat/index_heldout10.txt"
run_u(){ apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "buildtemplates.C+(157,\"$U\",\"$D/$1\",$PEDFIRST,$PEDLAST,1500,6,$2,3,1.5,230,250,rawpath::kArchive,10,1)" 2>&1 | grep -v "$FILTER" > $D/logs/$1.log; }
run_s(){ apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "buildtemplates_sat.C+(157,\"$B\",\"$H\",\"$D/$1\",$PEDFIRST,$PEDLAST,6,$2,3,$3,rawpath::kArchive,4,10,1)" 2>&1 | grep -v "$FILTER" > $D/logs/$1.log; }
run_u response157_ped0 10 &
run_u response157_ped0_norej 1e9 &
run_s response157sat_ped0 10 1.5 &
run_s response157sat_ped0_noise3 10 3 &
run_s response157sat_ped0_noisenone 10 1e9 &
run_s response157sat_ped0_norej 1e9 1.5 &
wait
echo "builds done ($(( $(date +%s) - T0 )) s)"
# ---- 3. apply on the held-out events ----
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "applytemplates_camera.C+(157,\"$D/response157_ped0\",\"$D/applied157_ped0_heldout\",$PEDFIRST,$PEDLAST,1500)" 2>&1 | grep -v "$FILTER" > $D/logs/applied157_ped0_heldout.log &
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$INC" "applytemplates_sat.C+(157,-1,\"$D/response157sat_ped0\",\"$B\",\"$D/applied157sat_ped0\",\"156,201\",$PEDFIRST,$PEDLAST,2,0)" 2>&1 | grep -v "$FILTER" > $D/logs/applied157sat_ped0.log &
wait
echo "apply done ($(( $(date +%s) - T0 )) s)"
for f in $D/logs/*.log; do echo "== $f"; tail -4 $f | cut -c1-220; done
