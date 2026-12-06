#!/bin/bash
# make_numbers.sh (injection/Writeup, 2026-11-23): every number, code line and figure of InjectionTest.tex, read from the runs already made
# (../batch250 = 250 hosts on model 1201fe87, ../pilot20) and from the code; nothing is rerun and nothing is typed by hand.
#   figures/numbers_run.tex    run facts (hosts, times, checks, skipped, md5s) from ../batch250/{settings.txt,DONE,work/report.txt,skipped.txt}, ../lists
#   figures/numbers_lines.tex  \Ln... = line numbers of the code statements the note cites (grep -F of a fixed text; stops if one is missing)
#   figures/numbers_ex.tex     the example injection (Fig. 1) from ../batch250/injections.txt
#   figures/numbers_data.tex, tab_*.tex, *_<class>.pdf   MakeWriteupFigures.C (ROOT, rootandexact.sif)
#   figures/example_a.pdf, example_b.pdf   pages of ../batch250/Examples_M.pdf (gs: ROOT's A4 + CropBox + Rotate pages -> plain pages)
#   2026-11-24 (backup .bak20261124_pre415): the 41.5 V set ../batch415_250 (+ ../pilot415_20) too: its run facts and data numbers carry the
#   macro prefix Lv (\LvNRows ...), its tables/panels the suffix _415; tab_cmp.tex = median A_diff/A_true per class and bin, 44 V | 41.5 V;
#   tab_time_both.tex = both sets' time rows. g = 25 ADC per photoelectron for both (DECISIONS 116).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"; mkdir -p figures logs build
set -o pipefail
B=../batch250; X=../..; XR=$X/CrosstalkRemoval.h.bak20261117_pedrange     # = the model the batch ran (md5 checked below)
klist -s 2>/dev/null || { echo "make_numbers.sh: no valid Kerberos ticket (the container is on /projects) - kinit first"; exit 1; }
die(){ echo "make_numbers.sh: $*"; exit 1; }

