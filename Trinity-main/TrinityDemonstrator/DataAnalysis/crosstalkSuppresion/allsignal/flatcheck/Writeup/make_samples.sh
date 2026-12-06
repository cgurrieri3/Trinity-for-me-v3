#!/bin/bash
# make_samples.sh (flatcheck/Writeup, 2026-11-20): the "Sample events" section of FlatPixels.tex, written from plotFlat.C's index files
# (nothing typed by hand):
#   ../samples_flat_pages/events.txt  one line per event: flat / out-of-range pixels, camera median amplitude, pixels > 300 ADC, brightest
#                                     pixel, and the amplitude / pedestal / rms of every flat pixel
#   ../samples_flat_pages/pages.txt   page -> event, kind (rms / amp / trace), pixel, flat?, out?
# Pages come from: ../select_samples.sh (the event list) + PF_SAMPLE=1 ../run_plotFlat.sh samples_flat_list.txt samples_flat.pdf
# Writes tables/samples_intro.tex (numbers quoted in the section text), tables/tab_samples.tex (summary table), tables/samples_events.tex
# (one subsection per event: rms + amplitude cameras side by side, then the flat pixels' traces two per figure).
# Pixels with a pedestal outside 3000-4100 ADC that are NOT flat are boxed (dashed) on the cameras; their trace pages are only in
# ../samples_flat.pdf, not here.
set -u
cd "$(dirname "$(readlink -f "$0")")"; mkdir -p tables
P=../samples_flat_pages; EV=$P/events.txt; PG=$P/pages.txt
for f in $EV $PG; do [ -s $f ] || { echo "make_samples: missing $f - run PF_SAMPLE=1 ../run_plotFlat.sh samples_flat_list.txt samples_flat.pdf"; exit 1; }; done
[ "$(grep -vc '^#' $EV)" -gt 0 ] || { echo "make_samples: no events in $EV"; exit 1; }

# label "group1_flat_84,116,212,244_night1of18_11271events" -> kind, combo, night index, nights, events
COMMON='
function commas(n,   s){ s = sprintf("%d", n); while(s ~ /[0-9][0-9][0-9][0-9]/) sub(/[0-9][0-9][0-9]([,]|$)/, ",&", s); return s }
function lst(s){ gsub(",", ", ", s); return s }
function num(x){ return (x < 0) ? sprintf("$%d$", x) : sprintf("%d", x) }   # minus sign in math mode
function parse(label,   a, n){ n = split(label, a, "_"); kind = a[1]; combo = a[3]; sub(/^night/, "", a[4]); split(a[4], nn, "of"); nidx = nn[1]; nnights = nn[2];
  nev = a[5]; sub(/events$/, "", nev); kname = (kind == "group1") ? "Group 1" : (kind == "group2") ? "Group 2" : "One pixel" }
function ftime(file,   t){ t = file; sub(/^.*T/, "", t); return substr(t, 1, 8) }
'

# ---- numbers for the section text (each computed here from events.txt)
awk "$COMMON"'
!/^#/{ parse($5); split($14, A, ","); split($15, Pd, ","); split($16, R, ",")
  for(i in A){ split(A[i], x, ":"); split(Pd[i], y, ":"); split(R[i], z, ":")
    if(kind != "single"){ g++; if(!ga++ || x[2] < amin) amin = x[2]; if(gb++ == 0 || x[2] > amax) amax = x[2]
      if(gc++ == 0 || y[2] < pmin) pmin = y[2]; if(gd++ == 0 || y[2] > pmax) pmax = y[2]; if(ge++ == 0 || z[2] < rmin) rmin = z[2]; if(gf++ == 0 || z[2] > rmax) rmax = z[2] }
    else { if(sa++ == 0 || y[2] > spmax) spmax = y[2]; if(sb++ == 0 || z[2] > srmax) srmax = z[2]; if(sc++ == 0 || x[2] > samax) samax = x[2]; if(sd++ == 0 || x[2] < samin) samin = x[2] } }
  if(kind != "single"){ ngev++; if($10 > 300) { nflash++; fls[nflash] = $2 " (" $10 "\\,ADC)" } }
  else { nsev++; fp = $7; nsame = 0; n = split($9, o, ","); for(k = 1; k <= n; k++) if(o[k] != fp && o[k] != "-" && int(o[k]/16) == int(fp/16)) nsame++; if(nsame > 0) nsib++ }
  nall++ }
END{
  fl = ""; for(k = 1; k <= nflash; k++) fl = fl (k == 1 ? "" : (k == nflash ? " and " : ", ")) fls[k]
  printf "\\def\\SnEvents{%d}\\def\\SnGroupEvents{%d}\\def\\SnSingleEvents{%d}\n", nall, ngev, nsev
  printf "\\def\\SgAmpMin{%s}\\def\\SgAmpMax{%s}\\def\\SgPedMin{%d}\\def\\SgPedMax{%d}\\def\\SgRmsMin{%.2f}\\def\\SgRmsMax{%.2f}\n", num(amin), num(amax), pmin, pmax, rmin, rmax
  printf "\\def\\SnFlash{%d}\\def\\SFlashList{%s}\n", nflash, fl
  printf "\\def\\SsPedMax{%d}\\def\\SsRmsMax{%.2f}\\def\\SsAmpMin{%s}\\def\\SsAmpMax{%s}\\def\\SnSingleSameSIAB{%d}\n", spmax, srmax, num(samin), num(samax), nsib }
