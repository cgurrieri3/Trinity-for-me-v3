#!/bin/bash
# Rebuilds MultiSourceCrosstalk.pdf: the write-up of the multi-source crosstalk correction as it ran on Friday
# 2026-11-06 for the events with 2, 3, 4 and 5 sources (folders ../pages/primary2 ... primary5).
#
# Usage:
#   ./make_writeup.sh             steps 1-6
#   ./make_writeup.sh --pdf-only  only LaTeX (figures/ must already be complete)
#   ./make_writeup.sh --numbers   steps 1, 2, 5, 6 (keeps the example re-run and the regression re-run of the last full build)
#
# Steps:
#  1. build/: copies of the code that RAN on Friday (kept by the drivers in ../pages/work/ and ../scan_all/build/) with the
#     directory layout their #includes expect; md5 of every copy -> build/md5.txt. Nothing outside Writeup/ is changed.
#  2. figures/srclines.tex: the line numbers the note cites, found by grep in those copies (not typed).
#  3. The example events (for N = 2..5 the first event whose secondaries are all real, ../pages/primaryN/index.txt column 23
#     = 0) re-run with the Friday code and VERBOSE = 1 -> logs/example_events.log (the round-by-round K), build/example_out/.
#  3b. Mode A (2026-11-09, Appendix A + the mode diagram): the same example events re-run with the Friday code and XKFIT = 0
#     -> logs/example_events_modeA.log; ModeDiagram.C recomputes both modes and draws the diagram panels (figures/modes_*.pdf,
#     figures/modes_numbers.tex, figures/tab_modes.tex); its lines must equal both logs -> figures/modes_check.tex.
#  4. The N-source regression (../regressNsource.C, Friday's run = ../regression/) re-run -> build/regression/.
#  5. MakeWriteupFigures.C (ROOT): every number of the note -> figures/numbers.tex, tables figures/tab_*.tex, plots
#     figures/fig_*.pdf, from ../scan_all, ../pages/primaryN, ../regression and steps 3-4. The example PNGs are copied from
#     ../pages/primaryN/event_*/.
#  6. latexmk -pdf MultiSourceCrosstalk.tex, then ModeDiagram_standalone.tex -> ModeDiagram.pdf + ModeDiagram.png (the diagram alone).
# 2026-11-10 (Part II, step 5 of plan shimmying-beaming-squirrel; everything in ADC): 1b copies the code that ran on 9 November
#  (../pages_v4/work/) to build/code_v4; 2b writes figures/srclines_v4.tex; 3b's mode check accepts the Friday PE log x 24.1
#  (cmp_adc.sh) since ModeDiagram.C prints ADC; 3c re-runs the example events with the 9 Nov code and MP_XSHIFT=0 MP_QUADK=0
#  (= the Friday method, DECISIONS 47) for ADC example pages (checked against Friday x 24.1); 5 also runs MakeStep5Figures.C and
#  copies ../errorstudy/{numbers_error.tex,tab_error.tex,ErrorStudy.pdf} and ../noise/NoiseProfiles.pdf into figures/.
#  The error study itself is NOT re-run here: ../errorstudy/run_dump.sh, check_dump.sh, run_errorstudy.sh.
# 2026-11-13 (your request: a 4th camera panel, the camera AFTER the correction with the sources NOT masked; DECISIONS 74): 1c copies the CURRENT code
#  (../applytemplatesNsource.C, ../fitNsource.h) to build/code_now, and 3c draws the example pages with it instead of build/code_v4
#  (switches still MP_XSHIFT=0 MP_QUADK=0 = the Friday method; same check against Friday x 24.1). So the example camera pages have
#  the after-with-sources panel and the before / after source boxes of decision 61. 2b cites the new panel's lines in build/code_now.
# Containers: ROOT = DataAnalysis/containers/rootandexact.sif (on /projects: needs a Kerberos ticket, klist / kinit);
#             LaTeX = $XT_LATEX_SIF (LATEX_CONTAINER overrides).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
set -e
WD=$(cd "$(dirname "$0")" && pwd); MP=$(dirname "$WD"); XR=$(dirname "$MP")
CONTAINER=${CONTAINER:-$XT_SIF}
LATEX_CONTAINER=${LATEX_CONTAINER:-$XT_LATEX_SIF}
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so")'
B=$WD/build; L=$WD/logs; F=$WD/figures
mkdir -p "$B" "$L" "$F"