# ---------- run facts ----------
# runfacts <batch dir> <macro prefix> <host list> <eligible list>: the batch's model and driver, times, checks, skips, hosts
runfacts(){ local B=$1 PF=$2 HL=$3 EL=$4
  local M_RUN M_BAK I_RUN I_NOW START END WALL WORKERS CPUH NFAIL NOK NERR NSKIP NSKIPNP NSKIPQ NSKIPM NSKIPP NHOSTS NELIG NNIGHTS SEED
  M_RUN=$(grep -o 'CrosstalkRemoval.h [0-9a-f]*' $B/settings.txt | head -1 | awk '{print $2}')
  M_BAK=$(md5sum $XR | cut -c1-8); [ "$M_RUN" = "$M_BAK" ] || die "model of $B $M_RUN != $XR ($M_BAK)"
  I_RUN=$(grep -o 'injectAllSignal.C [0-9a-f]*' $B/settings.txt | head -1 | awk '{print $2}'); I_NOW=$(md5sum ../injectAllSignal.C | cut -c1-8)
  [ "$I_RUN" = "$I_NOW" ] || die "injectAllSignal.C changed since $B ($I_RUN -> $I_NOW): its line numbers would not match"
  START=$(head -1 $B/settings.txt | cut -c1-19); END=$(date -r $B/DONE '+%F %T')
  WALL=$(( ( $(date -d "$END" +%s) - $(date -d "$START" +%s) ) / 60 ))
  WORKERS=$(grep -o 'WORKERS=[0-9]*' $B/settings.txt | head -1 | cut -d= -f2)
  CPUH=$(grep -o '([0-9.]* CPU-h)' $B/work/report.txt | tr -d '(' | awk '{print $1}')
  NFAIL=$(grep -o 'CHECK inject FAIL lines: [0-9]*' $B/work/report.txt | awk '{print $NF}'); NOK=$(grep -o 'CHECK inject ok lines: [0-9]*' $B/work/report.txt | awk '{print $NF}')
  NERR=$(grep -o 'error / warning lines: [0-9]*' $B/work/report.txt | awk '{print $NF}')
  NSKIP=$(grep -vc '^#' $B/skipped.txt); NSKIPNP=$(grep -c ' no_pixel_of_class$' $B/skipped.txt)
  NSKIPQ=$(awk '!/^#/ && $2=="Q"' $B/skipped.txt | wc -l); NSKIPM=$(awk '!/^#/ && $2=="M"' $B/skipped.txt | wc -l); NSKIPP=$(awk '!/^#/ && $2=="P"' $B/skipped.txt | wc -l)
  NHOSTS=$(grep -vc '^#' $HL); NELIG=$(grep -vc '^#' $EL)
  NNIGHTS=$(grep -v '^#' $HL | awk '{print $1}' | sort -u | wc -l)
  SEED=$(grep -o 'srand([0-9]*)' $HL | head -1 | tr -dc 0-9)
  printf '\\def\\%sModelRun{%s}\n\\def\\%sInjMD{%s}\n' "$PF" "$M_RUN" "$PF" "$I_RUN"
  printf '\\def\\%sRunStart{%s}\n\\def\\%sRunEnd{%s}\n\\def\\%sRunWall{%s}\n\\def\\%sRunWorkers{%s}\n\\def\\%sRunCPUh{%s}\n' "$PF" "$START" "$PF" "$END" "$PF" "$WALL" "$PF" "$WORKERS" "$PF" "$CPUH"
  printf '\\def\\%sNCheckFail{%s}\n\\def\\%sNCheckOk{%s}\n\\def\\%sNErrLines{%s}\n' "$PF" "$NFAIL" "$PF" "$NOK" "$PF" "$NERR"
  printf '\\def\\%sNSkip{%s}\n\\def\\%sNSkipNoPix{%s}\n\\def\\%sNSkipQ{%s}\n\\def\\%sNSkipM{%s}\n\\def\\%sNSkipP{%s}\n' "$PF" "$NSKIP" "$PF" "$NSKIPNP" "$PF" "$NSKIPQ" "$PF" "$NSKIPM" "$PF" "$NSKIPP"
  printf '\\def\\%sNHosts{%s}\n\\def\\%sNEligible{%s}\n\\def\\%sNHostNights{%s}\n\\def\\%sHostSeed{%s}\n' "$PF" "$NHOSTS" "$PF" "$NELIG" "$PF" "$NNIGHTS" "$PF" "$SEED"; }
B=../batch250; B415=../batch415_250
M_NOW=$(md5sum $X/CrosstalkRemoval.h | cut -c1-8)
NNULL=$(grep -c '^    r1: ' ../test_null/log.txt); NNULL0=$(grep -c 'corrected traces changed: 0 samples in all' ../test_null/log.txt)
NNULLOK=$(grep -c 'CHECK inject ok' ../test_null/log.txt); NULLAFIX=$(grep -o 'INJ_AFIX=[^ ]*' ../test_null/settings.txt | head -1 | cut -d= -f2); [ -n "$NULLAFIX" ] || die "INJ_AFIX not in ../test_null/settings.txt"
NEVERY4=$(wc -l < ../lists/every4_all.txt)
# 41.5 V: candidate files / nights of the eligible list (run_scan415.sh stored every candidate), the frozen model copy, the regression host
EL415=../lists/hosts415_eligible.txt; NF415=$(grep -v '^#' $EL415 | awk '{print $1, $2}' | sort -u | wc -l); NN415=$(grep -v '^#' $EL415 | awk '{print $1}' | sort -u | wc -l)
FZ=../frozen_1201fe87/allsignal; FZM=$(md5sum $FZ/CrosstalkRemoval.h | cut -c1-8); [ "$FZM" = "$(md5sum $XR | cut -c1-8)" ] || die "frozen model $FZM != $XR"
grep -q "INJ_SRC=frozen_1201fe87/allsignal/injection" $B415/settings.txt || die "$B415 did not run on the frozen copy"
REGHOST=$(grep -v '^#' ../test_frozen_regress/injections.txt | awk '{print $1}' | sort -u | head -1 | sed 's/_/\\_/g')
# bias of every host (column 11 bias_V of ../scan_all/nights/<night>/candidates.txt, the scan that read every file): count per bias, odd hosts
# as injection labels (night_HHMMSS_0000_E<entry>, the label of injections.txt)
biasof(){ local HL=$1 NL; NL=$(grep -v '^#' $HL | awk '{print "../../scan_all/nights/"$1"/candidates.txt"}' | sort -u)
  awk 'NR==FNR{ if(!/^#/) h[$1" "$2" "$3] = 1; next } !/^#/ && ($1" "$2" "$3) in h { print $1, $2, $3, $11 }' $HL $NL; }