' $EV > tables/samples_intro.tex || exit 1

# ---- summary table
awk "$COMMON"'
!/^#/{ parse($5); n = split($9, o, ","); delete seen; sib = ""; for(k = 1; k <= n; k++){ s = int(o[k]/16); if(!(s in seen)){ seen[s] = 1; sib = sib (sib ? ", " : "") s } }
  out = ($8 == 0) ? "--" : ($8 > 4 ? sprintf("%d (SIAB %s)", $8, sib) : lst($9))
  printf "%d & %s & %s & %s & %s & %s & %s & %d & %d & %d (%d) \\\\\n", $1, (kind == "single" ? "one pixel" : "group " substr(kind, 6)), $2, ftime($3), $4, lst($7), out, $10, $11, $13, $12 }
END{ print "\\bottomrule" }' $EV > tables/tab_samples.tex || exit 1

# ---- per-event subsections; pages.txt gives the page numbers
awk "$COMMON"'
FNR == NR { if(!/^#/){ if($6 == "rms") rmsP[$2] = $1; if($6 == "amp") ampP[$2] = $1; if($6 == "trace" && $8 == 1){ nt[$2]++; tP[$2, nt[$2]] = $1; tX[$2, nt[$2]] = $7 } } next }
/^#/{ next }
{ e = $1; parse($5); t = ftime($3)
  if(!(e in rmsP) || !(e in ampP)){ print "make_samples: no camera pages for event " e > "/dev/stderr"; bad = 1; next }
  if(nt[e] != $6){ print "make_samples: event " e " has " $6 " flat pixels but " nt[e] " flat trace pages" > "/dev/stderr"; bad = 1 }
  what = (kind == "single") ? sprintf("flat pixel %s: %s events on %d nights", combo, commas(nev), nnights) : sprintf("%s: flat pixels %s, %s events on %d nights", kname, lst(combo), commas(nev), nnights)
  printf "\\clearpage\n\\subsection{Event %d: %s, %s, Test entry %d}\n\\label{sec:sample%d}\n", e, $2, t, $4, e
  printf "%s; this is night %d of %d.\n", what, nidx, nnights
  split($14, A, ","); amps = ""; for(i = 1; i <= length(A); i++){ split(A[i], x, ":"); amps = amps (i > 1 ? ", " : "") num(x[2]) }
  printf "\\begin{figure}[H]\\centering\n\\includegraphics[width=0.60\\textwidth]{../samples_flat_pages/page_%03d.pdf}\\\\[2pt]\n\\includegraphics[width=0.60\\textwidth]{../samples_flat_pages/page_%03d.pdf}\n", rmsP[e], ampP[e]
  printf "\\caption{Event %d, %s %s, Test entry %d. Top: rms of samples 0--99 (the flat check); bottom: raw amplitude (pedestal minus the lowest sample of 230--250). Solid boxes: flat pixels (%s); dashed boxes: pedestal outside 3000--4100\\,ADC", e, $2, t, $4, lst($7)
  if($8 > 0) printf " (%d pixels)", $8
  printf ". Camera median amplitude %d\\,ADC%s; %d %s above 300\\,ADC; brightest pixel %d at %d\\,ADC. Amplitude of the flat pixels: %s\\,ADC.}\n\\end{figure}\n", $10, ($10 > 300 ? " (flash-like)" : ""), $11, ($11 == 1 ? "pixel" : "pixels"), $12, $13, amps
  for(k = 1; k <= nt[e]; k += 2){
    printf "\\begin{figure}[H]\\centering\n\\includegraphics[width=0.92\\textwidth]{../samples_flat_pages/page_%03d.pdf}\n", tP[e, k]
    if(k + 1 <= nt[e]) printf "\\\\[4pt]\n\\includegraphics[width=0.92\\textwidth]{../samples_flat_pages/page_%03d.pdf}\n", tP[e, k + 1]
    if(k + 1 <= nt[e]) printf "\\caption{Event %d: raw traces of flat pixels %d (top) and %d (bottom), orange, with the quietest normal pixel of the same SIAB in blue.}\n\\end{figure}\n", e, tX[e, k], tX[e, k + 1]
    else printf "\\caption{Event %d: raw trace of flat pixel %d, orange, with the quietest normal pixel of the same SIAB in blue.}\n\\end{figure}\n", e, tX[e, k] }
}
END{ exit bad }' $PG $EV > tables/samples_events.tex || { echo "make_samples: failed"; exit 1; }
echo "make_samples: $(grep -c '\\subsection' tables/samples_events.tex) events, $(grep -c includegraphics tables/samples_events.tex) pages included"
