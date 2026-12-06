#!/bin/bash
# make_notconverged.sh  (2026-11-09)
# One PDF of the events in which the mode-B loop reached 20 rounds without converging
# (MultiSourceCrosstalk.pdf Section 10.6 "Smaller items", p. 21, and Section 8, p. 14: 2, 3, 0, 1 events at M = 2-5).
#  1. select: ../primaryM/index.txt column 13 (converged) == 0, M = 2..5 -> events_labels.txt (M page label), events.txt
#  1b. good convergence for comparison (added 2026-11-09): the write-up's example events = for each M the first event whose
#     secondaries are all real (index.txt column 23 == 0; make_writeup.sh step 3) -> good_labels.txt, good_events.txt;
#     rounds needed by every converged event (index.txt columns 12-13) -> figures/tab_rounds_all.tex
#  2. re-run those events with the code copy the write-up uses (../../Writeup/build/code = pages/work, same md5) and
#     VERBOSE = 1, PAGES = 0, XKFIT = 1, into build/rerun/ -> logs/verbose.log (K and the amplitudes after every round)
#  2c. the same events stopped one round earlier (kXkMaxRounds 19, scratch copy) -> logs/phaseswap.txt
#  3. check: build/rerun summary.txt + camera_pe.txt == ../primaryM/event_<label>/ (first line = run date, skipped)
#  4. PlotRounds.C -> figures/rounds_<label>.pdf + tables (good examples: figures/good_*, TeX macros \Good...)
#  5. LaTeX NotConvergedEvents.tex (front pages + every event's existing pages from ../primaryM/event_<label>/)
# Reads only; writes only inside this folder.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
set -e
WD=$(cd "$(dirname "$0")" && pwd); PG=$(dirname "$WD"); MP=$(dirname "$PG"); XR=$(dirname "$MP")
CONTAINER=${CONTAINER:-$XT_SIF}
LATEX_CONTAINER=${LATEX_CONTAINER:-$XT_LATEX_SIF}
BINDS=$XT_BINDS
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so")'
B=$WD/build; L=$WD/logs; cd "$WD"; mkdir -p "$B" "$L" figures

echo "== 1. events with converged == 0 (index.txt column 13)"
: > events_labels.txt; : > events.txt
for M in 2 3 4 5; do
  awk -v M=$M '!/^#/ && NF >= 30 && $13 == 0 {print M, $1, $2}' "$PG/primary$M/index.txt" >> events_labels.txt
  awk '!/^#/ && NF >= 30 && $13 == 0 {print $3, $4, $5}' "$PG/primary$M/index.txt" >> events.txt
done
cat events_labels.txt | sed 's/^/     M page label: /'
awk -v MP="$MP" '{print MP"/scan_all/nights/"$1"/sources.root"}' events.txt | sort -u > "$B/files.txt"

echo "== 1b. converged examples (the write-up's example events) + rounds of every converged event"
: > good_labels.txt; : > good_events.txt
for M in 2 3 4 5; do
  awk -v M=$M '!/^#/ && NF >= 30 && $23 == 0 {print M, $1, $2; exit}' "$PG/primary$M/index.txt" >> good_labels.txt
  awk '!/^#/ && NF >= 30 && $23 == 0 {print $3, $4, $5; exit}' "$PG/primary$M/index.txt" >> good_events.txt
done
cat good_labels.txt | sed 's/^/     M page label: /'
cmp -s <(awk '{print $1, $3}' good_labels.txt) "$MP/Writeup/build/example_labels.txt" && echo "     = Writeup/build/example_labels.txt" || { echo "     not the write-up's example events - stop"; exit 1; }
awk -v MP="$MP" '{print MP"/scan_all/nights/"$1"/sources.root"}' good_events.txt | sort -u > "$B/good_files.txt"
{ echo "% Written by make_notconverged.sh -- do not edit. ../primaryM/index.txt column 12 (rounds), 13 (converged)."
  echo "\\begin{tabular}{l r r r r r r r r r r r}"
  echo "\\toprule"
  echo "\$M\$ & events & converged & \\multicolumn{8}{c}{converged after \$r\$ rounds} & median \\\\"
  echo " & & & 1 & 2 & 3 & 4 & 5 & 6 & 7--10 & \$>10\$ & \$r\$ \\\\"
  echo "\\midrule"
  for M in 2 3 4 5; do
    awk -v M=$M '!/^#/ && NF >= 30 {n++; if($13 == 1){c++; r = $12; v[c] = r; if(r <= 6) h[r]++; else if(r <= 10) h[7]++; else h[11]++}}
      END{asort(v); med = (c % 2) ? v[(c+1)/2] : (v[c/2] + v[c/2+1])/2;
          printf "%d & %d & %d", M, n, c; for(k = 1; k <= 7; k++) printf " & %d", h[k]; printf " & %d & %g \\\\\n", h[11], med}' "$PG/primary$M/index.txt"
  done
  echo "\\bottomrule"
  echo "\\end{tabular}"; } > figures/tab_rounds_all.tex