biasof ../lists/hosts_250.txt > logs/host_bias_250.txt; biasof ../lists/hosts415_250.txt > logs/host_bias_415.txt
[ "$(wc -l < logs/host_bias_250.txt)" = "$(grep -vc '^#' ../lists/hosts_250.txt)" ] || die "not every 44 V host found in scan_all candidates"
[ "$(wc -l < logs/host_bias_415.txt)" = "$(grep -vc '^#' ../lists/hosts415_250.txt)" ] || die "not every 41.5 V host found in scan_all candidates"
NB44=$(awk '$4 == 44.0' logs/host_bias_250.txt | wc -l); NBODD=$(awk '$4 != 44.0' logs/host_bias_250.txt | wc -l); NB415=$(awk '$4 == 41.5' logs/host_bias_415.txt | wc -l)
ODDLIST=$(awk '$4 != 44.0 { split($2, a, "T"); t = substr(a[2], 1, 8); gsub(":", "", t); printf "%s%s\\_%s\\_0000\\_E%s (%.1f\\,V)", (n++ ? ", " : ""), $1, t, $3, $4 }' logs/host_bias_250.txt)
ODDINJ=$(awk '$4 != 44.0 { split($2, a, "T"); t = substr(a[2], 1, 8); gsub(":", "", t); print $1"_"t"_0000_E"$3 }' logs/host_bias_250.txt | while read l; do grep -c "^$l " ../batch250/injections.txt; done | awk '{s += $1} END{print s + 0}')
DEC99=$(grep -n '^99\. \*\*Injection test' $X/../multiprimary/DECISIONS.md | cut -d: -f1); [ -n "$DEC99" ] || die "DECISIONS 99 not found"
DEC100=$(grep -n '^100\. \*\*No pedestal range' $X/../multiprimary/DECISIONS.md | cut -d: -f1)
DEC92=$(grep -n '^92\. ' $X/../multiprimary/DECISIONS.md | cut -d: -f1)
DECN=""; for n in 103 105 107 110 114 115 116; do l=$(grep -n "^$n\. " $X/../multiprimary/DECISIONS.md | head -1 | cut -d: -f1); [ -n "$l" ] || die "DECISIONS $n not found"; DECN="$DECN $n:$l"; done
{ echo "% numbers_run.tex: written by make_numbers.sh $(date '+%F %T') - do not edit"
  runfacts $B "" ../lists/hosts_250.txt ../lists/hosts_eligible.txt || exit 1
  runfacts $B415 Lv ../lists/hosts415_250.txt $EL415 || exit 1
  printf '\\def\\ModelNow{%s}\n\\def\\NEveryFour{%s}\n' "$M_NOW" "$NEVERY4"
  printf '\\def\\NNull{%s}\n\\def\\NNullZero{%s}\n\\def\\NNullOk{%s}\n\\def\\NullAfix{%s}\n' "$NNULL" "$NNULL0" "$NNULLOK" "$NULLAFIX"
  printf '\\def\\LvNScanFiles{%s}\n\\def\\LvNScanNights{%s}\n\\def\\RegHost{%s}\n' "$NF415" "$NN415" "$REGHOST"
  printf '\\def\\NHostsFortyFour{%s}\n\\def\\NHostsOdd{%s}\n\\def\\HostsOdd{%s}\n\\def\\NInjOdd{%s}\n\\def\\LvNHostsBias{%s}\n' "$NB44" "$NBODD" "$ODDLIST" "$ODDINJ" "$NB415"
  for d in 92:$DEC92 99:$DEC99 100:$DEC100 $DECN; do printf '\\expandafter\\def\\csname DecL%s\\endcsname{%s}\n' "${d%%:*}" "${d#*:}"; done
} > figures/numbers_run.tex || exit 1

