#!/bin/bash
# make_numbers.sh (allsignal/Writeup, 2026-11-16) - writes figures/fc_numbers.tex: every setting, constant and code line number that
# the flowchart (Flowchart_tikz.tex) and the note (CrosstalkRemoval.tex) print. Nothing in those files is typed by hand.
#   settings  = the "model settings" line of the CorrectedData test run (what the model really ran with), default logs/R9b.out
#   constants = grep of the code (CrosstalkRemoval.h, fit2primary.h, CorrectedUnits.h)
#   lines     = grep of the code for the function / statement each box describes (\Ln... macros)
# Every grep must find exactly what it looks for; anything missing stops the script (exit 1) instead of writing a wrong number.
# cout: FC_VERBOSE=1 prints every macro as it is written.
set -u
WD="$(dirname "$(readlink -f "$0")")"; AS="$WD/.."; XT="$AS/.."
CD=${CD_DIR:-/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/CorrectedData}
RUNLOG=${RUNLOG:-$AS/logs/R9b.out}
H="$AS/CrosstalkRemoval.h"; F2="$XT/twoprimary/fit2primary.h"
# CorrectedData code AS IT RAN for the two test files R9a/R9b (calibrated 0.001 PE format of 2026-11-15, md5 1365901a / dae324d5); the format
# changed on 2026-11-16 (raw ADC, Merged_cr_) and the 15-Nov code was kept in scripts/backup_20261116_PEformat/ - the note describes the
# test files, so it reads that copy. CUNEW = the current header (only its format line is cited).
CDOLD=${CD_OLD:-$CD/scripts/backup_20261116_PEformat}; CU="$CDOLD/CorrectedUnits.h"; AC="$CDOLD/ApplyCorrections.cpp"; CUNEW="$CD/scripts/CorrectedUnits.h"
OUT="$WD/figures/fc_numbers.tex"; mkdir -p "$WD/figures"
for f in "$H" "$F2" "$CU" "$AC" "$RUNLOG"; do [ -r "$f" ] || { echo "make_numbers: cannot read $f"; exit 1; }; done
TMP="$OUT.part"; : > "$TMP"; NBAD=0
def(){ # def <macro name> <value> <where it came from>
  if [ -z "$2" ]; then echo "make_numbers: MISSING \\$1 ($3)"; NBAD=$((NBAD+1)); return; fi
  printf '\\def\\%s{%s}%% %s\n' "$1" "$2" "$3" >> "$TMP"; [ "${FC_VERBOSE:-0}" = 1 ] && echo "  \\$1 = $2   ($3)"; }
# the first line of file $1 matching the fixed string $2
line(){ grep -n -F -m1 -- "$2" "$1" | cut -d: -f1; }
# the value of setting $1 on the run's "model settings" line
SET=$(grep -m1 '^model settings' "$RUNLOG")
[ -n "$SET" ] || { echo "make_numbers: no 'model settings' line in $RUNLOG"; exit 1; }
set_(){ echo "$SET" | tr ' ' '\n' | grep -A1 -x "$1" | sed -n 2p; }
num(){ grep -m1 -o -E -- "$2" "$1" | grep -o -E -- '-?[0-9]+(\.[0-9]+)?$'; }   # the number at the end of the first match of regex $2

# ---- settings of the run (AS_*) ----
for k in PRIMADC PRIMFRAC DSMIN DSMAX DQMIN DQMAX DSTEP MAXROUNDS MAXQROUNDS TOLK TOLA TOLT LONEK1 SEQCLEAN TRIGRULE STAGES; do
  m=$(echo "Set$k" | sed 's/PRIMADC/PrimADC/;s/PRIMFRAC/PrimFrac/;s/DSMIN/DSmin/;s/DSMAX/DSmax/;s/DQMIN/DQmin/;s/DQMAX/DQmax/;s/DSTEP/DStep/;s/MAXROUNDS/MaxRounds/;s/MAXQRounds/MaxQRounds/;s/MAXQROUNDS/MaxQRounds/;s/TOLK/TolK/;s/TOLA/TolA/;s/TOLT/TolT/;s/LONEK1/LoneKone/;s/SEQCLEAN/SeqClean/;s/TRIGRULE/TrigRule/;s/STAGES/Stages/')
  def "$m" "$(set_ AS_$k)" "AS_$k, $(basename "$RUNLOG") model settings"
done
P=$(set_ AS_PRIMFRAC); def SetPrimPct "$(awk -v p="$P" 'BEGIN{printf "%g", 100*p}')" "100 x AS_PRIMFRAC"
# delay windows in ns (settings are in samples of 10 ns)
for k in DSMIN DSMAX DQMIN DQMAX; do v=$(set_ AS_$k); n=$(awk -v v="$v" 'BEGIN{x=10*v; printf (x>0?"+%g":"%g"), x}');
  def "$(echo NS$k | sed 's/NSDSMIN/SetDSminNs/;s/NSDSMAX/SetDSmaxNs/;s/NSDQMIN/SetDQminNs/;s/NSDQMAX/SetDQmaxNs/;s/NSDSTEP/SetDStepNs/')" "$n" "10 x AS_$k"; done
def SetDStepNs "$(awk -v v="$(set_ AS_DSTEP)" 'BEGIN{printf "%g", 10*v}')" "10 x AS_DSTEP (unsigned)"
def SetDQpoints "$(awk -v a="$(set_ AS_DQMIN)" -v b="$(set_ AS_DQMAX)" -v s="$(set_ AS_DSTEP)" 'BEGIN{printf "%d", (b-a)/s+1.5}')" "delta_Q grid points"
def SetDSpoints "$(awk -v a="$(set_ AS_DSMIN)" -v b="$(set_ AS_DSMAX)" -v s="$(set_ AS_DSTEP)" 'BEGIN{printf "%d", (b-a)/s+1.5}')" "delta_S grid points"

# ---- constants of the code ----
def CPedLo   "$(num "$H" 'kPedLo = [0-9]+')"            "CrosstalkRemoval.h:$(line "$H" 'kPedLo = ')"
def CPedHi   "$(num "$H" 'kPedHi = [0-9]+')"            "CrosstalkRemoval.h:$(line "$H" 'kPedHi = ')"
def CFlat    "$(num "$H" 'kFlatADC = [0-9]+')"          "CrosstalkRemoval.h:$(line "$H" 'kFlatADC = ')"
def CMinRecv "$(num "$H" 'kMinRecv = [0-9]+')"          "CrosstalkRemoval.h:$(line "$H" 'kMinRecv = ')"
def CWinLo   "$(num "$H" 'kResFirst = -?[0-9]+')"       "CrosstalkRemoval.h:$(line "$H" 'kResFirst = ')"
def CWinHi   "$(num "$H" 'kResLast = [0-9]+')"          "CrosstalkRemoval.h:$(line "$H" 'kResLast = ')"
def CPedLast "$(grep -m1 -o -E 'n <= [0-9]+; n\+\+\) s \+= r\[n\]' "$H" | grep -o -E '[0-9]+' | head -1)" "CrosstalkRemoval.h:$(line "$H" 'for(int n = 0; n <= 99; n++) s += r[n]')"
def CWzero   "$(num "$F2" 'kW0 = [0-9]+')"              "fit2primary.h:$(line "$F2" 'kW0 = ')"
def CWone    "$(num "$F2" 'kW1 = [0-9]+')"              "fit2primary.h:$(line "$F2" 'kW0 = ')"
def CFloor   "$(num "$F2" 'kFloorADC = [0-9]+')"        "fit2primary.h:$(line "$F2" 'kFloorADC = ')"
KS=$(num "$F2" 'kScan = [0-9]+'); KT=$(num "$F2" 'kStep = [0-9.]+')
def CTstep   "$KT"                                       "fit2primary.h:$(line "$F2" 'kScan = ')"
def CTrange  "$(awk -v a="$KS" -v b="$KT" 'BEGIN{printf "%g", a*b}')" "kScan x kStep, fit2primary.h:$(line "$F2" 'kScan = ')"
def CStoredPerPE "$(num "$CU" 'kStoredPerPE = [0-9]+')" "CorrectedUnits.h:$(line "$CU" 'kStoredPerPE = ')"
def CStoredUnit  "$(awk -v k="$(num "$CU" 'kStoredPerPE = [0-9]+')" 'BEGIN{printf "%g", 1/k}')" "1/kStoredPerPE"
def CPedSamples  "$(num "$CU" 'kPedSamples  = [0-9]+')" "CorrectedUnits.h:$(line "$CU" 'kPedSamples  = ')"