echo "== 2. verbose re-run with the write-up's code copy"
rm -rf "$B/rerun" "$B/out"; mkdir -p "$B/rerun" "$B/out/aclic"
cp -r "$MP/Writeup/build/code" "$MP/Writeup/build/twoprimary" "$MP/Writeup/build/library" "$B/rerun/"
( cd "$B/rerun" && md5sum code/applytemplatesNsource.C code/fitNsource.h twoprimary/fit2primary.h "$MP/pages/work/applytemplatesNsource.C" "$MP/pages/work/fitNsource.h" "$MP/pages/work/fit2primary.h" ) > "$B/md5.txt"
sed 's/^/     /' "$B/md5.txt"
( cd "$B/rerun/code" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" \
    -e "gSystem->SetBuildDir(\"$B/out/aclic\", kTRUE)" \
    -e ".x applytemplatesNsource.C+(\"$B/files.txt\",\"$WD/events.txt\",\"$B/out/primary%d\",0,1,\"$XR/library/CrosstalkTemplates_v1.root\",1,0,0,\"\")" ) \
    2>&1 | grep -v "^Info in <TUnixSystem::ACLiC>" > "$L/verbose.log"
echo "     events in the log: $(grep -c '^==== ' "$L/verbose.log"), NOT converged: $(grep -c 'NOT converged after 20 rounds' "$L/verbose.log")"
rm -rf "$B/out_good"; mkdir -p "$B/out_good"
( cd "$B/rerun/code" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" \
    -e "gSystem->SetBuildDir(\"$B/out/aclic\", kTRUE)" \
    -e ".x applytemplatesNsource.C+(\"$B/good_files.txt\",\"$WD/good_events.txt\",\"$B/out_good/primary%d\",0,1,\"$XR/library/CrosstalkTemplates_v1.root\",1,0,0,\"\")" ) \
    2>&1 | grep -v "^Info in <TUnixSystem::ACLiC>" > "$L/verbose_good.log"
echo "     good examples in the log: $(grep -c '^==== ' "$L/verbose_good.log"), converged: $(grep -c '^  converged after' "$L/verbose_good.log")"

echo "== 2c. the other half of each cycle: same code with kXkMaxRounds 19 (stops after fit 20) -> logs/phaseswap.txt"
rm -rf "$B/rerun19" "$B/out19"; mkdir -p "$B/rerun19" "$B/out19/aclic"
cp -r "$B/rerun/code" "$B/rerun/twoprimary" "$B/rerun/library" "$B/rerun19/"
sed -i 's/const double kXkTol = 0.001; const int kXkMaxRounds = 20;/const double kXkTol = 0.001; const int kXkMaxRounds = 19;/' "$B/rerun19/code/applytemplatesNsource.C"
[ "$(diff "$B/rerun/code/applytemplatesNsource.C" "$B/rerun19/code/applytemplatesNsource.C" | grep -c '^[<>]')" = 2 ] || { echo "kXkMaxRounds edit failed - stop"; exit 1; }
( cd "$B/rerun19/code" && apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "$SETUP" \
    -e "gSystem->SetBuildDir(\"$B/out19/aclic\", kTRUE)" \
    -e ".x applytemplatesNsource.C+(\"$B/files.txt\",\"$WD/events.txt\",\"$B/out19/primary%d\",0,1,\"$XR/library/CrosstalkTemplates_v1.root\",1,0,0,\"\")" ) \
    2>&1 | grep -v "^Info in <TUnixSystem::ACLiC>" > "$L/verbose19.log"
{ echo "# make_notconverged.sh step 2c: stored (stopped after round 20, fit 21) / stopped after round 19 (fit 20). PE."
  python3 -I "$WD/compare_phaseswap.py" "$WD" "$B/out19"; } > "$L/phaseswap.txt"
echo "     $(grep -c '^===' "$L/phaseswap.txt") events compared -> logs/phaseswap.txt"

echo "== 3. re-run == stored pages?"
bad=0
for set in out:events_labels.txt out_good:good_labels.txt; do o=${set%%:*}; lst=${set#*:}
while read M page lab; do for f in summary.txt camera_pe.txt; do
  if cmp -s <(tail -n +2 "$B/$o/primary$M/event_$lab/$f") <(tail -n +2 "$PG/primary$M/event_$lab/$f"); then echo "     $lab $f identical"; else echo "     $lab $f DIFFERS"; bad=1; fi
done; done < "$lst"; done
[ $bad = 0 ] || { echo "re-run differs from the stored pages - stop"; exit 1; }

echo "== 4. PlotRounds.C"
apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "gSystem->SetBuildDir(\"$B/out/aclic\", kTRUE)" "PlotRounds.C+(\"logs/verbose.log\",\"events_labels.txt\")" 2>&1 \
  | grep -v -E "^Info in <(TUnixSystem::ACLiC|TCanvas::Print)>" | tee "$L/plotrounds.log"
apptainer exec --bind "$BINDS" "$CONTAINER" root -l -b -q -e "gSystem->SetBuildDir(\"$B/out/aclic\", kTRUE)" "PlotRounds.C+(\"logs/verbose_good.log\",\"good_labels.txt\",\"good_\",\"Good\")" 2>&1 \
  | grep -v -E "^Info in <(TUnixSystem::ACLiC|TCanvas::Print)>" | tee -a "$L/plotrounds.log"
grep -q WARNING "$L/plotrounds.log" && { echo "PlotRounds.C warnings - stop"; exit 1; }

echo "== 5. event pages + LaTeX"
: > figures/event_pages.tex
declare -A DESC=([camera_before_after]="cameras before / after + trace row" [before]="before" [after_same_scale]="after, before scale" \
                [after_own_scale]="after, own scale" [fit]="joint fit" [ksum_explained]="how K is found" [quadrant]="quadrant traces")
W=(Zero One Two Three Four Five Six Seven Eight Nine)
: > figures/good_pages.tex; i=0
while read M page lab; do i=$((i+1)); w=${W[$i]}
  echo "\\goodevent{$i}{$lab}{${lab//_/\\_}}{$M}{$page}{\\GoodBeh$w}{\\GoodKone$w}" >> figures/good_pages.tex
done < good_labels.txt
i=0
while read M page lab; do i=$((i+1)); E=$PG/primary$M/event_$lab
  for f in camera_before_after before after_same_scale after_own_scale fit ksum_explained quadrant; do [ -f "$E/$f.pdf" ] || { echo "missing $E/$f.pdf"; exit 1; }; done
  W=(Zero One Two Three Four Five Six Seven Eight Nine); w=${W[$i]}
  { echo "\\eventsection{$i}{$lab}{${lab//_/\\_}}{$M}{$page}{\\Beh$w}{\\Kone$w}{\\Klate$w}{\\NK$w}"
    for f in camera_before_after before after_same_scale after_own_scale fit ksum_explained quadrant; do
      echo "\\eventpage{$E/$f.pdf}{$i: ${DESC[$f]}}"; done; } >> figures/event_pages.tex
done < events_labels.txt
apptainer exec --bind "$WD,$PG" "$LATEX_CONTAINER" latexmk -pdf -interaction=nonstopmode -halt-on-error NotConvergedEvents.tex > "$L/latex_build.log" 2>&1 \
  || { tail -40 "$L/latex_build.log"; exit 1; }
echo "     $(pdfinfo NotConvergedEvents.pdf | grep Pages) -> $WD/NotConvergedEvents.pdf"