# ---------- code lines (grep -F of a fixed text) ----------
ln(){ local n; n=$(grep -n -F -- "$2" "$1" | head -1 | cut -d: -f1); [ -n "$n" ] || die "not found in $1: $2"; printf '\\def\\%s{%s}\n' "$3" "$n"; }
I=../injectAllSignal.C; P=../plotInjection.C; L=$X/../library/CrosstalkTemplates.h; F2=$X/../twoprimary/fit2primary.h
{ echo "% numbers_lines.tex: written by make_numbers.sh - line numbers found by grep -F, not typed"
  ln $I 'inline bool InClass(' LnInClass
  ln $I 'TRandom3 rng(O.seed ^ LabelHash' LnSeed
  ln $I 'const int p = cand[std::min(' LnPick
  ln $I 'double tref = B.t;' LnTref
  ln $I 'dt = O.dtmin + (O.dtmax - O.dtmin)*rng.Rndm()' LnDt
  ln $I 'if(tt/10.0 < fit2p::kW0 || tt/10.0 > fit2p::kW1)' LnTwin
  ln $I 'Amax = 1e300; for(int n = fit2p::kW0' LnAmax
  ln $I 'A = O.afixSet ? O.afix : O.amin*pow(' LnLadder
  ln $I 'unsigned seed = 20261117; double amin = 10' LnOpt
  ln $I 'if(u >= umin) I.y[p*NS + n] = A*xtalk::Interp(*P, u)' LnOwnPix
  ln $I 'const bool mate = r/PPS == p/PPS; if(!mate && QuadOf(r) != qp) continue;' LnRecvSel
  ln $I 'I.y[r*NS + n] = lin ? A*v : v;' LnRecv
  ln $I 'I.caseM = xtalk::Library::UnsatCase(A, true)' LnCaseM
  ln $I 'rawI[c*NS + n] = std::min(4095.0, std::max(0.0, (double)lround(raw0[c*NS + n] - I.y[c*NS + n])));' LnClamp
  ln $I 'MinWin(&rawI[c*NS]) <= fit2p::kFloorADC' LnSatCheck
  ln $I 'const bool bad = dP > 0.5 || dR > 0.5' LnCheck
  ln $I 'const Result r0 = model.Correct(raw0.data(), rv, set)' LnRzero
  ln $I 'const Result r1 = model.Correct(rawI.data(), rv, set)' LnRone
  ln $I 'std::vector<double> yB = SignalOf(&rawI[p*NS])' LnTraces
  ln $I 'yD[n] = r0.corrected[p*NS + n] - r1.corrected[p*NS + n]' LnDiff
  ln $I 'const Fit fB = FitOwn(yB, *Pp)' LnFits
  ln $I 'inline Fit FitOwn(' LnFitOwn
  ln $I 'inline std::vector<double> SignalOf(' LnSignalOf
  ln $I 'const double e = (q1 - r1.corrected[c*NS + n]) - (q0 - r0.corrected[c*NS + n])' LnColl
  ln $I 'xsub0/1_at_t = crosstalk subtracted in p' LnXsub
  ln $L 'template <class Y> inline void FitPrimary(' LnFitPrimary
  ln $L 'const double kSplitADC = 1500;' LnSplit
  ln $L 'the primary template T_jj of an unsaturated source' LnPrimTmpl
  ln $F2 'const int    kW0 = 230, kW1 = 250;' LnWin
  ln $F2 'const double kFloorADC = 1;' LnFloor
  ln $XR 'enum Role { kPrimary = 0, kMate = 1, kQuad = 2, kOther = 3 };' LnRole
  ln $XR 'const double kResFirst = -50, kResLast = 700' LnRes
  ln $XR 'if(!pass){ R.trigFallback = 2; R.trigSIAB = top >= 0 ? top/PPS : -1; }' LnTrigFallback
  ln $XR 'int top = -1; for(int c = 0; c < NPIX; c++) if(use[c] && (top < 0 || y[c] > y[top])) top = c; R.brightest = top;' LnBrightest
  ln $XR 'if(t >= 0 && y[t] >= S.primADC) for(int c = PPS*s' LnPrimTrig
  ln $XR 'else for(int c = PPS*s; c < PPS*(s + 1); c++) if(use[c] && (sat[c] || y[c] > S.primADC)) P.push_back(c);' LnPrimOther
  ln $I 'inline bool InClass(' LnClassDef
  ln $I 'xtalk::FitPrimary(y, f.k0, P, f.A, f.t); return f; }' LnFitCall
  ln $P 'const long d = labs(lround(y[i]/10) - lround(x[i]/10));' LnSameSample
  ln $P 'const double binsA[] = {10, 20, 40, 80, 160, 320, 640, 1280, 2560, 5120};' LnBins
  ln ../lists/make_hosts.sh '$13 >= 1 && $13 <= 16' LnHostSel
  ln ../run_batchInject.sh '[ "$M" = 1201fe87 ]' LnGuard
  ln ../run_batchInject.sh 'SRC=$(readlink -f "${INJ_SRC:-.}")' LnInjSrc
  ln ../lists/make_hosts415.sh "awk -v s=\$SEED 'BEGIN{srand(s)}" LnHost415
  ln ../run_scan415.sh '$11 == 41.5 && $16 == "ok" && $40 >= 1 && $40 <= 16 && $42 == 0' LnScan415
  ln $P 'Curve([g](double a){ return a + sqrt(g*a); }, x0, x1, y0, y1, logA, cInk, 2)' LnPoisA
  ln $P 'Curve([g, ref](double a){ return ref*(1 + sqrt(1/(g*a))); }' LnPoisR
  ln $P 'if(T.S(r, "class") == "U"){ const double a = T.D(r, "A_host");' LnNsb
  ln $P 'auto NSBBandA = [&]' LnNsbA
  ln ../README.txt 'batch415_250/ (2026-11-24' LnReadme415
  ln ../README.txt '(run_plotInjection.sh arg 3: 25 at 44 V' LnReadmeG
  ln ../README.txt 'U quadrants can hold sub-240 ADC shower light' LnReadmeShower
  ln ../run_scan415.sh 'Only ~6 cosmic events at 41.5 V were stored by scan_all' LnScanSix
  ln ../frozen_1201fe87/README.txt 'frozen_1201fe87/ (2026-11-24)' LnFrozen
} > figures/numbers_lines.tex || exit 1