# ---- code lines (\Ln...) ----
L(){ v=$(line "$2" "$3"); def "$1" "$v" "$(basename "$2"): $3"; }
L LnPrep      "$H" 'void Prep(){'
L LnTrigger   "$H" 'void Trigger(const std::vector<Int_t>& roi){'
L LnPrimPI    "$H" 'void PrimariesPI(){'
L LnRun       "$H" 'void Run(const std::vector<Int_t>& roi){'
L LnQuadLoop  "$H" 'for(QuadFit& Q : R.quads){'
L LnFitSIAB   "$H" 'void FitSIABNew(SIABFit& Sf, const std::vector<double>& tr){'
L LnStage     "$H" 'for(int m = S.stages ? 1 : M; m <= M; m++){'
L LnFitSources "$H" 'F = fitN::FitSources(lib, tr.data(), init, true, K, 0, fit2p::kMaxSatIter, 6, d);'
L LnSIABJoint "$H" 'Kf = SIABJoint(Sf, F, leftOut, tr, K, d, fixK, true, rv);'
L LnStopS     "$H" 'const bool same = !movedSet && fabs(Kf.K - K) < S.tolK'
L LnJointK    "$H" 'KFit JointK(std::vector<Recv>& rv'
L LnClean     "$H" 'void CleanTrace(SIABFit& Sf, bool multi, double KQ, double dQ, std::vector<double>& tr){'
L LnCleanCall "$H" 'CleanTrace(Sf, true, Sf.cleanK, Sf.cleanD, tr);'
L LnQuadProv  "$H" 'void QuadProvisional(QuadFit& Q, int nIn){'
L LnQuadJoint "$H" 'KFit QuadJoint(QuadFit& Q, double K0, double d0, bool fixK, std::vector<Recv>& rv){'
L LnQuadStep  "$H" 'void QuadStepNew(QuadFit& Q){'
L LnQuadRefit "$H" 'Sf.F = fitN::FitSources(lib, tr.data(), Init(Sf.prim), true, Sf.K.K, 0, fit2p::kMaxSatIter, 6, Sf.K.d); }'
L LnKafterQ   "$H" 'after the quadrant step (logged only)'
L LnApply     "$H" 'void Apply(){'
L LnApplyAdd  "$H" 'R.corrected[c*NS + n] = raw[c*NS + n] + P.xOwn[n] + P.xQ[n];'
L LnNoPrim    "$H" 'if(R.siabs.empty()){ R.ok = true; R.corrected = raw; return; }'
L LnApplyQuad "$H" 'P.role = fi >= 0 ? kMate : kQuad; P.scaleQ = Q.scQ; P.delayQ = Q.dQ;'
L LnSettings  "$H" 'double primADC = 240, primFrac = 0.20;'
L LnModelCorrect "$H" 'Result Correct(const std::vector<std::vector<Int_t>>& tr, const std::vector<Int_t>& roi, const Settings& s){'
L LnCuNewStored "$CUNEW" 'stored(n) = lround( x(n) )'
L LnProcess   "$AC" 'void Process(xtr::Model& M, const xtr::Settings& set'
L LnCorrect   "$AC" 'const xtr::Result r = M.Correct(in.tr, in.roi, set);'
L LnStoredUse "$AC" 'o.tr[c][n] = cdu::Stored(pedA, x[n], f, g);'
L LnStored    "$CU" 'inline Int_t  Stored(double ped, double x, double f, double g)'
L LnCuPE      "$CU" 'inline double PE(double ped, double x, double f, double g)'
L LnKerr      "$H" 'K.Kerr = fixK ? 0 : (Abest > 0 ? scale/sqrt(Abest) : NAN);'
L LnNdf       "$H" 'const int ndf = nr*nw - 2*K.nFree - (fixK ? 0 : 2);'
L LnWeight    "$H" 'r.w = 1.0/pow(std::max(1.0, rms[c]), 2);'
L LnKx        "$H" 'Kx = fixK ? 1.0 : (As > 0 ? Bs/As : NAN);'
L LnDEdge     "$H" 'K.dEdge = !fixK && (gBest == g0 || gBest == g1) && g0 != g1;'
L LnFewRecv   "$H" 'const bool few = (int)rv.size() < kMinRecv;'
L LnPrimTrig  "$H" 'if(t >= 0 && yv[t] >= S.PrimThr()) for(int c = PPS*s;'   # y -> yv since 58d940ac (CLEANPRIM, 2026-11-18); primADC -> PrimThr() since fdbe178b (AS_WEAKADC, 2026-11-27; = AS_PRIMADC when the switch is off)
L LnPrimOther "$H" 'else for(int c = PPS*s; c < PPS*(s + 1); c++) if(use[c] && (sat[c] || yv[c] > S.PrimThr())) P.push_back(c);'
L LnFbOne     "$H" 'if(!valid){ R.trigFallback = 1;'
L LnFbTwo     "$H" 'R.trigFallback = 2; R.trigSIAB = top >= 0 ? top/PPS : -1; }'
L LnSatFloor  "$H" 'if(satSrc && raw[c*NS + n] <= fit2p::kFloorADC){ P.floorKept++; continue; }'
L LnProvFix   "$H" 'const bool fixK = Q.nSrc == 1 && S.loneK1;'
L LnHeaderK   "$H" '//        K = sum_i w_i (<y_i,Z_i>'
L LnCuStored  "$CU" 'stored(n) = lround( 1000 * (ped - x(n)) * (1/f) * (1/g) )'
SA="$AS/scanAllSignal.C"
L LnScanCap   "$SA" 'Stored: up to AS_CAP (5) per night'
L LnScanForced "$SA" '3  forced events MS_FORCELIST'
L LnScanClass "$SA" 'if(C.nSIAB == 0) C.set = -1;'
def ScanCap "$(grep -m1 -o -E 'up to AS_CAP \([0-9]+\)' "$SA" | grep -o -E '[0-9]+')" "scanAllSignal.C header: AS_CAP"
L LnHdrRecv   "$H" '3  SIAB fit (AS_SIGNALS 1). For every receiver i'
L LnHdrModel  "$H" 'y_i(n) = A_i P_i(10 n - t_i) + K Z_i(n; delta),'
L LnHdrTimes  "$H" "Times t_i: xtalk::FitPrimary's grid"
L LnConstPed  "$H" 'const double kPedLo = 3000'
L LnConstWin  "$H" 'const double kResFirst = -50'
L LnFtW       "$F2" 'const int    kW0 = 230'
L LnFtFloor   "$F2" 'const double kFloorADC = 1;'
L LnFtScan    "$F2" 'const int    kScan = 40'
ACC="$XT/library/ACCESS.md"
# ---- 2026-11-20 (DECISIONS 100, 105, 107): pedestal range switch, cleaned-trace primary search, saturated-template fallback ----
FN="$XT/multiprimary/fitNsource.h"; BS="$XT/templates/buildtemplates_sat.C"; SFN="$AS/satfallback/satfallback_numbers.txt"
CPC="$AS/devset_v4clean/compare_vs_devset_v4base.txt"
for f in "$FN" "$BS" "$SFN" "$CPC"; do [ -r "$f" ] || { echo "make_numbers: cannot read $f"; exit 1; }; done
L LnPedRange   "$H"  'if(S.pedRange && (p < kPedLo || p > kPedHi)) continue;'
L LnCleanPrim  "$H"  'primary search on traces cleaned of'
L LnSatSetting "$H"  'int    satFallback = '
L LnSatFlag    "$H"  '_satrun" + std::to_string(q.nFloor)'
L LnSatCaseFor "$FN" 'inline int SatCaseFor('
L LnSatCall    "$FN" 'q.caseM = q.caseQ = SatCaseFor(lib, q.pix, q.nFloor);'
L LnLowStat    "$BS" 'if(LOWSTAT > 0 && nRunUsed[r] < LOWSTAT)'
L LnMaxRun     "$BS" '// MAXRUN (Phase 4'
L LnSatEdge    "$FN" 'for(int n = fit2p::kFloorFirst; n <= fit2p::kFloorLast; n++) if(raw[n] <= fit2p::kFloorADC){ nFloor++;'
def CFloorFirst "$(num "$F2" 'kFloorFirst = [0-9]+')" "fit2primary.h:$(line "$F2" 'kFloorFirst = ')"
def CFloorLast  "$(num "$F2" 'kFloorLast = [0-9]+')"  "fit2primary.h:$(line "$F2" 'kFloorLast = ')"
kv(){ grep -m1 -E "^$1" "$SFN" | awk -v k="$2" '{for(i=1;i<NF;i++) if($i==k){ v=$(i+1); sub(/,$/, "", v); print v; exit }}'; }
def SfRunFourHave       "$(kv 'census sat_run4 ' objects)"   "satfallback_numbers.txt census sat_run4 objects"
def SfRunFourOne        "$(kv 'census sat_run4 ' one_event)" "satfallback_numbers.txt census sat_run4 one_event"
def SfRunFourBelowTen   "$(kv 'census sat_run4 ' below10)"   "satfallback_numbers.txt census sat_run4 below10"
def SfRunThreeHave      "$(kv 'census sat_run3 ' objects)"   "satfallback_numbers.txt census sat_run3 objects"
def SfRunThreeBelowTen  "$(kv 'census sat_run3 ' below10)"   "satfallback_numbers.txt census sat_run3 below10"
def SfRunFourMissing    "$(kv 'census run4_missing' run4_missing)" "satfallback_numbers.txt census run4_missing"
def SfRunFourMissHasThree "$(kv 'census run4_missing' with_run3)"  "satfallback_numbers.txt census with_run3"
def SfNoThreeFour       "$(grep -m1 '^census run4_missing' "$SFN" | sed -E 's/.*without_run3: *//; s/ +$//; s/ ([^ ]+)$/ and \1/; s/ /~/g; s/~and~/ and /')" "satfallback_numbers.txt census without_run3"
def SfMaxRun            "$(kv 'builder ' MAXRUN)"  "satfallback_numbers.txt builder (run_allpixels.sh)"
def SfLowStat           "$(kv 'builder ' LOWSTAT)" "satfallback_numbers.txt builder (run_allpixels.sh)"
# 2026-12-04: the line is read from templates/run_allpixels.sh itself (the branch copy has 2 more lines above it than the home copy that
# satfallback_numbers.txt counted); MAXRUN / LOWSTAT values above are the same in both.
def SfBuilderLine       "$(grep -n -m1 -E '^ *REJSIGMA=6; REJMINPE=10; MAXRUN=[0-9]+' "$XT/templates/run_allpixels.sh" | cut -d: -f1)"    "templates/run_allpixels.sh: REJSIGMA=6; REJMINPE=10; MAXRUN= line"
def SfBatchEv           "$(kv 'batch ' events)"         "satfallback_numbers.txt batch"
def SfBatchMiss         "$(kv 'batch ' missing_run)"    "satfallback_numbers.txt batch"
def SfBatchMissEv       "$(kv 'batch ' missing_events)" "satfallback_numbers.txt batch"
def SfBatchFive         "$(kv 'batch ' floor5plus)"     "satfallback_numbers.txt batch"
def SfBatchSeven        "$(kv 'batch ' floor7plus)"     "satfallback_numbers.txt batch"
def SfRegZeroDiff       "$(kv 'regress sf0_vs_v4clean' differ)"  "satfallback_numbers.txt regress sf0"
def SfRegZeroTot        "$(kv 'regress sf0_vs_v4clean' of)"      "satfallback_numbers.txt regress sf0 (files)"
def SfDevN              "$(grep -m1 '^regress sf0_vs_v4clean' "$SFN" | awk '{print $NF}')" "satfallback_numbers.txt regress sf0 (events)"
def SfRegOneEv          "$(kv 'regress sf1_vs_sf0' events_changed)"  "satfallback_numbers.txt regress sf1"
def SfRegTwoEv          "$(kv 'regress sf2_vs_sf1' events_changed)"  "satfallback_numbers.txt regress sf2"
CPL=$(grep -m1 -E '^P->- +[0-9]+ SIABs' "$CPC"); CPQ=$(grep -m1 '^# quadrants not converged' "$CPC")
def CpLostN    "$(echo "$CPL" | awk '{print $2}')" "compare_vs_devset_v4base.txt P->- line"
def CpLostBase "$(echo "$CPL" | awk '{printf "%.2f", $5}')" "compare_vs_devset_v4base.txt P->- mean base"
def CpLostNew  "$(echo "$CPL" | awk '{v=$7; sub(/,$/, "", v); printf "%.2f", v}')" "compare_vs_devset_v4base.txt P->- mean new"
def CpQncBase  "$(echo "$CPQ" | awk '{print $6}')" "compare_vs_devset_v4base.txt quadrants not converged base"
def CpQAll     "$(echo "$CPQ" | awk '{v=$8; sub(/,$/, "", v); print v}')" "compare_vs_devset_v4base.txt quadrants"
def CpQncNew   "$(echo "$CPQ" | awk '{print $10}')" "compare_vs_devset_v4base.txt quadrants not converged new"
L LnAccLow    "$ACC" '| 0 `mates_low` |'
L LnAccQuad   "$ACC" '| 2 `quadrant` |'
# ---- the quadrant equation written out (Sec. quad, eqs. quad / ZQ / yQ; 2026-11-18, user: "add the equation for the quadrant y=") ----
L LnAccSat    "$ACC" '| 3–6 `sat_run1..4` |'
L LnAccNoTpl  "$ACC" '- **Floor runs of 5 or more samples.**'
L LnAccFloor  "$ACC" '- **Floor run and t_half (saturated source).**'
L LnQuadRecv  "$H" 'for(int c : quadPix[Q.q]){ if(!ok[c] || !use[c] || sat[c] || !nQt[c]) continue;'
L LnQuadData  "$H" 'dfull[n] -= sc*ZDel(zOwn[c], tOwn[c], n, dd);'
L LnRebuildQ  "$H" 'void RebuildQ(QuadFit& Q, int nIn = -1){'
L LnTermAt    "$H" 'inline double TermAt(const Term& x, double tns)'
L LnPrimOut   "$H" 'P.fitStep = 1; P.t = q.Origin();'
FN="$XT/multiprimary/fitNsource.h"; LIBH="$XT/library/CrosstalkTemplates.h"; ACNEW="$CD/scripts/ApplyCorrections.cpp"
L LnCaseQ     "$FN" 'q.caseQ = q.weak ? (int)xtalk::kQuadWeak : (int)xtalk::kQuadrant;'   # q.weak only with AS_WEAKADC on (2026-11-27)
L LnCaseQsat  "$FN" 'q.caseM = q.caseQ = SatCaseFor(lib, q.pix, q.nFloor);'   # was SatCase(q.nFloor) until 2026-11-20 (AS_SATFALLBACK)
L LnLibPredict "$LIBH" 'double Predict(int source, int cs, int receiver, double t_ns, double origin_ns, double A_ADC){'
L LnColsQuad  "$ACNEW" 'const char* kColsQuad  = "QUAD tree entry quadrant'
L LnColsPixel "$ACNEW" 'const char* kColsPixel = "PIXEL tree entry pixel role'
def LibSplit "$(grep -m1 -F '| 0 `mates_low` |' "$ACC" | grep -o -E 'A < [0-9]+' | grep -o -E '[0-9]+')" "ACCESS.md mates_low split"
L LnAccPixels "$ACC" '- **Pixels.** Source = the pixel with the big pulse'
# ---- the camera map (Sec. 1.1, Fig. camera; 2026-11-17): pixel position + quadrant code lines, CameraLayout.C checks ----
L LnCamBin    "$H" 'inline void CamBin(int p, int& x, int& y){'
L LnQuadOf    "$H" 'inline int  QuadOf(int p){'
CL="$WD/build/camera_layout.txt"; [ -r "$CL" ] || { echo "make_numbers: no $CL - run CameraLayout.C (make_writeup.sh step 1b)"; exit 1; }
[ "$(grep -m1 -E '^checks failed' "$CL" | awk '{print $3}')" = 0 ] || { echo "make_numbers: CameraLayout.C checks failed ($CL)"; exit 1; }
def LaySiabsOk "$(grep -m1 -F 'SIABs that are a 4x4 square inside one quadrant' "$CL" | awk '{print $(NF-2)}')" "camera_layout.txt"
LS=$(grep -m1 -E '^source P[0-9]+ SIAB' "$CL")
def LaySrc     "$(echo "$LS" | grep -o -E '^source P[0-9]+' | grep -o -E '[0-9]+')" "camera_layout.txt source line"
def LaySrcSiab "$(echo "$LS" | awk '{print $4}')" "camera_layout.txt source line"
def LaySrcQuad "$(echo "$LS" | awk '{print $6}' | tr -d ':')" "camera_layout.txt source line"
def LayMates   "$(echo "$LS" | grep -o -E 'mates [0-9]+' | awk '{print $2}')" "camera_layout.txt source line"
def LayQuadRest "$(echo "$LS" | grep -o -E 'rest of quadrant [0-9]+' | awk '{print $4}')" "camera_layout.txt source line"
def LayOther   "$(echo "$LS" | grep -o -E 'other quadrants [0-9]+' | awk '{print $3}')" "camera_layout.txt source line"
def LaySrcQuadSiabs "$(grep -m1 -E "^quadrant $(echo "$LS" | awk '{print $6}' | tr -d ':') pixels" "$CL" | sed -E 's/.*SIABs ([0-9 ]+) ok$/\1/' | awk '{printf "%s, %s, %s and %s", $1, $2, $3, $4}')" "camera_layout.txt quadrant line"
# how much crosstalk a source gives (CHECKLIST.md: the 256-panel correlation of source P157, unsaturated, and saturated build events)
CK="$XT/docs/CHECKLIST_templates.md"   # ~/crosstalkremoval/CHECKLIST.md until 2026-12-02 (same lines)
XC=$(grep -m1 -F '256-panel correlation plot (`overlays157_27nights/' "$CK")
def LnChkCorr "$(line "$CK" '256-panel correlation plot (`overlays157_27nights/')" "CHECKLIST.md P157 correlation line"
def XtMates   "$(echo "$XC" | grep -o -E '15 SIAB mates [0-9.]+-[0-9.]+ A' | awk '{print $4}' | sed 's/-/--/')" "CHECKLIST.md P157 mates"
def XtMateNs  "$(echo "$XC" | grep -o -E '15 SIAB mates [0-9.]+-[0-9.]+ A at \+[0-9]+ ns' | grep -o -E '\+[0-9]+ ns' | grep -o -E '[0-9]+')" "CHECKLIST.md P157 mates delay"
def XtQuad    "$(echo "$XC" | grep -o -E '48 other quadrant pixels [0-9.]+-[0-9.]+ A' | awk '{print $5}' | sed 's/-/--/')" "CHECKLIST.md P157 quadrant"
def XtQuadNs  "$(echo "$XC" | grep -o -E 'quadrant pixels [0-9.]+-[0-9.]+ A at \+[0-9]+-[0-9]+ ns' | grep -o -E '\+[0-9]+-[0-9]+ ns' | grep -o -E '[0-9]+-[0-9]+' | sed 's/-/--/')" "CHECKLIST.md P157 quadrant delay"
def XtOutR    "$(echo "$XC" | grep -o -E '192 pixels outside it zero \(r -?[0-9.]+\.\.-?[0-9.]+\)' | grep -o -E 'r -?[0-9.]+\.\.-?[0-9.]+' | awk '{print $2}' | sed 's/\.\./ and /;s/^-/$-$/')" "CHECKLIST.md P157 outside r"
def LnChkSat  "$(line "$CK" 'the other 192 |k| <= 0.007')" "CHECKLIST.md P157 saturated line"
def XtOutK    "$(grep -m1 -o -E 'the other 192 \|k\| <= [0-9]+\.[0-9]+' "$CK" | awk '{print $NF}')" "CHECKLIST.md P157 saturated outside |k|"
def ModelMDcopy "$(md5sum "$CD/scripts/crosstalk/allsignal/CrosstalkRemoval.h" | cut -c1-8)" "md5sum of CorrectedData's model copy"
# the model version (md5, first 8) the run used, as printed in its provenance line
def ModelMD   "$(grep -m1 -o -E 'CrosstalkRemoval.h [0-9a-f]{8}' "$RUNLOG" | awk '{print $2}')" "$(basename "$RUNLOG") provenance"
def ModelMDnow "$(md5sum "$H" | cut -c1-8)" "md5sum CrosstalkRemoval.h now"

