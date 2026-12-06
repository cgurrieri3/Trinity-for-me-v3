#!/bin/bash
# make_devset.sh (allsignal/lists, 2026-11-15; plan i-have-updates-on-dreamy-rain step 1.4 "dev set"): the dev-set event list for R5.
# Output lists/devset.txt: "night file entry group" (applyAllSignal.C reads the first three columns). Every event must be stored in
# ../scan_all/nights/<night>/events.root (stored column 44 > 0 of candidates.txt); a missing one is reported, not replaced.
# Groups (plan 1.4):
#   v5ex      6  pages_v5 examples (multiprimary/examples_srclabels/work/events.txt, primary2-5)
#   ms482/200 9+9 multisiab step 3.3 examples (multisiab/examples_482.txt, examples_200.txt)
#   lone      10 lone sources < 900 ADC (multisiab/lone_sources/events.txt, DECISIONS 75)
#   E214      1  the all-flat corrected event (errorstudy/flat_traces.txt)
#   flipflop  3  delta_S cycles not converged in pages_v4 (multiprimary/errorstudy/nonconv/events.txt, DECISIONS 59)
#   hled_bright 5 flasher examples removed by the camera mean (stored bit 256), 44 V: 5 nights at the 0/25/50/75/100 % points of their camera mean
#   hled_dim  5  flasher examples removed by "every quadrant lit" only (bit 512): 1 at 42 V, 1 at 41.5 V, 3 at 44 V (25/50/75 % of camera mean)
#   trig_ne   3  trigger SIAB != brightest pixel's SIAB (trig_fallback 0, rules a-f passed, new set >= 0): first event of 3 nights with 2-20 primaries
#   trig_fb2  2  trig_fallback 2 (the cell's SIAB < 240 ADC; AS_TRIGRULE open at 1.5): first event of 2 nights with 2-20 primaries
# candidates.txt columns (scanAllSignal.C:219-225): 1 night 2 file 3 entry 5 brightest_ADC 10 cammean 11 bias_V 16 failed 33 trig_SIAB
#   34 trig_fallback 36 brightest_SIAB 37 set_new 40 nPrim 44 stored (bits; 256 / 512 = flasher examples)
cd "$(dirname "$(readlink -f "$0")")/.."
C=scan_all/nights; OUT=lists/devset.txt; TMP=$(mktemp)
cand(){ cat $C/*/candidates.txt | awk '!/^#/'; }
# label night_hhmmss_part_E<entry> -> night file entry (file from candidates.txt of that night)
fromLabel(){ local g=$1 l=$2; local n=${l:0:8} t=${l:9:6} p=${l:16:4} e=${l##*_E}; local hms="${t:0:2}:${t:2:2}:${t:4:2}"
  awk -v e=$e -v hms="T$hms." -v p="_$p.root" -v g=$g '!/^#/ && $3==e && index($2,hms) && index($2,p) {print $1, $2, $3, g; exit}' $C/$n/candidates.txt; }
{
  awk '!/^#/ && NF>=3 {print $1, $2, $3, "v5ex"}' ../multiprimary/examples_srclabels/work/events.txt
  awk '!/^#/ && NF>=3 {print $1, $2, $3, "ms482"}' ../multisiab/examples_482.txt
  awk '!/^#/ && NF>=3 {print $1, $2, $3, "ms200"}' ../multisiab/examples_200.txt
  for l in $(awk '!/^#/ {print $2}' ../multisiab/lone_sources/events.txt); do fromLabel lone $l; done
  echo "20241023 Merged_CoBo0_AsAd0_2024-10-23T04:50:12.660_0000.root 214 E214"
  awk '!/^#/ && NF>=3 {print $1, $2, $3, "flipflop"}' ../multiprimary/errorstudy/nonconv/events.txt
  # bright flashes: one per night (the night's first stored bit-256 example), 44 V; then the 0/25/50/75/100 % points in camera mean
  cand | awk '$44>0 && int($44/256)%2==1 && $11==44.0 && !seen[$1]++ {print $10, $1, $2, $3}' | sort -g > $TMP
  n=$(wc -l < $TMP); for q in 0 25 50 75 100; do k=$(( 1 + (n - 1)*q/100 )); sed -n "${k}p" $TMP | awk '{print $2, $3, $4, "hled_bright"}'; done
  cand | awk '$44>0 && int($44/512)%2==1 && $11==42.0 {print $1, $2, $3, "hled_dim_42V"; exit}'
  cand | awk '$44>0 && int($44/512)%2==1 && $11==41.5 {print $1, $2, $3, "hled_dim_41.5V"; exit}'
  cand | awk '$44>0 && int($44/512)%2==1 && $11==44.0 && !seen[$1]++ {print $10, $1, $2, $3}' | sort -g > $TMP
  n=$(wc -l < $TMP); for q in 25 50 75; do k=$(( 1 + (n - 1)*q/100 )); sed -n "${k}p" $TMP | awk '{print $2, $3, $4, "hled_dim"}'; done
  cand | awk '$44>0 && $16=="ok" && $37>=0 && $34==0 && $33!=$36 && $40>=2 && $40<=20 && !seen[$1]++ {print $1, $2, $3, "trig_ne"; if(++m==3) exit}'
  cand | awk '$44>0 && $16=="ok" && $37>=0 && $34==2 && $40>=2 && $40<=20 && !seen[$1]++ {print $1, $2, $3, "trig_fb2"; if(++m==2) exit}'
} | awk '{k = $1" "$2" "$3; if(!(k in g)){ ord[++n] = k; g[k] = $4 } else g[k] = g[k]"+"$4} END{for(i = 1; i <= n; i++) print ord[i], g[ord[i]]}' > $OUT.body   # one line per event, groups joined with +
rm -f $TMP
# check: every event stored in the scan
miss=0; while read n f e g; do awk -v f=$f -v e=$e '!/^#/ && $2==f && $3==e && $44>0 {ok=1} END{exit !ok}' $C/$n/candidates.txt || { echo "NOT STORED: $n $f $e $g"; miss=$((miss+1)); }; done < $OUT.body
{ echo "# dev set for R5 (lists/make_devset.sh, $(date '+%F %T')): night file entry group; $(wc -l < $OUT.body) events, $miss not stored in scan_all"
  cat $OUT.body; } > $OUT; rm -f $OUT.body
echo "make_devset.sh: $(grep -vc '^#' $OUT) events -> $OUT ($miss not stored)"; awk '!/^#/ {print $4}' $OUT | sort | uniq -c