# ---------- the example injection of Fig. 1 (page 7-8 of Examples_M.pdf) ----------
EXL=20251230_024631_0000_E2; EXP=201; EXS=7   # pixel 201 is drawn twice in this host's ladder: slot 7 = the 870 ADC page
pdftotext -f 7 -l 7 $B/Examples_M.pdf - | grep -q "$EXL" || die "page 7 of Examples_M.pdf is not $EXL"
awk -v l=$EXL -v p=$EXP -v j=$EXS '/^# label /{for(i=2;i<=NF;i++) c[$i]=i-1} !/^#/ && $1==l && $2=="M" && $3==p && $c["slot"]==j {
  printf "%% numbers_ex.tex: the example injection, row of injections.txt (make_numbers.sh)\n"
  lab = $1; gsub(/_/, "\\_", lab); cs = $c["case_mates"]; gsub(/_/, "\\_", cs)
  printf "\\def\\ExLabel{%s}\n\\def\\ExPix{%s}\n\\def\\ExSiab{%s}\n\\def\\ExQuad{%s}\n", lab, $3, $c["siab"], $c["quad"]
  printf "\\def\\ExA{%.1f}\n\\def\\ExT{%.1f}\n\\def\\ExDt{%.1f}\n\\def\\ExRefPix{%s}\n\\def\\ExRefADC{%.0f}\n", $c["A_true"], $c["t_true"], $c["dt"], $c["ref_pix"], $c["ref_ADC"]
  printf "\\def\\ExNprimHost{%s}\n\\def\\ExNprimInj{%s}\n\\def\\ExCase{%s}\n\\def\\ExTerms{%s}\n\\def\\ExMaxXt{%.1f}\n", $c["host_nprim"], $c["inj_nprim"], cs, $c["n_xt_terms"], $c["max_xt_ADC"]
  printf "\\def\\ExAbefore{%.0f}\n\\def\\ExAafter{%.0f}\n\\def\\ExAdiff{%.1f}\n\\def\\ExAhost{%.0f}\n\\def\\ExTdiff{%.1f}\n", $c["A_before"], $c["A_after"], $c["A_diff"], $c["A_host"], $c["t_diff"]
  printf "\\def\\ExRatio{%.3f}\n\\def\\ExRole{%s}\n\\def\\ExRoleInj{%s}\n", $c["A_diff"]/$c["A_true"], $c["role_host"], $c["role_inj"]; n++ }
  END{ if(n != 1) exit 1 }' $B/injections.txt > figures/numbers_ex.tex || die "example row $EXL M P$EXP slot $EXS not found once"