# =====================================================================================================================================
# Results of the runs (the note only). Each value: the line of a record selected by a fixed string, then a field. digits <line> = the
# numbers of the line in order (everything else blanked), so field k = the k-th number of that line.
# =====================================================================================================================================
DN="$AS/decisionplots/decision_numbers.txt"; SC="$AS/logs/check_scan_all.txt"; R7="$AS/logs/R7c_report.txt"; R4="$AS/regress_v5/compare.txt"
T3="$AS/dev/test3.log"; RA="$AS/logs/R9a.out"; RB="$AS/logs/R9b.out"; CK="$AS/logs/R9b_check.txt"; CS="$WD/build/cost_split.txt"
DEC="$XT/multiprimary/DECISIONS.md"; LC="$AS/lists/cosmic.txt"; LH="$AS/lists/hled.txt"; LD="$AS/lists/devset.txt"
for f in "$DN" "$SC" "$R7" "$R4" "$T3" "$RA" "$CK" "$CS" "$DEC" "$LC" "$LH" "$LD"; do [ -r "$f" ] || { echo "make_numbers: cannot read $f"; exit 1; }; done
digits(){ echo "$1" | sed -E 's/[0-9]+-[0-9]+%//g; s/-?[0-9]+(\.[0-9]+)?(e[+-]?[0-9]+)?/ & /g' | tr -c '0-9.\n e+-' ' ' | awk '{o=""; for(i=1;i<=NF;i++) if($i ~ /^-?[0-9]+(\.[0-9]+)?(e[+-]?[0-9]+)?$/) o=o" "$i; print o}'; }
# pick <macro> <file> <fixed string selecting the line> <k-th number of that line>
pick(){ local l; l=$(grep -F -m1 -- "$3" "$2"); def "$1" "$(digits "$l" | awk -v k="$4" '{print $k}')" "$(basename "$2"): '$3' number $4"; }
pct(){ def "$1" "$(awk -v a="$2" -v b="$3" 'BEGIN{ if(b>0) printf "%.0f", 100*a/b }')" "100 x $2 / $3"; }
gv(){ grep -o "\\\\def\\\\$1{[^}]*" "$TMP" | cut -d'{' -f2; }      # a macro already written
# aft <macro> <file> <fixed string selecting the line> <word> [k] [part]: the token right after the k-th occurrence (default 1) of the
# exact token <word> on that line, without ( ) , ; : ; part p = the p-th piece of an a/b/c token.
aft(){ local l v; l=$(grep -F -m1 -- "$3" "$2"); v=$(echo "$l" | awk -v w="$4" -v k="${5:-1}" -v p="${6:-0}" '{c=0; for(i=1;i<NF;i++) if($i==w && ++c==k){ x=$(i+1); gsub(/[(),;:]/,"",x); if(p>0){split(x,a,"/"); x=a[p]} print x; exit} }');
  def "$1" "$v" "$(basename "$2"): '$3' after '$4' #${5:-1}${6:+ part $6}"; }
