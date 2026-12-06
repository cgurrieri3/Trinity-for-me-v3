#!/bin/bash
# make_tables.sh (flatcheck/Writeup, 2026-11-17): every table of FlatPixels.tex from the scan / check outputs (nothing typed by hand).
#   tables/tab_totals.tex    ../scan_full/summary.txt "== totals"
#   tables/tab_group1.tex    per night: events read (counts.txt) and events whose flat pixels include all of 84,116,212,244 (all_events_flat.txt)
#   tables/tab_group2.tex    the same for 12,44,140,172
#   tables/tab_together.tex  events with any of 84,116,212,244 flat: how many of the four, and whether other pixels are flat too
#   tables/tab_lit.tex       ../overlay/litcheck_20241101.txt (litCheck.C)
#   tables/tab_combos.tex    flat-pixel combinations with >= 10 events (summary.txt)
set -u
cd "$(dirname "$(readlink -f "$0")")"; S=../scan_full; mkdir -p tables
F=$S/all_events_flat.txt; SUM=$S/summary.txt; LIT=../overlay/litcheck_20241101.txt
for f in $F $SUM $LIT; do [ -s $f ] || { echo "make_tables: missing $f"; exit 1; }; done
fmt(){ awk '{printf "%\047d", $1}' <<< "$1" 2>/dev/null || echo "$1"; }
num(){ LC_ALL=en_US.UTF-8 printf "%'d" "$1" 2>/dev/null || printf "%d" "$1"; }
# totals
{ for k in events_read files_read files_unreadable events_with_flat events_flatstate_ge15 pixels_flat_in_range pixels_flat_and_out; do
    v=$(sed -n '/== totals/,/== per channel/p' $SUM | awk -v k=$k '$1==k{print $2}'); [ -n "$v" ] || { echo "make_tables: no $k" >&2; exit 1; }
    case $k in events_read) d="Test events read";; files_read) d="merged files read";; files_unreadable) d="merged files that could not be opened";;
      events_with_flat) d="events with at least one flat pixel";; events_flatstate_ge15) d="events in the scan's 20-flat-channels state (its event cut)";;
      pixels_flat_in_range) d="flat pixels with a pedestal of 3000--4100 ADC";; pixels_flat_and_out) d="flat pixels with a pedestal outside 3000--4100 ADC";; esac
    echo "$d & $(num $v) \\\\"; done; echo "\\bottomrule"; } > tables/tab_totals.tex || exit 1
# per-night tables for a group of four pixels
group(){ local a=$1 b=$2 c=$3 d=$4 out=$5
  awk -v a=$a -v b=$b -v c=$c -v d=$d 'NR>1{n=split($5,p,","); k=0; for(i=1;i<=n;i++) if(p[i]==a||p[i]==b||p[i]==c||p[i]==d) k++; if(k==4) x[$1]++} END{for(n in x) print n, x[n]}' $F | sort |
  while read n c; do e=$(awk '$1=="events_read"{print $2}' $S/nights/$n/counts.txt); echo "$n $e $c"; done |
  awk '{printf "%s & %s & %s & %.1f \\\\\n", $1, $2, $3, 100*$3/$2; se+=$2; sc+=$3} END{printf "\\midrule\nall %d nights & %d & %d & %.1f \\\\\n\\bottomrule\n", NR, se, sc, 100*sc/se}' > $out; }
group 84 116 212 244 tables/tab_group1.tex; group 12 44 140 172 tables/tab_group2.tex
# together
awk 'NR>1{n=split($5,p,","); k=0; for(i=1;i<=n;i++) if(p[i]==84||p[i]==116||p[i]==212||p[i]==244) k++; if(k>0) c[k" "(n>k?"yes":"no")]++} END{for(x in c) print x, c[x]}' $F | sort -k1,1nr -k2,2 |
  awk '{printf "%d of 4 & %s & %d \\\\\n", $1, $2, $3}' > tables/tab_together.tex; echo "\\bottomrule" >> tables/tab_together.tex
# lit check: "<night> without|with a flat pixel events N: camera median amplitude > 300 ADC in M (P %); pixels > 300 ADC per event: 10% a, median b, 90% c"
grep -E 'with(out)? a flat pixel' $LIT | sed -E 's/^[0-9]+ +//' | awk '{w=($1=="without")?"without a flat pixel":"with a flat pixel";
  for(i=1;i<=NF;i++){ if($i=="events") ev=$(i+1); if($i=="in") m=$(i+1); if($i=="median") md=$(i+1); if($i=="10%") p10=$(i+1); if($i=="90%") p90=$(i+1) }
  gsub(",","",md); gsub(",","",p10); printf "%s & %d & %d (%.1f\\,\\%%) & %s & %s & %s \\\\\n", w, ev, m, 100*m/ev, p10, md, p90}' > tables/tab_lit.tex
echo "\\bottomrule" >> tables/tab_lit.tex
[ "$(grep -c '\\\\$' tables/tab_lit.tex)" = 2 ] || { echo "make_tables: lit table rows != 2"; cat tables/tab_lit.tex; exit 1; }
# combinations >= 10 events
sed -n '/== flat-pixel combinations/,/== per night/p' $SUM | awk '$1 ~ /^[0-9]+$/ && $1>=10{c=$5; gsub(",",", ",c); printf "%s & %d & %d & %s & %s \\\\\n", c, $1, $2, $3, $4}' > tables/tab_combos.tex
echo "\\bottomrule" >> tables/tab_combos.tex
echo "make_tables: wrote $(ls tables/*.tex | wc -l) tables"