if [ "${1:-}" != "--pdf-only" ]; then
# ---- 1. the Friday code ----
echo "== 1. copying the code that ran on 2026-11-06"
rm -rf "$B/code" "$B/twoprimary" "$B/library"; mkdir -p "$B/code" "$B/twoprimary" "$B/library"
cp "$MP/pages/work/applytemplatesNsource.C" "$MP/pages/work/fitNsource.h" "$MP/pages/work/run_pages.sh" "$B/code/"
cp "$MP/scan_all/build/scanNsource.C" "$B/code/scanNsource.C"
cp "$MP/scan_all/build/fitNsource.h" "$B/code/fitNsource_scan.h"
cp "$MP/pages/work/fit2primary.h" "$B/twoprimary/fit2primary.h"
cp "$XR/library/CrosstalkTemplates.h" "$B/library/CrosstalkTemplates.h"
( cd "$B" && md5sum code/* twoprimary/fit2primary.h library/CrosstalkTemplates.h "$XR/library/CrosstalkTemplates_v1.root" \
    "$XR/trinity_crosstalk_implementation-2.pdf" "$MP/pages/work/applytemplatesNsource.C" "$MP/applytemplatesNsource.C" > md5.txt )
sed 's/^/     /' "$B/md5.txt"
# 1b (2026-11-10): the code that ran on 9 November (pages_v4) + the step-5 tools
rm -rf "$B/code_v4"; mkdir -p "$B/code_v4"
cp "$MP/pages_v4/work/applytemplatesNsource.C" "$MP/pages_v4/work/fitNsource.h" "$MP/pages_v4/work/run_pages.sh" "$B/code_v4/"
( cd "$B" && md5sum code_v4/* "$MP/pages_v4/work/fit2primary.h" "$MP/errorstudy/dumpNsource.C" "$MP/errorstudy/ErrorStudy.C" "$MP/noise/noiseprofile.C" "$WD/MakeStep5Figures.C" > md5_v4.txt )
sed 's/^/     /' "$B/md5_v4.txt"
# 1c (2026-11-13): the current code, used only to draw the example pages (3c) and for the after-with-sources panel's line numbers (2b)
rm -rf "$B/code_now"; mkdir -p "$B/code_now"
cp "$MP/applytemplatesNsource.C" "$MP/fitNsource.h" "$B/code_now/"
( cd "$B" && md5sum code_now/* > md5_now.txt ); sed 's/^/     /' "$B/md5_now.txt"

# ---- 2. line numbers ----
echo "== 2. source line numbers -> figures/srclines.tex"
first(){ grep -n -m1 -F -- "$2" "$1" | cut -d: -f1; }                         # first line containing a fixed string
range(){ local s e; s=$(first "$1" "$2"); [ -n "$s" ] || { echo "srclines: '$2' not in $1" >&2; exit 1; }
         e=$(awk -v s="$s" -v p="$3" 'NR >= s && index($0, p) { print NR; exit }' "$1"); [ -n "$e" ] || { echo "srclines: end '$3' not in $1" >&2; exit 1; }
         echo "$s-$e"; }
one(){ local s; s=$(first "$1" "$2"); [ -n "$s" ] || { echo "srclines: '$2' not in $1" >&2; exit 1; }; echo "$s"; }
A=$B/code/applytemplatesNsource.C; N=$B/code/fitNsource.h; T=$B/twoprimary/fit2primary.h; X=$B/library/CrosstalkTemplates.h; S=$B/code/scanNsource.C
{
echo "% Written by make_writeup.sh -- do not edit. Line numbers in the copies of the code that ran on 2026-11-06 (build/)."
echo "\\def\\SrcApplyHeader{$(range $A '//  applytemplatesNsource.C' 'Usage: ./run_applyNsource.sh')}"
echo "\\def\\SrcApplyConsts{$(range $A 'const double kResFirst = -50' 'const int    kMinKPixels')}"
echo "\\def\\SrcApplyPed{$(range $A '// ---- 1. pedestals ----' 'auto yB = ')}"
echo "\\def\\SrcApplyFind{$(one $A 'fitN::Found S = fitN::FindSources')}"
echo "\\def\\SrcApplyClasses{$(range $A 'std::vector<int> cls(NPIX, kOther)' 'receivers.insert(receivers.end(), quad.begin()')}"
echo "\\def\\SrcApplyInit{$(one $A 'std::vector<fitN::Src> init; for(int p : S.sources)')}"
echo "\\def\\SrcApplyPredict{$(range $A 'auto Predict = [&](const fitN::Result& F)' 'tref = 1e300;')}"
echo "\\def\\SrcApplyK{$(range $A 'auto Kof = [&](const std::vector<int>& set)' 'k.Kerr = k.sigAvg')}"
echo "\\def\\SrcApplyKmin{$(one $A 'if(k.nAvg < kMinKPixels) return k;')}"
echo "\\def\\SrcApplyLoop{$(range $A 'fitN::Result F = fitN::FitSources(lib, raw, init, true, 1.0, 0)' 'xk = K.K; F = fitN::FitSources')}"
echo "\\def\\SrcApplySig{$(range $A 'void applytemplatesNsource(const char* fileList' 'int XKFIT = 1')}"
echo "\\def\\SrcApplyConv{$(one $A 'bool conv = Ns == 1 || !XKFIT')}"
echo "\\def\\SrcApplyRound{$(one $A 'if(XKFIT && Ns >= 2){ double xk = 1;')}"
echo "\\def\\SrcApplyScMates{$(one $A 'if(applyK) for(int c : mates) sc[c] = K.K;')}"
echo "\\def\\SrcApplyScSrc{$(one $A 'for(int p : S.sources) sc[p] = F.xscale;')}"
echo "\\def\\SrcXscale{$(one $N 'xs = the cross-term factor (mode B')}"
echo "\\def\\SrcApplyKQ{$(one $A 'const KRes KQ = Kof(quad);')}"
echo "\\def\\SrcApplyCorr{$(range $A 'std::vector<double> sc(NPIX, 1.0);' 'pedc[c] = s/100; }')}"
echo "\\def\\SrcApplyRms{$(range $A 'std::vector<double> rmsB(NPIX, NAN)' 'camB[c] = mb/ADCPE; camA[c] = ma/ADCPE; }')}"
echo "\\def\\SrcApplyPeAfter{$(range $A 'std::vector<double> peAfter(Ns, NAN)' 'int nXO = 0;')}"
echo "\\def\\SrcApplySummary{$(range $A '// ---- files ----' 'sumLines[odir.Data()].push_back')}"
echo "\\def\\SrcFindSources{$(range $N 'inline Found FindSources' 'return F; }')}"
echo "\\def\\SrcFindPE{$(one $N 'pe[c] = (ped[c] - *std::min_element')}"
echo "\\def\\SrcFindConnect{$(range $N 'std::vector<int> cluster = {prim}' 'std::sort(sec.begin()')}"
echo "\\def\\SrcMakeSrc{$(range $N 'inline Src MakeSrc' 'q.k0 = kmin; return q; }')}"
echo "\\def\\SrcCaseFor{$(one $N 'inline int CaseFor')}"
echo "\\def\\SrcCross{$(range $N 'inline double Cross(xtalk::Library& lib' 'return Linear(cs) ? s.A*v : v; }')}"
echo "\\def\\SrcFitSources{$(range $N 'inline Result FitSources' 'return F; }')}"
echo "\\def\\SrcFitStart{$(range $N 'for(int i = 0; i < N; i++){ Src& q = F.s[i];' 'q.thalf = q.thalf1; q.caseM = q.caseQ')}"
echo "\\def\\SrcBuildX{$(range $N 'auto BuildX = ' 'x.lin = !F.s[j].sat')}"
echo "\\def\\SrcSolveAmps{$(range $N 'auto SolveAmps = ' 'double ch = dd; for(int r = 0; r < nu; r++)')}"
echo "\\def\\SrcScanOne{$(range $N 'auto Scan1 = ' 'SetAmps(a); BuildX(); return ch; };')}"
echo "\\def\\SrcScanTwo{$(range $N 'auto Scan2 = ' 'F.s[i].t = ta; F.s[j].t = tb; SetAmps(a); BuildX(); return ch; };')}"
echo "\\def\\SrcSweeps{$(range $N 'for(int sw = 1; sw <= maxSweeps; sw++)' 'F.caseFlip = true; F.converged = true; break; } }')}"
echo "\\def\\SrcSatUpdate{$(range $N 'if(q.sat){ if(!XTERMS) continue;' 'q.thalf = th; BuildX(); }')}"
echo "\\def\\SrcChi{$(range $N 'F.chi2 = F.chi2single = F.chi2w' 'F.ndf += (fit2p::kFitLast')}"
echo "\\def\\SrcFlags{$(range $N 'std::string Flags() const' 'return f.empty() ? std::string')}"
echo "\\def\\SrcTwoConsts{$(range $T 'const int    kPixels = 256' 'const double kSatTolNs')}"
echo "\\def\\SrcSatEdge{$(range $T 'inline bool SatEdge' 'return true;')}"
echo "\\def\\SrcRow{$(range $T 'inline const std::vector<float>* Row(' 'return &sc->T[i];')}"
echo "\\def\\SrcLibCases{$(range $X '//    0 kMatesLow' 'Grid: 2120 bins')}"
echo "\\def\\SrcLibSplit{$(one $X 'const double kSplitADC = 1500')}"
echo "\\def\\SrcLibInterp{$(one $X 'template <class V> inline double Interp')}"
echo "\\def\\SrcLibCaseFns{$(range $X 'static int UnsatCase' 'static bool LinearCase')}"
echo "\\def\\SrcLibPredict{$(range $X 'double Predict(int source' 'return LinearCase(cs) ? A_ADC*v : v; }')}"
echo "\\def\\SrcLibFitPrimary{$(range $X 'template <class Y> inline void FitPrimary' 'for(int n = k0 - 4; n <= k0 + 6; n++)')}"
echo "\\def\\SrcScanHeader{$(range $S '//    a  primary = the brightest pixel' 'whether it was stored, so the rates are known')}"
echo "\\def\\SrcScanSelect{$(range $S 'int prim = -1; for(int c = 0; c < kPixels; c++) if(ok[c] && rms[c] >= kFlatADC' 'if(nLow >= kFlatMin)')}"
echo "\\def\\SrcScanCaps{$(range $S 'const int    capOf[8]' 'auto capsFull = ')}"
echo "\\def\\SrcScanStore{$(range $S 'if(failed.empty()){ nPass++; passN[bin]++;' 'fout.cd(); tout.Fill(); } }')}"
echo "\\def\\SrcScanStop{$(one $S 'if(capsFull()) break;')}"
echo "% decision records and notes (line of the first match; these files are logs, not code)"
echo "\\def\\DocRule{$(range $MP/CHECKLIST.md 'Your decisions (2026-11-06):' 'the sources'"'"' joint fit uses MODE B')}"
echo "\\def\\DocSteps{$(one $MP/CHECKLIST.md '## Steps (each waits for your go)')}"
echo "\\def\\DocDecKapply{$(one $MP/DECISIONS.md '11. **K is applied only')}"
echo "\\def\\DocDecQuadK{$(one $MP/DECISIONS.md '12. **Quadrant K = DIAGNOSTIC ONLY')}"
echo "\\def\\DocDecXO{$(one $MP/DECISIONS.md '13. **Crosstalk-only secondaries')}"
echo "\\def\\DocDecConv{$(one $MP/DECISIONS.md '19. **Source-fit convergence')}"
echo "\\def\\DocDecCorr{$(one $MP/DECISIONS.md 'Correction 2026-11-08')}"
echo "\\def\\DocDecNoK{$(one $MP/DECISIONS.md '31. **Full-scan real-source folders')}"
echo "\\def\\DocDecQuadPage{$(one $MP/DECISIONS.md '32. **Why it was missing')}"
echo "\\def\\DocDecLines{$(one $MP/DECISIONS.md '33. **Thinner trace lines')}"
echo "\\def\\DocDecPdfLines{$(one $MP/DECISIONS.md '34. **PDF line widths')}"
echo "\\def\\DocDecDash{$(one $MP/DECISIONS.md '35. **Closer dashes')}"
echo "\\def\\DocDecAfterFit{$(one $MP/DECISIONS.md '36. **"After" curve')}"
echo "\\def\\DocSplitModel{$(one $XR/CHECKLIST.md 'Models (your decision 2026-11-03)')}"
echo "\\def\\DocSplitEvidence{$(range $XR/CHECKLIST.md 'P156 vs P157 split at 1500 ADC' 'Normalised overlays split at 1500 ADC')}"
echo "\\def\\DocOtherPix{$(one $XR/CHECKLIST.md 'the other 192 |k| <= 0.007')}"
echo "\\def\\DocChiOnly{$(one $XR/twoprimary/CHECKLIST.md 'Your choices (2026-11-06): chi2 on the two primary traces only')}"
echo "\\def\\DocRinging{$(one $XR/twoprimary/CHECKLIST.md 'REJECTED by you')}"
echo "\\def\\DocKsum{$(range $XR/twoprimary/CHECKLIST.md '**SIAB-sum attenuation K_sum**' 'K_late = the')}"
echo "\\def\\DocModeAB{$(one $XR/twoprimary/CHECKLIST.md '"Show both" (your choice)')}"
echo "\\def\\DocModeCompare{$(one $XR/twoprimary/CHECKLIST.md '**Mode A vs mode B side by side**')}"
echo "\\def\\DocModeB{$(one $XR/twoprimary/CHECKLIST.md 'Your choice 2026-11-06: MODE B')}"
echo "\\def\\DocAccessCases{$(range $XR/library/ACCESS.md '## The seven cases' '3–6 `sat_run1..4`')}"
echo "\\def\\DocAccessFit{$(range $XR/library/ACCESS.md '**A and t0 (unsaturated source).**' '(`buildtemplates_sat.C`)')}"
echo "\\def\\DocAccessConv{$(range $XR/library/ACCESS.md '- **Signal polarity.**' 'Only receivers are corrected')}"
} > "$F/srclines.tex"
echo "     $(grep -c '\\def' "$F/srclines.tex") line references"
# 2b (2026-11-10): Part II line numbers (the 9 Nov code, the step-5 tools, the decision log and run logs)
V=$B/code_v4/applytemplatesNsource.C; VN=$B/code_v4/fitNsource.h; ES=$MP/errorstudy
{
echo "% Written by make_writeup.sh -- do not edit. Part II: line numbers in build/code_v4 (= ../pages_v4/work, 9 Nov) and the step-5 tools."
echo "\\def\\VSrcSwitch{$(range $V 'const int XSHIFT = gSystem->Getenv("MP_XSHIFT")' 'const int QUADK  = gSystem->Getenv("MP_QUADK")')}"
echo "\\def\\VSrcPed{$(range $V '// ---- 1. pedestals ----' 'auto yB = ')}"
echo "\\def\\VSrcZat{$(one $V 'auto zAt = [&]')}"
echo "\\def\\VSrcSigAvg{$(one $V 'k.sigAvg = sqrt(var)/k.nAvg;')}"
echo "\\def\\VSrcDscan{$(range $V 'if(NEWMODE){ k.avgZ0 = k.avgZ;' 'k.d = XSHIFT ? k.dBest : 0;')}"
echo "\\def\\VSrcCont{$(range $V 'auto ContScan = [&]' 'k.contD.push_back(dd)')}"
echo "\\def\\VSrcLoop{$(range $V 'fitN::Result F = fitN::FitSources(lib, raw, init, true, 1.0, 0)' 'xk = K.K; dk = K.d; F = fitN::FitSources')}"
echo "\\def\\VSrcKQ{$(one $V 'KRes KQ = Kof(quad);')}"
echo "\\def\\VSrcCorr{$(range $V 'std::vector<double> sc(NPIX, 1.0); std::vector<int> dc(NPIX, 0);' 'pedc[c] = s/100; }')}"
echo "\\def\\VSrcRms{$(range $V 'std::vector<double> rmsB(NPIX, NAN)' 'camA[c] = ma; }')}"
echo "\\def\\VSrcCross{$(range $VN 'inline double Cross(xtalk::Library& lib' 'return Linear(cs) ? s.A*v : v; }')}"
echo "\\def\\VSrcDump{$(one $ES/dumpNsource.C 'if(tDump){ snprintf(dLab')}"
echo "\\def\\VSrcTrDelta{$(one $ES/ErrorStudy.C 'auto trDelta = [&]')}"
echo "\\def\\VSrcCommon{$(one $ES/ErrorStudy.C 'if(pv.second.cls == "SIAB" && jt->second.cls == "SIAB")')}"
echo "\\def\\VSrcRhoNoise{$(one $WD/MakeStep5Figures.C 'auto rhoNoise = [&]')}"
echo "\\def\\DocDecShiftYour{$(one $MP/DECISIONS.md '45. **Your choices:**')}"
echo "\\def\\DocDecShiftMine{$(one $MP/DECISIONS.md '46. **My choices:**')}"
echo "\\def\\DocDecShiftReg{$(one $MP/DECISIONS.md '47. **Regression')}"
echo "\\def\\DocDecShiftOK{$(one $MP/DECISIONS.md '49. **Step 1 approved')}"
echo "\\def\\DocDecShiftEx{$(one $MP/DECISIONS.md '48. **6 examples')}"
echo "\\def\\DocDecADC{$(one $MP/DECISIONS.md '50. **Your rules')}"
echo "\\def\\DocDecADCcheck{$(one $MP/DECISIONS.md '52. **Checks')}"
echo "\\def\\DocDecNoDrop{$(one $MP/DECISIONS.md '54. **Your rule')}"
echo "\\def\\DocDecStepFive{$(one $MP/DECISIONS.md '55. **Your two open questions')}"
echo "\\def\\DocDecErrMethod{$(one $MP/DECISIONS.md '56. **Error-study method')}"
echo "\\def\\DocDecWriteup{$(one $MP/DECISIONS.md '58. **Write-up:**')}"
echo "\\def\\DocDecChoices{$(one $MP/DECISIONS.md '60. **Your choices (2026-11-10')}"
echo "\\def\\LogVfour{$(one $MP/logs/batch_v3_report.txt 'identical to pages_v3')}"
echo "\\def\\LogNoConvNew{$(one $MP/logs/batch_v3_report.txt 'NEW in v3:')}"
# 2026-11-10 (readable rewrite; the front-page change list cites these)
echo "\\def\\DocDecModes{$(one $MP/DECISIONS.md '37. **Where:**')}"
echo "\\def\\DocDecRise{$(one $MP/DECISIONS.md '41. **Events (my choice):**')}"
echo "\\def\\DocDecIterTry{$(one $MP/DECISIONS.md '42. **Your choices:** start with M = 4')}"
echo "\\def\\DocDecNonConv{$(one $MP/DECISIONS.md '59. **Non-convergence after the shift')}"
echo "\\def\\DocDecSrcLabels{$(one $MP/DECISIONS.md '61. **Source boxes on the camera pages')}"
echo "\\def\\DocAccessPixels{$(one $XR/library/ACCESS.md '- **Pixels.** Source = the pixel with the big pulse')}"
# 2026-11-13: the after-with-sources panel (build/code_now = ../applytemplatesNsource.C) and its decision
NW=$B/code_now/applytemplatesNsource.C
echo "\\def\\NSrcRawPanel{$(range $NW '// 4th panel (2026-11-13' 'topAll = std::max(ADCPE, ceil(topAll));')}"
echo "\\def\\NSrcRawDraw{$(range $NW 'DrawCamera(&p0, h0,' 'Row(&r0, true, allLo, allHi,')}"
echo "\\def\\DocDecRawPanel{$(one $MP/DECISIONS.md '74. **Raw-event panel')}"
} > "$F/srclines_v4.tex"
echo "     $(grep -c '\\def' "$F/srclines_v4.tex") Part II line references"

if [ "${1:-}" != "--numbers" ]; then
# ---- 3. example events, Friday code, verbose ----
echo "== 3. example events (first all-real event per N = 2..5) re-run with the Friday code"
: > "$B/example_events.txt"; : > "$B/example_labels.txt"
for n in 2 3 4 5; do   # index.txt: column 2 label, 3 night, 4 file, 5 entry, 23 crosstalk-only secondaries
  row=$(awk '!/^#/ && $23 == 0 {print $2, $3, $4, $5; exit}' "$MP/pages/primary$n/index.txt")
  echo "$n ${row%% *}" >> "$B/example_labels.txt"; echo "${row#* }" >> "$B/example_events.txt"
done
awk '{print "'"$MP"'/scan_all/nights/"$1"/sources.root"}' "$B/example_events.txt" | sort -u > "$B/example_files.txt"
rm -rf "$B/example_out"; mkdir -p "$B/example_out/aclic"
( cd "$B/code" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" \
    -e "gSystem->SetBuildDir(\"$B/example_out/aclic\", kTRUE)" \
    -e ".x applytemplatesNsource.C+(\"$B/example_files.txt\",\"$B/example_events.txt\",\"$B/example_out/primary%d\",0,1,\"$XR/library/CrosstalkTemplates_v1.root\",1,0,0,\"\")" ) \
    2>&1 | grep -v "^Info in <TUnixSystem::ACLiC>" > "$L/example_events.log"
grep -c "^==== " "$L/example_events.log" | sed 's/^/     events in the log: /'

# ---- 3b. mode A (XKFIT = 0) with the Friday code, ModeDiagram.C, check ----
echo "== 3b. example events in mode A (XKFIT 0), ModeDiagram.C (both modes + diagram panels), check against both logs"
rm -rf "$B/example_out_modeA"; mkdir -p "$B/example_out_modeA/aclic"
( cd "$B/code" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" \
    -e "gSystem->SetBuildDir(\"$B/example_out_modeA/aclic\", kTRUE)" \
    -e ".x applytemplatesNsource.C+(\"$B/example_files.txt\",\"$B/example_events.txt\",\"$B/example_out_modeA/primary%d\",0,1,\"$XR/library/CrosstalkTemplates_v1.root\",0,0,0,\"\")" ) \
    2>&1 | grep -v "^Info in <TUnixSystem::ACLiC>" > "$L/example_events_modeA.log"
mkdir -p "$B/modes/aclic"
( cd "$WD" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" -e "gSystem->SetBuildDir(\"$B/modes/aclic\", kTRUE)" \
    -e ".x ModeDiagram.C+(\"build/example_events.txt\",\"build/example_labels.txt\")" 2>&1 \
    | grep -v "Info in <TCanvas::Print>\|^Info in <TUnixSystem::ACLiC>" ) > "$L/ModeDiagram.log"
grep -q "^== Wrote figures/modes_" "$L/ModeDiagram.log" || { echo "ModeDiagram.C failed, see $L/ModeDiagram.log"; exit 1; }
pat='^  (round |converged|NOT converged|primary  |secondary|rms -50)'
{ echo "% Written by make_writeup.sh -- do not edit. ModeDiagram.C's lines vs the Friday code's VERBOSE logs."
  for m in A B; do log=$L/example_events.log; [ $m = A ] && log=$L/example_events_modeA.log
    n=$(wc -l < "$B/modes/mode${m}_lines.txt")
    grep -E "$pat" "$log" > "$B/modes/log${m}_lines.txt"
    if diff "$B/modes/log${m}_lines.txt" "$B/modes/mode${m}_lines.txt" > "$B/modes/diff_$m.txt"; then echo "\\def\\MdCheck$m{identical ($n lines)}"
    elif "$MP/cmp_adc.sh" "$B/modes/log${m}_lines.txt" "$B/modes/mode${m}_lines.txt" > "$B/modes/cmp_$m.txt" 2>&1; grep -q 'TEXT 0 MISMATCH 0 LINEDIFF 0' "$B/modes/cmp_$m.txt"; then
      echo "\\def\\MdCheck$m{the same values ($n lines; the Friday log \$\\times 24.1\$ within the print rounding, \\texttt{cmp\\_adc.sh})}"
    else echo "\\def\\MdCheck$m{DIFFERENT (see build/modes/diff\\_$m.txt)}"; echo "     WARNING mode $m: ModeDiagram.C differs from the log" >&2; fi; done
} > "$F/modes_check.tex"
sed -n 's/^\\def\\MdCheck\(.\){\(.*\)}$/     mode \1: \2/p' "$F/modes_check.tex"

# ---- 3c. (2026-11-10) the example events' pages in ADC: MP_XSHIFT=0 MP_QUADK=0 (= the Friday method) ----
#      2026-11-13: drawn with the current code (build/code_now: after-with-sources panel, decision-61 boxes) instead of build/code_v4
echo "== 3c. example pages in ADC (current code with both switches off = the Friday method)"
rm -rf "$B/example_out_adc"; mkdir -p "$B/example_out_adc/aclic"
( cd "$B/code_now" && MP_XSHIFT=0 MP_QUADK=0 apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" \
    -e "gSystem->SetBuildDir(\"$B/example_out_adc/aclic\", kTRUE)" \
    -e ".x applytemplatesNsource.C+(\"$B/example_files.txt\",\"$B/example_events.txt\",\"$B/example_out_adc/primary%d\",1,0,\"$XR/library/CrosstalkTemplates_v1.root\",1,0,0,\"\")" ) \
    2>&1 | grep -v "^Info in <TUnixSystem::ACLiC>\|Info in <TCanvas::Print>" > "$L/example_events_adc.log"
: > "$B/example_adc_check.txt"
while read n lab; do "$MP/cmp_adc.sh" "$MP/pages/primary$n/event_$lab/summary.txt" "$B/example_out_adc/primary$n/event_$lab/summary.txt" >> "$B/example_adc_check.txt" 2>&1 || true; done < "$B/example_labels.txt"
echo "     $(grep -c ': 1 files, 0 with MISMATCH/LINEDIFF/MIXED/LINECOUNT/MISSING' "$B/example_adc_check.txt") of $(wc -l < "$B/example_labels.txt") example summaries = Friday x 24.1, only the date differs (build/example_adc_check.txt)"
{ echo "% Written by make_writeup.sh -- do not edit. 3c: example summaries drawn with build/code_now == Friday x 24.1 (cmp_adc.sh)."
  echo "\\def\\ExAdcSame{$(grep -c ': 1 files, 0 with MISMATCH/LINEDIFF/MIXED/LINECOUNT/MISSING' "$B/example_adc_check.txt" || true)}"
  echo "\\def\\ExAdcAll{$(wc -l < "$B/example_labels.txt")}"; } > "$F/example_adc_check.tex"

# ---- 4. regression re-run ----
echo "== 4. N-source regression re-run (about 70 s)"
rm -rf "$B/regression"; mkdir -p "$B/regression/aclic"
( cd "$MP" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" \
    -e "gSystem->SetBuildDir(\"$B/regression/aclic\", kTRUE)" \
    -e ".x regressNsource.C+(\"$B/regression\",\"P116_P117_pool_satok,P252_P253_pool_satok,P45_P46_pool_satok,P196_P197_pool_satok,P12_P13_pool_satok\",\"../library/CrosstalkTemplates_v1.root\",20)" ) \
    > "$L/regression_rerun.log" 2>&1
grep -h "^R1\|^R2 xs 1.0, category 1" "$B/regression/regression.txt" | sed 's/^/     /'

else echo "== 3-4 skipped (--numbers): using build/example_* and build/regression from the last full build"; fi

# ---- 5. numbers, tables, plots, example pictures ----
echo "== 5. MakeWriteupFigures.C"
while read n lab; do
  for p in camera_before_after fit ksum_explained quadrant; do
    src="$B/example_out_adc/primary$n/event_$lab/$p.png"; [ -f "$src" ] || src="$MP/pages/primary$n/event_$lab/$p.png"   # ADC pages (3c) if made
    [ -f "$src" ] && cp "$src" "$F/ex${n}_$p.png"
  done
done < "$B/example_labels.txt"
( cd "$WD" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q "MakeWriteupFigures.C+" 2>&1 \
    | grep -v "Info in <TCanvas::Print>\|Info in <TCanvas::SaveAs>\|^Info in <TUnixSystem::ACLiC>" ) | tee "$L/MakeWriteupFigures.log"
grep -q "^== Wrote figures/numbers.tex" "$L/MakeWriteupFigures.log" || { echo "MakeWriteupFigures.C failed"; exit 1; }
# Part II (2026-11-10): the error study's outputs (run by ../errorstudy/run_errorstudy.sh), the noise profiles' PDF, MakeStep5Figures.C
cp "$MP/errorstudy/numbers_error.tex" "$MP/errorstudy/tab_error.tex" "$MP/errorstudy/ErrorStudy.pdf" "$F/"; pdftocairo -r 150 -f 1 -l 1 -png -singlefile -x 370 -y 185 -W 1110 -H 935 "$MP/noise/NoiseProfiles.pdf" "$F/noise_map"   # page 1 map without its header (it quotes PE)
mkdir -p "$B/step5"
( cd "$WD" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e 'gSystem->SetBuildDir("build/step5", kTRUE)' -e '.x MakeStep5Figures.C+' 2>&1 \
    | grep -v "Info in <TCanvas::Print>\|Info in <TCanvas::SaveAs>\|^Info in <TUnixSystem::ACLiC>" ) | tee "$L/MakeStep5Figures.log"
grep -q "^== Wrote figures/numbers5.tex" "$L/MakeStep5Figures.log" || { echo "MakeStep5Figures.C failed"; exit 1; }
fi

# ---- 6. LaTeX ----
[ -f "$LATEX_CONTAINER" ] || { echo "No LaTeX container at $LATEX_CONTAINER (set LATEX_CONTAINER)"; exit 1; }
echo "== 6. LaTeX"
cd "$WD"
apptainer exec --bind "$WD" "$LATEX_CONTAINER" latexmk -pdf -interaction=nonstopmode -halt-on-error MultiSourceCrosstalk.tex > latex_build.log 2>&1 \
    || { echo "LaTeX failed, see $WD/latex_build.log and MultiSourceCrosstalk.log"; tail -25 latex_build.log; exit 1; }
grep -E "LaTeX Warning: (Reference|There were undefined|Citation)|Overfull" MultiSourceCrosstalk.log | head -20 || true
echo "== Wrote $WD/MultiSourceCrosstalk.pdf"
apptainer exec --bind "$WD" "$LATEX_CONTAINER" latexmk -pdf -interaction=nonstopmode -halt-on-error -jobname=ModeDiagram ModeDiagram_standalone.tex > latex_build_modes.log 2>&1 \
    || { echo "LaTeX (ModeDiagram) failed, see $WD/latex_build_modes.log"; tail -25 latex_build_modes.log; exit 1; }
apptainer exec --bind "$WD" "$LATEX_CONTAINER" pdfcrop --margins 10 ModeDiagram.pdf ModeDiagram_cropped.pdf > /dev/null && mv ModeDiagram_cropped.pdf ModeDiagram.pdf
pdftoppm -r 200 -png -singlefile ModeDiagram.pdf ModeDiagram
echo "== Wrote $WD/ModeDiagram.pdf and ModeDiagram.png (the mode A / mode B diagram alone)"