# ---- scan + lists ----
aft ScanNights "$SC" 'nights: old' old
aft ScanRead   "$SC" 'events_read' events_read
aft ScanUnread "$SC" 'events_read' files_unreadable
aft ScanForced "$SC" 'events_read' stored
def ListCosmic "$(grep -vc '^#' "$LC")" "non-# lines of lists/cosmic.txt"
def ListHLED   "$(grep -vc '^#' "$LH")" "non-# lines of lists/hled.txt"
def ListDev    "$(grep -vc '^#' "$LD")" "non-# lines of lists/devset.txt"
# ---- result set (R7) ----
aft RsCosA "$R7" 'pages_cosmic_tables written' written
aft RsCosB "$R7" 'pages_cosmic_every4 written' written
for p in "Uni|uniform: events" "All|all cosmic: events" "Hl|HLED: events"; do m=${p%%|*}; s=${p#*|}
  aft Rs${m}Ev "$DN" "$s" events; aft Rs${m}S "$DN" "$s" SIABs; aft Rs${m}Slone "$DN" "$s" lone
  aft Rs${m}Snc "$DN" "$s" not_converged 1; aft Rs${m}Sedge "$DN" "$s" dS_edge
  aft Rs${m}Q "$DN" "$s" quadrants; aft Rs${m}Qnc "$DN" "$s" not_converged 2; aft Rs${m}Qedge "$DN" "$s" dQ_edge; done
pct RsUniSncPct "$(gv RsUniSnc)" "$(gv RsUniS)"; pct RsUniQncPct "$(gv RsUniQnc)" "$(gv RsUniQ)"
pct RsUniSedgePct "$(gv RsUniSedge)" "$(gv RsUniS)"; pct RsUniQedgePct "$(gv RsUniQedge)" "$(gv RsUniQ)"
pct RsHlSncPct "$(gv RsHlSnc)" "$(gv RsHlS)"; pct RsHlQncPct "$(gv RsHlQnc)" "$(gv RsHlQ)"
CL=$(grep -F -m1 'classes uniform' "$DN"); clf(){ def "$1" "$(echo "$CL" | sed -E "$2")" "decision_numbers.txt classes line: $2"; }
clf ClUZero  's/.*none\/0\/1\/2\/3 [0-9]+ ([0-9]+) [0-9]+ [0-9]+ [0-9]+;.*/\1/'
clf ClUOne   's/.*none\/0\/1\/2\/3 [0-9]+ [0-9]+ ([0-9]+) [0-9]+ [0-9]+;.*/\1/'
clf ClUTwo   's/.*none\/0\/1\/2\/3 [0-9]+ [0-9]+ [0-9]+ ([0-9]+) [0-9]+;.*/\1/'
clf ClUThree 's/.*none\/0\/1\/2\/3 [0-9]+ [0-9]+ [0-9]+ [0-9]+ ([0-9]+);.*/\1/'
clf FbUTwo   's/.*fallback uniform 0\/1\/2 [0-9]+ [0-9]+ ([0-9]+),.*/\1/'
clf FbATwo   's/.*all cosmic ([0-9]+) [0-9]+ ([0-9]+); provisional.*/\2/'
clf ProvAll  's/.*provisional cleanings ([0-9]+) fixed1.*/\1/'
clf ProvOne  's/.*fixed1 ([0-9]+).*/\1/'
pct FbATwoPct "$(gv FbATwo)" "$(gv RsAllEv)"
# ---- page 8: own signals of non-primaries (range over the 8 class rows) ----
A8=$(grep -E '^(SIAB mate|quadrant) class' "$DN")
w8(){ echo "$A8" | awk -v w="$1" -v f="$2" '{for(i=1;i<NF;i++) if($i==w) printf f"\n", ($(i+1))*(f=="%.1f"||f=="%.0f"?100:1)}' | sort -g; }
def OwnMedLo "$(echo "$A8" | awk '{for(i=1;i<NF;i++) if($i=="A/sigma") print $(i+1)}' | sort -g | head -1)" "page 8 median A/sigma, lowest of 8 rows"
def OwnMedHi "$(echo "$A8" | awk '{for(i=1;i<NF;i++) if($i=="A/sigma") print $(i+1)}' | sort -g | tail -1)" "page 8 median A/sigma, highest of 8 rows"
def OwnInLo  "$(w8 '|A|<3sigma' '%.0f' | head -1)" "page 8 |A| < 3 sigma (%), lowest"
def OwnInHi  "$(w8 '|A|<3sigma' '%.0f' | tail -1)" "page 8 |A| < 3 sigma (%), highest"
def OwnNegLo "$(w8 'A<-3sigma' '%.1f' | head -1)" "page 8 A < -3 sigma (%), lowest"
def OwnNegHi "$(w8 'A<-3sigma' '%.1f' | tail -1)" "page 8 A < -3 sigma (%), highest"
# ---- page 11: provisional K_Q = 1 cleanings ----
aft PvRmsFirst "$DN" 'SIABs first/fitted-clean/fixed1-clean' median 1 1
aft PvRmsFit   "$DN" 'SIABs first/fitted-clean/fixed1-clean' median 1 2
aft PvRmsOne   "$DN" 'SIABs first/fitted-clean/fixed1-clean' median 1 3
aft PvKQone    "$DN" 'quadrants with a fixed-1 cleaning' median 1
def PvKQfit "$(grep -F -m1 'quadrants with a fixed-1 cleaning' "$DN" | grep -o -E '\(K_Q [0-9]+, [0-9.]+' | awk '{print $3}')" "decision_numbers.txt: fitted-cleaning quadrants' K_Q median"
def PvOver "$(awk -v a="$(gv PvKQone)" 'BEGIN{printf "%.1f", 1/a}')" "1 / median final K_Q of quadrants with a K_Q = 1 cleaning"
# ---- page 12: HLED ----
aft HlRms "$DN" 'page 12 HLED' median 1
aft HlKS  "$DN" 'page 12 HLED' median 2
aft HlKQ  "$DN" 'page 12 HLED' median 3
# ---- page 4/7 headline: vs multisiab 482 and pages_v5 ----
aft OmSmsOld "$DN" 'SIAB vs multisiab 482:' median; aft OmSmsNew "$DN" 'SIAB vs multisiab 482:' '->'
aft OmSmsBet "$DN" 'SIAB vs multisiab 482:' better; aft OmSmsWor "$DN" 'SIAB vs multisiab 482:' worse
aft OmSvOld "$DN" 'SIAB vs pages_v5:' median; aft OmSvNew "$DN" 'SIAB vs pages_v5:' '->'
# ---- K vs brightness (page 6) ----
aft KbTrLow  "$DN" 'page 6 K_S trigger SIAB all 700-1000 ADC' median
aft KbTrHigh "$DN" 'page 6 K_S trigger SIAB all 2000-3000 ADC' median
aft KbOtLow  "$DN" 'page 6 K_S the other SIABs all 700-1000 ADC' median
aft KbOtHigh "$DN" 'page 6 K_S the other SIABs all 2000-3000 ADC' median
aft KbQLow   "$DN" 'page 6 K_Q 500-700 ADC' median
aft KbQHigh  "$DN" 'page 6 K_Q 2000-3000 ADC' median
E=$(grep -E '^page 9 dS edge' "$DN")
def EdgeLowPct  "$(echo "$E" | awk '{split($8,r,"-"); if(r[1]+0<1000){a+=$10; b+=$12}} END{printf "%.0f", 100*a/b}')" "page 9: delta_S at grid end, brightest primary < 1000 ADC (%)"
def EdgeHighPct "$(echo "$E" | awk '{split($8,r,"-"); if(r[1]+0>=1000){a+=$10; b+=$12}} END{printf "%.0f", 100*a/b}')" "page 9: delta_S at grid end, brightest primary >= 1000 ADC (%)"
# ---- checks ----
def RegSame "$(grep -o -E '^ *[0-9]+ same' "$R4" | grep -o -E '[0-9]+' | head -1)" "regress_v5/compare.txt"
def ChkN    "$(grep -c 'K closed form' "$T3")" "dev/test3.log CHECK lines"
def ChkMax  "$(grep -o -E '\|dK\| [0-9.e+-]+' "$T3" | awk '{print $2}' | sort -g | tail -1 | awk '{printf "%.1e", $1}' | sed -E 's/e-0?([0-9]+)/\\times10^{-\1}/; s/^0\.0\\times10\^\{-0*0\}$/0/')" "dev/test3.log largest |dK|"
# ---- CorrectedData tests (R9a = 20260603, R9b = 20241023) ----
for r in A B; do f=$([ $r = A ] && echo "$RA" || echo "$RB")
  for t in Test HLED; do l=$(grep -m1 "^$t: [0-9]* entries corrected" "$f"); x=$(digits "$l")
    n=$(echo "$x" | awk '{print $1}'); def "Cd$r${t}N" "$n" "$(basename "$f"): $t entries"
    def "Cd$r${t}S"   "$(echo "$x" | awk '{print $5}')"  "$(basename "$f"): $t SIABs"
    def "Cd$r${t}Snc" "$(echo "$x" | awk '{print $6}')"  "$(basename "$f"): $t SIABs not converged"
    def "Cd$r${t}Q"   "$(echo "$x" | awk '{print $7}')"  "$(basename "$f"): $t quadrants"
    def "Cd$r${t}Qnc" "$(echo "$x" | awk '{print $8}')"  "$(basename "$f"): $t quadrants not converged"
    def "Cd$r${t}FbOne" "$(echo "$x" | awk '{print $11}')" "$(basename "$f"): $t fallback 1"
    def "Cd$r${t}FbTwo" "$(echo "$x" | awk '{print $12}')" "$(basename "$f"): $t fallback 2"
    def "Cd$r${t}Cpu" "$(echo "$x" | awk '{print $14}')" "$(basename "$f"): $t CPU s"
    def "Cd$r${t}CpuH" "$(echo "$x" | awk '{printf "%.1f", $14/3600}')" "$(basename "$f"): $t CPU h"
    def "Cd$r${t}Wall" "$(echo "$x" | awk '{print $15}')" "$(basename "$f"): $t wall s"
    def "Cd$r${t}Line" "$(grep -n -m1 "^$t: [0-9]* entries corrected" "$f" | cut -d: -f1)" "$(basename "$f") line"
  done; done
def CdAChkN "$(grep 'CHECK vs CEvent' "$RA" | awk '{s+=$7} END{print s}')" "R9a.out: pixel-entries in the CEvent CHECK (all trees)"
def CdAChkMax "$(grep 'CHECK vs CEvent' "$RA" | grep -o -E 'max \|diff\| [0-9.]+' | awk '{print $3}' | sort -g | tail -1 | awk '{printf "%.4f", $1}')" "R9a.out: largest CEvent CHECK difference (PE)"
def CdAChkLine "$(grep -n -m1 'tree Test CHECK vs CEvent' "$RA" | cut -d: -f1)" "R9a.out line"
def CkPass "$(grep -c '^PASS' "$CK")" "R9b_check.txt PASS lines"
def CkFail "$(grep -c '^FAIL' "$CK")" "R9b_check.txt FAIL lines"
def CkSamples "$(grep 'untouched pixels == raw x calibration' "$CK" | grep -o -E '[0-9]+ samples' | awk '{s+=$1} END{printf "%.1f", s/1e6}')" "R9b_check.txt untouched samples (millions)"
def CkDevA "$(grep -o -E 'max \|dA\| [0-9.]+' "$CK" | awk '{print $3}')" "R9b_check.txt dev-set max |dA| (ADC)"
def CkDevLine "$(grep -n -m1 'dev set 1 events' "$CK" | cut -d: -f1)" "R9b_check.txt line"
cs(){ def "$1" "$(grep -F -m1 -- "$2" "$CS" | awk -v k="$3" '{for(i=1;i<=NF;i++) if($i==k){print $(i+1); exit}}')" "cost_split.txt: '$2' $3"; }
cs CsBTestFlN  'R9b CrosstalkFit bin 192-256' entries;  cs CsBTestFlPct 'R9b CrosstalkFit bin 192-256' share_pct
cs CsBTestFlMean 'R9b CrosstalkFit bin 192-256' mean_s
cs CsBHledFlN  'R9b CrosstalkFit_HLED bin 192-256' entries; cs CsBHledFlPct 'R9b CrosstalkFit_HLED bin 192-256' share_pct
cs CsBHledFlMean 'R9b CrosstalkFit_HLED bin 192-256' mean_s
cs CsBTestMidN 'R9b CrosstalkFit bin 65-191' entries
cs CsBTestLowN 'R9b CrosstalkFit bin 0-16' entries; cs CsBTestLowMean 'R9b CrosstalkFit bin 0-16' mean_s
cs CsBTestSmN 'R9b CrosstalkFit bin 17-64' entries; cs CsBTestSmMean 'R9b CrosstalkFit bin 17-64' mean_s
cs CsAHledFlN  'R9a CrosstalkFit_HLED bin 192-256' entries; cs CsAHledFlMean 'R9a CrosstalkFit_HLED bin 192-256' mean_s
cs CsATestMean 'R9a CrosstalkFit bin 0-16' mean_s
def CsFlMin "$(awk -v a="$(gv CsBTestFlMean)" -v b="$(gv CsBHledFlMean)" -v c="$(gv CsAHledFlMean)" 'BEGIN{printf "%.0f", (a<b?(a<c?a:c):(b<c?b:c))/60}')" "smallest mean flash time of the 3 samples, minutes"
def CsFlMax "$(awk -v a="$(gv CsBTestFlMean)" -v b="$(gv CsBHledFlMean)" -v c="$(gv CsAHledFlMean)" 'BEGIN{printf "%.0f", (a>b?(a>c?a:c):(b>c?b:c))/60}')" "largest mean flash time of the 3 samples, minutes"
RC=$(grep -E '^class [0-3]: SIAB' "$DN")
def RmsSLo "$(echo "$RC" | awk '{printf "%.2f\n", $11}' | sort -g | head -1)" "page 2/3 SIAB after/noise, lowest class median"
def RmsSHi "$(echo "$RC" | awk '{printf "%.2f\n", $11}' | sort -g | tail -1)" "page 2/3 SIAB after/noise, highest class median"
def RmsQLo "$(echo "$RC" | awk '{printf "%.2f\n", $23}' | sort -g | head -1)" "page 2/3 quadrant after/noise, lowest class median"
def RmsQHi "$(echo "$RC" | awk '{printf "%.2f\n", $23}' | sort -g | tail -1)" "page 2/3 quadrant after/noise, highest class median"
def ExFiveSFourteen "$(grep -m1 -o -E 'SIAB S14 \(Q0, #2\): 1 primaries, brightest P[0-9]+ raw [0-9.]+' "$AS/devset_v3/event_20241221_020803_0000_E5/summary.txt" | awk '{printf "%.0f", $NF}')" "E5 summary.txt S14 brightest raw ADC"
def ExFiveSFifteen "$(grep -m1 -o -E 'SIAB S15 \(Q0, #1, trigger\): 1 primaries, brightest P[0-9]+ raw [0-9.]+' "$AS/devset_v3/event_20241221_020803_0000_E5/summary.txt" | awk '{printf "%.0f", $NF}')" "E5 summary.txt S15 brightest raw ADC"
# ---- 2026-11-23 (DECISIONS 110-113): 2-cycle stop, saturated-template suggestion + runs >= 5 = run 4, edge artefact, CorrectedData today ----
CYS="$AS/dev/cyclestop/timing_summary.txt"; EGD="$AS/edgecheck/startDip_20241023_0432.txt"; EGT="$AS/edgecheck/template_P164_P165.txt"
EGN="$AS/edgecheck/night_pedestal_shift.txt"; R5C="$AS/satfallback/run5to4_census.txt"
ACN="$CD/scripts/ApplyCorrections.cpp"; FDV="$CD/scripts/FlasherDivision.h"; BCH="$CD/scripts/BadChannels.h"; SGS="$CD/scripts/SatTemplateSuggest.sh"
TDR="$CD/TestDay_cleanprim/resources/summary.txt"; TDF="$CD/TestDay_cleanprim/20241023/plots/FlashCut_20241023.txt"; TDS="$CD/TestDay_cleanprim/20241023/plots/SlowEvents_20241023.txt"
TDC="$CD/TestDay_cleanprim/20241023/checks"; MCT="$CD/TestRuns/model31a5_20261123"; CCV="$CD/FlashLevels/CalibrationCoverage/README.txt"
CKS="$AS/cookie/scan_full/nights"
for f in "$CYS" "$EGD" "$EGT" "$EGN" "$R5C" "$ACN" "$FDV" "$BCH" "$SGS" "$TDR" "$TDF" "$TDS" "$CCV" "$MCT/check_same_A_vs_B_off.txt" "$MCT/check_same_A_vs_C_default.txt" "$MCT/check_C_default_devset_default.txt"; do
  [ -r "$f" ] || { echo "make_numbers: cannot read $f"; exit 1; }; done
kw(){ grep -m1 -E "^$1" "$2" | awk -v k="$3" '{for(i=1;i<NF;i++) if($i==k){ print $(i+1); exit }}'; }   # value after key $3 on the first line of $2 starting with $1
# 2-cycle stop: code + timing_summary.txt (timing_compare.sh: off vs on side by side, same load) + check_stops.sh lines
def CycTolK     "$(num "$H" 'cycTolK = [0-9.]+')"             "CrosstalkRemoval.h:$(line "$H" 'double cycTolK = ')"
L LnCycleSet    "$H" 'int    cycleStop = 1;'
L LnCycTol     "$H" 'double cycTolK = '
L LnBtSampleZero "$XT/templates/buildtemplates.C" 'sample 0 sits ~40 ADC off'
L LnCycleTest   "$H" 'struct Cycle { bool found = false'
L LnCycleUse    "$H" 'if(cy.found){ cyc = true; kept = cy.keepPrev ? r - 1 : r;'
L LnCycleQuad   "$H" 'if(cy.found){ Q.cycled = true;'
L LnCycleFlag   "$H" '_2cycle_stop"); else if(!S.converged)'
def CyEv        "$(kw 'time300 events' "$CYS" events)"           "timing_summary.txt time300 events"
def CyOff       "$(kw 'time300 events' "$CYS" off_s)"            "timing_summary.txt time300 off_s"
def CyOn        "$(kw 'time300 events' "$CYS" on_s)"             "timing_summary.txt time300 on_s"
def CyPct       "$(kw 'time300 events' "$CYS" change_pct | tr -d -)" "timing_summary.txt time300 change_pct (a decrease)"
def CyFlagEv    "$(kw 'time300 events' "$CYS" flagged_events)"   "timing_summary.txt time300 flagged_events"
def CyFlagOff   "$(kw 'time300 events' "$CYS" flagged_off_s)"    "timing_summary.txt time300 flagged_off_s"
def CyFlagOn    "$(kw 'time300 events' "$CYS" flagged_on_s)"     "timing_summary.txt time300 flagged_on_s"
def CyFlagPct   "$(kw 'time300 events' "$CYS" flagged_change_pct | tr -d -)" "timing_summary.txt time300 flagged_change_pct (a decrease)"
def CyRoundsOff "$(kw 'time300 rounds' "$CYS" siab_off)"         "timing_summary.txt time300 rounds siab_off"
def CyRoundsOn  "$(kw 'time300 rounds' "$CYS" siab_on)"          "timing_summary.txt time300 rounds siab_on"
def CyRoundsPct "$(awk -v a="$(kw 'time300 rounds' "$CYS" siab_off)" -v b="$(kw 'time300 rounds' "$CYS" siab_on)" 'BEGIN{printf "%.1f", 100*(a-b)/a}')" "100 x (siab_off - siab_on) / siab_off"
def CyKsStops   "$(kw 'time300 rounds' "$CYS" ks_stops)"         "timing_summary.txt time300 ks_stops"
def CyKsCap     "$(kw 'time300 rounds' "$CYS" ks_at_cap)"        "timing_summary.txt time300 ks_at_cap"
def CyQStops    "$(kw 'time300 rounds' "$CYS" q_stops)"          "timing_summary.txt time300 q_stops"
def CyKsN       "$(kw 'time300 changed' "$CYS" ks_n)"            "timing_summary.txt time300 changed ks_n"
def CyKsMax     "$(kw 'time300 changed' "$CYS" ks_max | awk '{printf "%.3f", $1}')" "timing_summary.txt time300 changed ks_max"
def CyKqN       "$(kw 'time300 changed' "$CYS" kq_n)"            "timing_summary.txt time300 changed kq_n"
def CyKqMax     "$(kw 'time300 changed' "$CYS" kq_max | awk '{printf "%.3f", $1}')" "timing_summary.txt time300 changed kq_max"
def CyTrS       "$(kw 'time300 changed' "$CYS" traces_same)"     "timing_summary.txt time300 changed traces_same"
def CyTrAll     "$(kw 'time300 changed' "$CYS" traces_siabs)"    "timing_summary.txt time300 changed traces_siabs"
def CyDevEv     "$(kw 'time events' "$CYS" events)"              "timing_summary.txt time events"
def CyDevPct    "$(kw 'time events' "$CYS" change_pct | tr -d -)" "timing_summary.txt time change_pct (a decrease)"
def CyStopsN    "$(grep '^stops ' "$CYS" | awk '{s+=$4} END{print s}')"  "timing_summary.txt stops lines, n summed over 3 sets"
def CyStopsCap  "$(grep '^stops ' "$CYS" | awk '{s+=$6} END{print s}')"  "timing_summary.txt stops lines, cap summed"
def CyStopsConv "$(grep '^stops ' "$CYS" | awk '{s+=$8} END{print s}')"  "timing_summary.txt stops lines, converged summed"
def CyStopsExact "$(grep '^stops ' "$CYS" | awk '{s+=$12} END{print s}')" "timing_summary.txt stops lines, exact summed"
# saturated templates: suggestion threshold, runs >= 5 = run 4 in the build, census
def SgMin       "$(grep -m1 -o -E 'SAT_SUGGEST_MIN:-[0-9]+' "$SGS" | sed 's/.*:-//')"        "SatTemplateSuggest.sh:$(line "$SGS" 'SAT_SUGGEST_MIN:-')"
L LnSgMin       "$SGS" 'MIN=${2:-${SAT_SUGGEST_MIN:-'
L LnSgNew       "$SGS" '# NEW = an event the library v1 build could not have used'
# where the suggestions are written, where a suggested build goes, which library CorrectedData reads (2026-11-25, user: give the location)
L LnSgOut       "$SGS" '# Writes <output root>/resources/sat_templates/:'
L LnSgLib       "$SGS" 'mkdir library_$D && for d in library/PrimaryPixel*'
L LnSgCopy      "$SGS" 'copy it next to v1 in DataAnalysis/crosstalkSuppresion/library/'
L LnCdLib       "$CD/run_script.sh" '/cedar/DataAnalysis/crosstalkSuppresion/library/CrosstalkTemplates_v1.root'
# run-time estimates, 44.0 V files only (2026-11-25, user: "estimated runtimes for OSPOOL and Phonex embers and inferno. hours only for
# 1 week, oct24-dec25 and all data at 44V only"): ~/crosstalkremoval/runtime_chart/make_runtime44.py -> numbers44.txt, tab_runtime44.tex
RT="$XT/runtime_chart/numbers44.txt"; [ -r "$RT" ] || { echo "make_numbers: cannot read $RT (run make_runtime44.py)"; exit 1; }
thou(){ awk -v x="$1" 'BEGIN{n=sprintf("%d", x+0.5); o=""; while(length(n)>3){o="{,}" substr(n,length(n)-2) o; n=substr(n,1,length(n)-3)} print n o}'; }
inp(){ grep -m1 -E "^  $1 = " "$RT" | sed 's/.* = //'; }
def RtPhxRateLo  "$(thou "$(inp phx_rate_lo)")"  "numbers44.txt INPUTS phx_rate_lo"
def RtPhxRateHi  "$(thou "$(inp phx_rate_hi)")"  "numbers44.txt INPUTS phx_rate_hi"
def RtLabRateLo  "$(thou "$(inp rate_lo)")"      "numbers44.txt INPUTS rate_lo"
def RtLabRateHi  "$(thou "$(inp rate_hi)")"      "numbers44.txt INPUTS rate_hi"
def RtOspOver    "$(inp ospool_overhead)"        "numbers44.txt INPUTS ospool_overhead"
def RtNasLo      "$(inp nas_slow | sed 's/\.0$//')" "numbers44.txt INPUTS nas_slow (MB/s)"
def RtNasHi      "$(inp nas_fast | sed 's/\.0$//')" "numbers44.txt INPUTS nas_fast (MB/s)"
def RtCores      "$(inp cores_main)"             "numbers44.txt INPUTS cores_main"
def RtInfTasks   "$(inp inf_tasks)"              "numbers44.txt INPUTS inf_tasks"
def RtInfSlots   "$(inp inf_slots)"              "numbers44.txt INPUTS inf_slots"
def RtInfGB      "$(inp inf_gb_task)"            "numbers44.txt INPUTS inf_gb_task"
def RtEmbSlots   "$(inp emb_slots)"              "numbers44.txt INPUTS emb_slots"
RTALL=$(grep -m1 '^All data' "$RT")
def RtAllGB      "$(thou "$(echo "$RTALL" | grep -o -E 'all [0-9]+ files [0-9.]+ GB' | awk '{print $4}')")" "numbers44.txt All data: all files GB"
def RtNoBiasN    "$(thou "$(echo "$RTALL" | grep -o -E 'census: [0-9]+ files' | awk '{print $2}')")"      "numbers44.txt All data: no bias in the census, files"
def RtNoBiasGB   "$(echo "$RTALL" | grep -o -E 'census: [0-9]+ files [0-9.]+ GB' | awk '{printf "%.0f", $4}')" "numbers44.txt All data: no bias in the census, GB"
def RtLvlGB      "$(thou "$(echo "$RTALL" | grep -o -E 'flash level now: [0-9.]+ GB' | awk '{print $4}')")"   "numbers44.txt All data: 44.0 V on nights with a 44 V flash level"
def RtSizeDate   "$(head -1 "$XT/runtime_chart/merged_sizes_20261125.txt" | grep -o -E '20[0-9]{2}-[0-9]{2}-[0-9]{2}')" "merged_sizes_20261125.txt header"
L LnRunFiveFour "$BS"  'const bool run5to4 = '
def RfPix       "$(kw 'run5to4' "$R5C" pixels_without_run4)"     "run5to4_census.txt pixels_without_run4"
def RfEv        "$(kw 'run5to4' "$R5C" build_events_run5plus)"   "run5to4_census.txt build_events_run5plus"
def RfTen       "$(kw 'run5to4' "$R5C" pixels_with_10plus)"      "run5to4_census.txt pixels_with_10plus"
# edge artefact: startDip.C record (part 1 n = 0, part 2 n = 0), template P164 -> P165 case 1, night_pedestal_shift.txt
EGQ=$(awk '/^# \(1\)/{p=1} /^# \(2\)/{p=0} p && $1 == "0" {print; exit}' "$EGD"); EGC=$(awk '/^# \(2\)/{p=1} p && $1 == "0" {print; exit}' "$EGD")
def EgDipQuiet  "$(echo "$EGQ" | awk '{printf "%.0f", $2}')"     "startDip_20241023_0432.txt part 1 sample 0, quiet SIABs"
def EgDipBright "$(echo "$EGQ" | awk '{printf "%.0f", $3}')"     "startDip_20241023_0432.txt part 1 sample 0, next to a bright mate"
def EgDipRest   "$(awk '/^# \(1\)/{p=1} /^# \(2\)/{p=0} p && $1 ~ /^[0-9]+$/ && $1 > 0 {for(i=2;i<=3;i++){x=$i; if(x<0)x=-x; if(x>m)m=x}} END{printf "%.0f", m}' "$EGD")" "startDip part 1, largest |value| at samples 1-29"
def EgQuietN    "$(grep -m1 -o -E '[0-9]+ pixel traces;' "$EGD" | awk '{print $1}')" "startDip part 1, quiet-SIAB pixel traces"
def EgLiftA     "$(echo "$EGC" | awk '{printf "%.0f", $2}')"     "startDip part 2 sample 0, 1-4 primaries"
def EgLiftB     "$(echo "$EGC" | awk '{printf "%.0f", $3}')"     "startDip part 2 sample 0, 5-19 primaries"
def EgLiftC     "$(echo "$EGC" | awk '{printf "%.0f", $4}')"     "startDip part 2 sample 0, 20-63 primaries"
def EgTplFlat   "$(head -1 "$EGT" | awk '{printf "%.3f", $2}')"  "template_P164_P165.txt first bin (u = -2499 ns), case 1"
def EgTplEarly  "$(awk '$1 < -2300 {if($2>m)m=$2} END{printf "%.3f", m}' "$EGT")" "template_P164_P165.txt largest case-1 value at u < -2300 ns"
def EgTplPeak   "$(awk '$1 > -300 && $1 < 300 {if($2>m)m=$2} END{printf "%.3f", m}' "$EGT")" "template_P164_P165.txt largest case-1 value at |u| < 300 ns"
def EgRows      "$(kw 'night' "$EGN" pixel_rows)"                "night_pedestal_shift.txt pixel_rows"
def EgMean      "$(kw 'night' "$EGN" mean_abs_shift_ADC)"        "night_pedestal_shift.txt mean_abs_shift_ADC"
def EgOverFive  "$(kw 'night' "$EGN" over5)"                     "night_pedestal_shift.txt over5"
def EgMax       "$(kw 'night' "$EGN" max_ADC)"                   "night_pedestal_shift.txt max_ADC"
# CorrectedData today: code lines + defaults
L LnCdFn        "$ACN" 'Corrected CorrectCrosstalk(xtr::Model& M,'
L LnCdFrac      "$ACN" 'EnvD("CD_FLASH_FRACTION", 0.5)'
L LnCdMaxSec    "$ACN" 'set.maxSec = EnvD("CD_MAXSECONDS", 0);'
L LnCdCycCol    "$ACN" '"chi2ndf n_receivers K_fixed K_applied delta_at_grid_end stages rounds converged primaries two_cycle_stop";'
L LnCdNotConv   "$ACN" 'nNotConv += !S.converged && !S.cycled;'
L LnFdRule      "$FDV" 'struct Rule {'
L LnFdRefuse    "$FDV" 'A night without a 44 V level'
# LnFdOnly / LnFdCode: see the 2026-12-04 block below (the rule changed on 2026-11-27, DECISIONS 120)
L LnFdCutLow    "$FDV" 'inline int Cut415(const std::string& night){'
def FdCutDate   "$(grep -m1 -o -E 'night >= "[0-9]+" \? [0-9]+ : [0-9]+' "$FDV" | grep -o -E '[0-9]{8}')"   "FlasherDivision.h Cut415 date"
def FdCutNew    "$(grep -m1 -o -E 'night >= "[0-9]+" \? [0-9]+ : [0-9]+' "$FDV" | awk '{print $5}')"   "FlasherDivision.h Cut415 from the date"
def FdCutOld    "$(grep -m1 -o -E 'night >= "[0-9]+" \? [0-9]+ : [0-9]+' "$FDV" | awk '{print $7}')"   "FlasherDivision.h Cut415 before the date"

# ---- 2026-12-04 (fixes-only note of 4 December; DECISIONS 119-130): CorrectedData's rules of today, the 100-240 ADC templates ----
L LnFdOnly      "$FDV" 'bool only44 = false;'
L LnFdBias      "$FDV" 'd.biasClass = (d.biasV == 44.0f || d.biasV == kAlso44V) ? 44'
L LnFdClassify  "$FDV" 'inline Division Classify(const Rule& R, bool hledTree'
L LnFdCode      "$FDV" 'if(d.aboveCut)                            d.code = 1;'
L LnFdLit       "$FDV" 'const int kLitPixelADC = '
L LnFdAlso      "$FDV" 'const float kAlso44V = '
L LnFdBad       "$FDV" 'const float kBadBiasV = '
L LnFdWarm      "$FDV" 'inline bool WarmUpFile('
L LnFdDim       "$FDV" 'inline bool IsDim('
L LnFdDimVal    "$FDV" 'double dimRatio44 = '
L LnFdNoFl      "$FDV" 'R.noFlasher = true; R.noFlasherWhy = "CamFlasher44 and CamFlasher415 are 1 in every pixel"'
L LnFdBadList   "$FDV" 'data_lists/bad_flasher_nights.txt";'
L LnFdNoFlCode  "$FDV" 'if(!testTree)                             d.code = 5;'
def FdLitADC    "$(num "$FDV" 'kLitPixelADC = [0-9]+')"                                     "FlasherDivision.h:$(line "$FDV" 'const int kLitPixelADC = ')"
def FdAlsoV     "$(grep -m1 -o -E 'kAlso44V = [0-9.]+[0-9]' "$FDV" | awk '{print $3}')"     "FlasherDivision.h:$(line "$FDV" 'const float kAlso44V = ')"
def FdBadV      "$(grep -m1 -o -E 'kBadBiasV = [0-9.]+[0-9]' "$FDV" | awk '{print $3}')"    "FlasherDivision.h:$(line "$FDV" 'const float kBadBiasV = ')"
def FdDimRff    "$(grep -m1 -o -E 'dimRatio44 = [0-9.]+[0-9]' "$FDV" | awk '{print $3}')"   "FlasherDivision.h dimRatio44"
def FdDimFff    "$(grep -m1 -o -E 'dimFloor44 = [0-9]+' "$FDV" | awk '{print $3}')"         "FlasherDivision.h dimFloor44"
def FdDimRfo    "$(grep -m1 -o -E 'dimRatio415 = [0-9.]+[0-9]' "$FDV" | awk '{print $3}')"  "FlasherDivision.h dimRatio415"
def FdDimFfo    "$(grep -m1 -o -E 'dimFloor415 = [0-9]+' "$FDV" | awk '{print $3}')"        "FlasherDivision.h dimFloor415"
L LnCdOnlyDef   "$ACN" 'EnvD("CD_ONLY44", 0) != 0'
L LnCdBadBias   "$ACN" 'if(fdv::BadBias(d)){'
L LnCdWarm      "$ACN" 'const bool warmUpFile = fdv::WarmUpFile(nTestIn);'
RS="$CD/run_script.sh"; [ -r "$RS" ] || { echo "make_numbers: cannot read $RS"; exit 1; }
L LnRsSkip      "$RS" 'echo "run_script.sh: SKIPPED bad input (${WHY#bad }) $NIGHT $BASE"; exit 0;;'
L LnRsWeak      "$RS" 'export AS_WEAKADC=${AS_WEAKADC-0}'
L LnRsPhases    "$RS" 'PHASES=${CD_PHASES:-X}; KEEP_CR=${CD_KEEP_CR:-1}'
L LnWeakSet     "$H"  'double weakADC = 0;'
L LnWeakThr     "$H"  'double PrimThr() const {'
# the 100-240 ADC templates: test numbers from DECISIONS.md 121 / 123, the regression of the switch from dev/weak/README.txt
D121=$(grep -m1 -o -E 'pilot20: no M gain below [0-9]+ ADC, Q [0-9.]+ % worse, CPU x[0-9]+' "$DEC")
def WkPilotN    "$(echo "$D121" | grep -o -E '^pilot[0-9]+' | tr -dc '0-9')"                "DECISIONS.md 121 pilot<N> (test events)"
def WkPilotADC  "$(echo "$D121" | grep -o -E 'below [0-9]+' | awk '{print $2}')"            "DECISIONS.md 121 pilot20"
def WkPilotQ    "$(echo "$D121" | grep -o -E 'Q [0-9.]+' | awk '{print $2}')"               "DECISIONS.md 121 pilot20"
def WkPilotCpu  "$(echo "$D121" | grep -o -E 'CPU x[0-9]+' | tr -dc '0-9')"                 "DECISIONS.md 121 pilot20"
D123=$(grep -m1 -o -E 'weak on [0-9,]+ CPU s vs off [0-9,]+ \(x[0-9.]+' "$DEC")
def WkWeekOn    "$(echo "$D123" | awk '{print $3}' | sed 's/,/{,}/')"                       "DECISIONS.md 123 timing"
def WkWeekOff   "$(echo "$D123" | awk '{print $8}' | sed 's/,/{,}/')"                       "DECISIONS.md 123 timing"
def WkWeekX     "$(echo "$D123" | grep -o -E 'x[0-9.]+' | tr -d x)"                         "DECISIONS.md 123 timing"
WR="$AS/dev/weak/README.txt"; [ -r "$WR" ] || { echo "make_numbers: cannot read $WR"; exit 1; }
def WkRegN      "$(grep -m1 -o -E 'switch unset\), [0-9]+ entries' "$WR" | grep -o -E '[0-9]+')"  "dev/weak/README.txt regression A"
def WkPrevMD    "$(grep -m1 -o -E 'CrosstalkRemoval.h [0-9a-f]{8} \(was [0-9a-f]{8}\)' "$WR" | grep -o -E 'was [0-9a-f]{8}' | awk '{print $2}')" "dev/weak/README.txt: the model before the port"
L LnWkRegA      "$WR" '-> switch unset == ef424a21.'
WN="$CD/WEAK_TEMPLATES_NOTE.md"; [ -r "$WN" ] || { echo "make_numbers: cannot read $WN"; exit 1; }
def WkADC       "$(grep -m1 -o -E 'AS_WEAKADC=[0-9]+' "$WN" | cut -d= -f2)"                    "CorrectedData/WEAK_TEMPLATES_NOTE.md: AS_WEAKADC= of one run"
L LnWkNote      "$WN" 'AS_WEAKADC=100'
L LnSgXT        "$SGS" 'XT=${XT_DIR:-$HOME/crosstalkremoval}'
# trigger fallback switch + no-fallback test (2026-11-25, decisions 115, 118)
L LnFbSwitch    "$H" 'if(!pass){ if(S.trigFallback){'
NFS="$AS/dev/nofallback/out_sample440/summary.txt"; NFR="$AS/dev/nofallback/README.txt"
def NfTot       "$(grep -m1 -o -E '^fb2: [0-9]+ events' "$NFS" | awk '{print $2}')"   "nofallback summary.txt fb2 events"
def NfSame      "$(awk '/^fb2:/{f=1} f && /A \(no fallback/{print $(NF-2); exit}' "$NFS")"   "nofallback summary.txt fb2 A identical"
def NfDiff      "$(awk '/^fb2:/{f=1} f && /A \(no fallback/{print $NF-$(NF-2); exit}' "$NFS")"   "nofallback summary.txt fb2 A differ"
def NfBright    "$(awk '/^fb2:/{f=1} f && /maxDiffA/{for(i=1;i<NF;i++) if($i=="brightest"){v=$(i+1)+0; if(m==""||v<m)m=v}} END{printf "%d", m}' "$NFS")"   "nofallback summary.txt smallest brightest of the A-changed events"
def NfQDef      "$(awk '/^fb2:/{f=1} f && /^  quality/{for(i=1;i<NF;i++) if($i=="default"){gsub(",","",$(i+1)); print $(i+1); exit}}' "$NFS")"   "nofallback summary.txt fb2 quality default"
def NfQA        "$(awk '/^fb2:/{f=1} f && /^  quality/{for(i=1;i<NF;i++) if($i=="A"){gsub(",","",$(i+1)); print $(i+1); exit}}' "$NFS")"   "nofallback summary.txt fb2 quality A"
def NfCpuDef    "$(grep -m1 -o -E 'CPU [0-9]+ -> [0-9]+ s; events with' "$NFR" | awk '{print $2}')"   "nofallback README.txt CPU of the A-changed events, default"
def NfCpuA      "$(grep -m1 -o -E 'CPU [0-9]+ -> [0-9]+ s; events with' "$NFR" | awk '{print $4}')"   "nofallback README.txt CPU of the A-changed events, no fallback"
L LnBcConst     "$BCH" 'const double kFlatADC   = 3;'
L LnBcSetA      "$BCH" 'const int    kSetA[20] = {'
def CdFrac      "$(grep -m1 -o -E 'CD_FLASH_FRACTION", [0-9.]+' "$ACN" | awk '{print $2}')" "ApplyCorrections.cpp CD_FLASH_FRACTION default"
def BcMin       "$(num "$BCH" 'kCookieMin = [0-9]+')"            "BadChannels.h:$(line "$BCH" 'kCookieMin = ')"
def BcFirst     "$(num "$BCH" 'kCookieFirst = [0-9]+')"          "BadChannels.h:$(line "$BCH" 'kCookieFirst = ')"
def BcLast      "$(num "$BCH" 'kCookieLast = [0-9]+')"           "BadChannels.h:$(line "$BCH" 'kCookieFirst = ')"
# the test night 20241023 (TestDay_cleanprim, model 58d940ac): resources.sh summary, FlashCut and SlowEvents records, per-file checks
def TdFiles     "$(grep -m1 '^files:' "$TDR" | awk '{print $2}')"                         "TestDay_cleanprim resources/summary.txt files"
def TdGB        "$(grep -m1 '^nights:' "$TDR" | sed -E 's/.*input ([0-9.]+) GB.*/\1/')"   "resources/summary.txt input GB"
def TdEntries   "$(grep -m1 '^nights:' "$TDR" | sed -E 's/.*entries ([0-9]+) =.*/\1/')"   "resources/summary.txt entries"
def TdFlash     "$(grep -m1 '^nights:' "$TDR" | sed -E 's/.*= ([0-9]+) flasher events.*/\1/')" "resources/summary.txt flasher events"
def TdCorr      "$(grep -m1 '^nights:' "$TDR" | sed -E 's/.* ([0-9]+) crosstalk-corrected.*/\1/')" "resources/summary.txt crosstalk-corrected"
def TdCpuH      "$(grep -m1 '^CPU:' "$TDR" | awk '{print $2}')"                           "resources/summary.txt CPU h"
def TdCpuGB     "$(grep -m1 '^rates:' "$TDR" | awk '{print $2}')"                         "resources/summary.txt CPU s per input GB"
def TdPeakMB    "$(grep -m1 '^per file:' "$TDR" | sed -E 's/.*max ([0-9]+)$/\1/')"         "resources/summary.txt peak memory max"
def TdOverTen   "$(grep -m1 '^over 10 s:' "$TDS" | awk '{print $4}')"                     "SlowEvents_20241023.txt over 10 s entries"
def TdOverTenPct "$(grep -m1 '^over 10 s:' "$TDS" | sed -E 's/.*entries \(([0-9.]+) %.*/\1/')" "SlowEvents_20241023.txt share of corrected entries"
def TdOverTenCpu "$(grep -m1 '^over 10 s:' "$TDS" | sed -E 's/.*= ([0-9.]+) % of the model CPU.*/\1/')" "SlowEvents_20241023.txt share of the CPU"
def TdLargest   "$(grep -m1 '^corrected entries:' "$TDF" | sed -E 's/.*largest ([0-9.]+) s.*/\1/')" "FlashCut_20241023.txt largest entry"
def TdLevel     "$(grep -m1 '^flash rule:' "$TDF" | sed -E 's/.*level44 ([0-9.]+) ADC.*/\1/')" "FlashCut_20241023.txt level44"
def TdMaxCorr   "$(grep -m1 '^largest corrected entry' "$TDF" | sed -E 's/.*entry ([0-9.]+) x level44.*/\1/')" "FlashCut_20241023.txt largest corrected entry / level44"
def TdMinFlash  "$(grep -m1 '^largest corrected entry' "$TDF" | sed -E 's/.*smallest flash ([0-9.]+) x level44.*/\1/')" "FlashCut_20241023.txt smallest flash / level44"
def TdChkPass   "$(grep -l 'RESULT: ALL PASS' "$TDC"/*.check | wc -l)"                     "TestDay_cleanprim checks: files ALL PASS"
def TdChkPed    "$(grep -L 'RESULT: ALL PASS' "$TDC"/*.check | xargs grep -h '^FAIL' | grep -c 'stored pedestal within 5 ADC')" "TestDay_cleanprim checks: files whose only FAIL is the pedestal check"
def TdChkOther  "$(grep -L 'RESULT: ALL PASS' "$TDC"/*.check | xargs grep -h '^FAIL' | grep -vc 'stored pedestal within 5 ADC')" "TestDay_cleanprim checks: other FAIL lines"
# the model copy of 23 November (TestRuns/model31a5_20261123)
def McEntries   "$(grep -m1 -o -E 'Test: [0-9]+ common entries, traces 0 differ' "$MCT/check_same_A_vs_B_off.txt" | awk '{print $2}')" "check_same_A_vs_B_off.txt Test line"
def McValues    "$(grep -m1 -o -E 'text rows: [0-9]+ values compared' "$MCT/check_same_A_vs_B_off.txt" | awk '{print $3}')" "check_same_A_vs_B_off.txt text rows"
def McDiffEnt   "$(grep -m1 -o -E 'traces [0-9]+ differ' "$MCT/check_same_A_vs_C_default.txt" | awk '{print $2}')" "check_same_A_vs_C_default.txt Test traces differ"
def McPass      "$(grep -c '^PASS' "$MCT/check_C_default_devset_default.txt")"             "check_C_default_devset_default.txt PASS lines"
grep -q 'RESULT: ALL PASS' "$MCT/check_C_default_devset_default.txt" && grep -q 'RESULT: ALL PASS' "$MCT/check_same_A_vs_B_off.txt" || { echo "make_numbers: a model-copy check is not ALL PASS"; exit 1; }
# calibration coverage + cookie scan state
def CcRun       "$(grep -m1 'nights_runnable.txt' "$CCV" | awk '{print $2}')"               "CalibrationCoverage/README.txt nights_runnable"
def CcAll       "$(grep -E '^  nights_mergeddata|^  nights_runnable' "$CCV" | awk '{s+=$2} END{print s}')" "CalibrationCoverage/README.txt nights with Merged_ files (4 lists)"
def CkDone      "$(ls "$CKS" | grep -vc tmp)"                                               "cookie/scan_full/nights finished"
def CkOpen      "$(ls "$CKS" | grep -c tmp)"                                                "cookie/scan_full/nights *.tmp (unfinished)"

# ---- DECISIONS.md lines (\dec{n}) ----
for n in $(seq 40 130); do l=$(grep -n -m1 -E "^$n\. " "$DEC" | cut -d: -f1)
  [ -n "$l" ] && printf '\\expandafter\\def\\csname DecL%s\\endcsname{%s}%% DECISIONS.md\n' "$n" "$l" >> "$TMP"; done

if [ "$NBAD" -gt 0 ]; then rm -f "$TMP"; echo "make_numbers: $NBAD missing - nothing written"; exit 1; fi
{ echo "% figures/fc_numbers.tex - written by make_numbers.sh $(date '+%Y-%m-%d %H:%M:%S'); do not edit"; cat "$TMP"; } > "$OUT"; rm -f "$TMP"
echo "make_numbers: wrote $OUT ($(grep -c '^\\def' "$OUT") macros)"
MD=$(grep -o 'ModelMD{[0-9a-f]*' "$OUT" | cut -d'{' -f2); NOW=$(grep -o 'ModelMDnow{[0-9a-f]*' "$OUT" | cut -d'{' -f2)
[ "$MD" = "$NOW" ] || echo "make_numbers: WARNING the run used CrosstalkRemoval.h $MD, the file is now $NOW - line numbers are today's"

# ---- generated tables (figures/tab_*.tex), from decision_numbers.txt ----
# K and the delay's grid-end share vs the brightest primary (pages 6, 9)
{ echo "% figures/tab_kbright.tex - make_numbers.sh $(date '+%Y-%m-%d %H:%M'), from $DN (page 6, page 9 lines)"
  for b in 240-300 300-400 400-500 500-700 700-1000 1000-1500 1500-2000 2000-3000 3000-4100; do
    t=$(grep -F -m1 "page 6 K_S trigger SIAB all $b ADC" "$DN"); o=$(grep -F -m1 "page 6 K_S the other SIABs all $b ADC" "$DN")
    q=$(grep -F -m1 "page 6 K_Q $b ADC" "$DN"); e=$(grep -F -m1 "page 9 dS edge vs brightest primary $b ADC" "$DN")
    [ -n "$t" ] && [ -n "$o" ] && [ -n "$q" ] && [ -n "$e" ] || { echo "make_numbers: table K row $b missing" >&2; exit 1; }
    med(){ echo "$1" | awk '{for(i=1;i<NF;i++){ if($i=="n") n=$(i+1); if($i=="median") m=$(i+1)} printf "%.2f & %d", m, n}'; }
    ed=$(echo "$e" | awk '{printf "%.0f & %d", 100*$10/$12, $12}')
    echo "$(echo $b | sed 's/-/--/') & $(med "$t") & $(med "$o") & $(med "$q") & $ed \\\\"; done; echo "\\bottomrule"; } > "$WD/figures/tab_kbright.tex" || exit 1
# rms per class (pages 2, 3)
{ echo "% figures/tab_rms.tex - make_numbers.sh $(date '+%Y-%m-%d %H:%M'), from $DN (page 2/3 class lines)"
  for c in 0 1 2 3; do l=$(grep -E -m1 "^class $c: SIAB" "$DN"); [ -n "$l" ] || { echo "make_numbers: rms row $c missing" >&2; exit 1; }
    echo "$l" | awk -v c=$c '{printf "%d & %d & %.0f & %.0f & %.0f & %.2f & %d & %.0f & %.0f & %.0f & %.2f \\\\\n", c, $4, $5, $7, $9, $11, $16, $17, $19, $21, $23}'; done
  echo "\\bottomrule"; } > "$WD/figures/tab_rms.tex" || exit 1
# run-time estimates, 44.0 V only (rows from ~/crosstalkremoval/runtime_chart/make_runtime44.py)
{ cat <<'TABHEAD'
% figures/tab_runtime44.tex - make_numbers.sh: the whole tabular (header here, rows from ~/crosstalkremoval/runtime_chart/tab_runtime44.tex),
% so latexdiff sees one \input line and never marks inside \cmidrule
\begin{tabular}{lrrrrrr}
\toprule
 & \multicolumn{3}{c}{44.0\,V data} & \multicolumn{3}{c}{Run time (hours)} \\
\cmidrule(lr){2-4}\cmidrule(lr){5-7}
Data set & Nights & Files & GB & OSPool & Phoenix inferno & Phoenix embers \\
\midrule
TABHEAD
  grep -v '^%' "$XT/runtime_chart/tab_runtime44.tex" && printf '%s\n' '\bottomrule' '\end{tabular}'; } > "$WD/figures/tab_runtime44.tex" || { echo "make_numbers: no runtime_chart/tab_runtime44.tex" >&2; exit 1; }
echo "make_numbers: wrote figures/tab_kbright.tex, figures/tab_rms.tex, figures/tab_runtime44.tex"
