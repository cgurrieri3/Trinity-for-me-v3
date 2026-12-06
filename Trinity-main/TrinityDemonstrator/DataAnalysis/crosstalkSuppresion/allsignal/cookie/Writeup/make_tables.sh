#!/bin/bash
# make_tables.sh (cookie/Writeup, 2026-11-20): every number and table of CookieEvents.tex from ../sample_pages/events.txt + pages.txt
# (cookiePlots.C), ../candidates.txt (make_candidates.sh) and ../sample_pages.log - nothing typed by hand.
set -u
cd "$(dirname "$(readlink -f "$0")")"; mkdir -p tables
EV=../sample_pages/events.txt; PG=../sample_pages/pages.txt; CA=../candidates.txt; LOG=../sample_pages.log
for f in $EV $PG $CA $LOG; do [ -s $f ] || { echo "make_tables: missing $f"; exit 1; }; done
L=$(grep '^cookiePlots:' $LOG | tail -1)   # "cookiePlots: N candidates read, F failed ...; a flash + b no-flash events, P pages"
read nRead nFail <<< "$(echo "$L" | awk '{print $2, $5}')"
# ---- numbers
awk -v nread=$nRead -v nfail=$nFail -v ncand=$(grep -vc '^#' $CA) -v ncn=$(grep -v '^#' $CA | awk '{print $1}' | sort -u | wc -l) '
function commas(n,   s){ s = sprintf("%d", n); while(s ~ /[0-9][0-9][0-9][0-9]/) sub(/[0-9][0-9][0-9]([,]|$)/, ",&", s); return s }
!/^#/{ n++; night[$3] = 1; if($2 == "flash"){ nf++; if($8 == 20) f20++; if($9 == 0) f0++; if(nf == 1 || $10 < fmedlo) fmedlo = $10; if(nf == 1 || $10 > fmedhi) fmedhi = $10 } else { nn++; if(nn == 1 || $10 > nmedhi) nmedhi = $10 }
  if($6 == 20) a20++; else { odd = $1; oddn20 = $6; oddhi = $14 } if($7 == 4) p4++
  if($6 == 20 && $14 > chiphi) chiphi = $14; if(n == 1 || $12 < chiplo) chiplo = $12; if(n == 1 || $15 < othlo) othlo = $15; if($16 > 0) othev++; if($16 > othmax) othmax = $16 }
END{ printf "\\def\\Ncand{%s}\\def\\NcandNights{%d}\\def\\Nread{%d}\\def\\Nfail{%d}\\def\\Nev{%d}\\def\\Nnights{%d}\n", commas(ncand), ncn, nread, nfail, n, length(night)
  printf "\\def\\Nflash{%d}\\def\\NflashTwenty{%d}\\def\\NflashNoOther{%d}\\def\\FlashMedLo{%d}\\def\\FlashMedHi{%d}\\def\\Nnoflash{%d}\\def\\NoflashMedHi{%d}\n", nf, f20, f0, fmedlo, fmedhi, nn, nmedhi
  printf "\\def\\NallTwenty{%d}\\def\\OddEvent{%d}\\def\\OddNtwenty{%d}\\def\\OddHi{%.1f}\\def\\NpedFour{%d}\n", a20, odd, oddn20, oddhi, p4
  printf "\\def\\ChipRmsLo{%.2f}\\def\\ChipRmsHi{%.2f}\\def\\OtherRmsLo{%.2f}\\def\\NotherEv{%d}\\def\\NotherMax{%d}\n", chiplo, chiphi, othlo, othev, othmax }' $EV > tables/numbers.tex || exit 1
# ---- summary table (longtable rows)
awk '!/^#/{ t = $4; sub(/^.*T/, "", t); t = substr(t, 1, 8)
  printf "%d & %s & %s & %s & %d & %d & %s & %d & %.2f & %.2f & %d \\\\\n", $1, ($2 == "flash" ? "flash" : "no flash"), $3, t, $5, $6, ($2 == "flash" ? $8 " / " $9 : "--"), $10, $14, $15, $16 }' $EV > tables/tab_events.tex
# ---- one page per event
awk 'FNR == NR { if(!/^#/){ if($6 == "amp") amp[$2] = $1; if($6 == "rms150") rms[$2] = $1 } next }
!/^#/{ e = $1; t = $4; sub(/^.*T/, "", t); t = substr(t, 1, 8)
  printf "\\clearpage\n\\begin{figure}[H]\\centering\n\\includegraphics[width=0.60\\textwidth]{../sample_pages/page_%03d.pdf}\\\\[2pt]\n\\includegraphics[width=0.60\\textwidth]{../sample_pages/page_%03d.pdf}\n", amp[e], rms[e]
  printf "\\caption{\\label{ev:%d}Event %d (%s): %s %s, Test entry %d. Top: raw amplitude; bottom: rms of samples 150--219, colour scale capped at 20\\,ADC. Boxes: the 20 cookie channels. ", e, e, ($2 == "flash" ? "flash" : "no flash"), $3, t, $5
  printf "Camera median amplitude %d\\,ADC. %d of the 20 have rms $<3$\\,ADC in samples 150--219 (their rms %.2f--%.2f\\,ADC); %d have rms $<3$\\,ADC in samples 0--99. ", $10, $6, $12, $14, $7
  if($2 == "flash") printf "Below $0.2\\times$ the median: %d of the 20, %d other pixels. ", $8, $9
  printf "Quietest other pixel in samples 150--219: %.2f\\,ADC", $15; if($16 > 0) printf " (%d other %s below 3\\,ADC)", $16, ($16 == 1 ? "pixel" : "pixels"); printf ".}\n\\end{figure}\n" }' $PG $EV > tables/event_pages.tex
[ "$(grep -c '\\caption' tables/event_pages.tex)" = "$(grep -vc '^#' $EV)" ] || { echo "make_tables: page count mismatch"; exit 1; }
echo "make_tables: $(grep -vc '^#' $EV) events"; cat tables/numbers.tex