gs -q -o figures/example_a.pdf -sDEVICE=pdfwrite -dUseCropBox -dFirstPage=7 -dLastPage=7 $B/Examples_M.pdf 2>>logs/gs.log || die "gs example a"
gs -q -o figures/example_b.pdf -sDEVICE=pdfwrite -dUseCropBox -dFirstPage=8 -dLastPage=8 $B/Examples_M.pdf 2>>logs/gs.log || die "gs example b"

# ---------- ROOT: numbers_data.tex, tables, panels ----------
RE=$XT_SIF
mkdir -p figures/raw
apptainer exec --bind $XT_BINDS "$RE" root -l -b -q -e "gSystem->SetBuildDir(\"$PWD/build\", kTRUE)" \
  -e ".x MakeWriteupFigures.C+(\"$B\",\"../pilot20\",\"figures/raw\",\"\",\"\",\"44 V\",\"../test_frozen_regress\",25)" \
  -e "MakeWriteupFigures(\"$B415\",\"../pilot415_20\",\"figures/raw\",\"Lv\",\"_415\",\"41.5 V\",\"\",25)" 2>&1 | grep -v "Info in <TCanvas::Print>" > logs/MakeWriteupFigures.log
[ "$(grep -c "MakeWriteupFigures: wrote" logs/MakeWriteupFigures.log)" = 2 ] || { cat logs/MakeWriteupFigures.log; die "MakeWriteupFigures.C failed"; }
mv figures/raw/*.tex figures/raw/bins*.txt figures/
# tab_cmp.tex: median A_diff/A_true per bin, columns M Q U P each 44 V | 41.5 V (bins.txt, bins_415.txt)
awk 'FNR == 1 { f++ } !/^#/ { k = $2 " " $3; v[f, $1, k] = $6; if(f == 1 && !(k in seen)){ seen[k] = 1; ord[++n] = k } }
  END { for(i = 1; i <= n; i++){ split(ord[i], b, " "); printf "%s--%s", b[1], b[2]
          for(j = 1; j <= 4; j++){ c = substr("MQUP", j, 1); printf " & %.3f & %.3f", v[1, c, ord[i]], v[2, c, ord[i]] } printf " \\\\\n" }
        print "\\bottomrule" }' figures/bins.txt figures/bins_415.txt > figures/tab_cmp.tex
# tab_time_both.tex: the 44 V rows, a rule, the 41.5 V rows (one file: a rule after \input would be a misplaced \noalign)
{ grep -v 'bottomrule' figures/tab_time.tex; echo '\midrule'; cat figures/tab_time_415.tex; } > figures/tab_time_both.tex
for f in figures/raw/*.pdf; do gs -q -o figures/$(basename $f) -sDEVICE=pdfwrite -dUseCropBox $f || die "gs $f"; done
cat figures/numbers_run.tex figures/numbers_lines.tex figures/numbers_ex.tex figures/numbers_data.tex figures/numbers_data_415.tex > figures/numbers.tex
echo "make_numbers.sh: figures/numbers.tex ($(grep -c '^\\def' figures/numbers.tex) numbers), $(ls figures/*_[MQUP].pdf figures/*_[MQUP]_415.pdf | wc -l) panels, log logs/MakeWriteupFigures.log"
