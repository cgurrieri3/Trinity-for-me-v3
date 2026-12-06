#!/bin/bash
# devset_table.sh <new dir> <old-switch dir> [event list]  (allsignal, 2026-11-15; plan i-have-updates-on-dreamy-rain 1.5 table)
# The R5 table: the PI's method (applyAllSignal.C defaults) vs the old K on the same events. Text only, from the runs' tables:
#   new:  <new>/applied_summary.txt, siabs.txt, quadrants.txt  (columns: applyAllSignal.C Append headers)
#   v5:   <old>/siabs.txt, quadrants.txt = the old switches AS_SIGNALS 0 AS_PRIMRULE 0 (482 ADC connected rule, first SIAB per quadrant,
#         == pages_v5 on one-SIAB events, R4 16/16); its N = 1 SIABs are "x 1" (K not applied)
#   482 / 200: ../multisiab/examples4p_<cut>/siabs.txt + pages_<cut>/set*/siabs.txt (+ quadrants.txt) = the 12-13 Nov multi-SIAB
#         method at that cut (step 3.3 / 3.4), where the event was run
# Writes <new>/devset_table.txt. Units: ADC, delays in samples (x 10 ns).
cd "$(dirname "$(readlink -f "$0")")"
NEW=$1; OLD=$2; EV=${3:-lists/devset.txt}; O=$NEW/devset_table.txt
[ -f $NEW/siabs.txt ] && [ -f $OLD/siabs.txt ] || { echo "usage: devset_table.sh <new dir> <old-switch dir> [event list]"; exit 1; }
MS=../multisiab
grp=$(mktemp); awk '!/^#/ { split($2, a, "T"); t = substr(a[2], 1, 8); gsub(":", "", t); n = split($2, b, "_"); p = substr(b[n], 1, 4); print $1"_"t"_"p"_E"$3, $4 }' $EV > $grp
cat $MS/examples4p_482/siabs.txt $MS/pages_482/set*/siabs.txt 2>/dev/null | awk '!/^#/' > $grp.s482
cat $MS/examples4p_200/siabs.txt $MS/pages_200/set*/siabs.txt 2>/dev/null | awk '!/^#/' > $grp.s200
cat $MS/examples4p_482/quadrants.txt $MS/pages_482/set*/quadrants.txt 2>/dev/null | awk '!/^#/' > $grp.q482
cat $MS/examples4p_200/quadrants.txt $MS/pages_200/set*/quadrants.txt 2>/dev/null | awk '!/^#/' > $grp.q200
{
echo "# devset_table.sh $(date '+%F %T'): new = $NEW (PI rule, joint K: $(tail -1 $NEW/settings.txt | grep -o 'md5.*' | cut -c1-120))"
echo "# old v5 = $OLD (AS_SIGNALS 0 AS_PRIMRULE 0, = pages_v5 method at 482 ADC); 482 / 200 = multisiab step 3.3/3.4 tables where the event was run; '-' = not there"
echo
echo "## 1. Events: trigger, primaries, convergence"
echo "# label group trig_cell trig_SIAB fallback(0 cell,1 no record,2 cell SIAB<240) brightest brightest_ADC n_SIABs n_quadrants n_primaries n_saturated n_not_converged seconds order flags"
awk 'NR==FNR{g[$1]=$2; next} !/^#/ {printf "%s %s %d %d %d P%d %.0f %d %d %d %d %d %.1f %s %s\n", $1, ($1 in g) ? g[$1] : "?", $6, $7, $8, $9, $10, $11, $12, $13, $14, $15, $16, $17, $18}' $grp $NEW/applied_summary.txt
echo
echo "## 2. SIABs with primaries: K_S new vs old (old v5: K_S of the same SIAB if it was the old first SIAB; 'x1' = N = 1, K not applied)"
echo "# label group S trig N_new K_S_new err delta_S conv stages rounds K_first K_afterQ(logged) | non-primaries: n median_A_ADC n_neg max|corr(K,A)| | rms_before->after(noise) | v5: N K_S delta | 482: N K_S delta | 200: N K_S delta"
awk -v F1=$grp -v F2=$OLD/siabs.txt -v F3=$grp.s482 -v F4=$grp.s200 'BEGIN{
    while((getline l < F1) > 0){ split(l, a, " "); g[a[1]] = a[2] }
    while((getline l < F2) > 0){ if(l ~ /^#/) continue; split(l, a, " "); k = a[1]" "a[3]; v5[k] = sprintf("%d %s %+.1f", a[6], a[19] ? sprintf("%.3f", a[12]) : "x1", a[14]) }
    while((getline l < F3) > 0){ split(l, a, " "); k = a[1]" "a[3]; m482[k] = sprintf("%d %s %+.1f", a[6], a[18] ? sprintf("%.3f", a[13]) : "x1", a[15]) }
    while((getline l < F4) > 0){ split(l, a, " "); k = a[1]" "a[3]; m200[k] = sprintf("%d %s %+.1f", a[6], a[18] ? sprintf("%.3f", a[13]) : "x1", a[15]) } }
  function F(x, f){ return (x ~ /nan/) ? "-" : sprintf(f, x) }      # nan (not computed) -> "-"
  !/^#/ { k = $1" "$3; printf "%s %s S%d %s %d %.3f %.3f %+.1f%s %s %d %d %s %s | %d %s %d %s | %s->%s(%s) | %s | %s | %s\n", $1, ($1 in g) ? g[$1] : "?", $3, $5 ? "T" : "-", $6, $12, $13, $14, $15 ? "E" : "",
          $22 ? "yes" : "NO", $20, $21, F($23, "%.3f"), F($24, "%.3f"), $26, F($27, "%.1f"), $28, F($29, "%.2f"), F($30, "%.0f"), F($31, "%.0f"), F($32, "%.0f"), (k in v5) ? v5[k] : "-", (k in m482) ? m482[k] : "-", (k in m200) ? m200[k] : "-" }' $NEW/siabs.txt
echo
echo "## 3. Quadrants: K_Q new vs old"
echo "# label group Q n_SIABs n_primaries K_Q_new err delta_Q(E = grid end) conv rounds n_receivers | quadrant pixels: n median_A_ADC n_neg max|corr| | rms_before->after(noise) of SIABs without primaries | v5: K_Q delta applied | 482: K_Q delta applied | 200: K_Q delta applied"
awk -v F1=$grp -v F2=$OLD/quadrants.txt -v F3=$grp.q482 -v F4=$grp.q200 'BEGIN{
    while((getline l < F1) > 0){ split(l, a, " "); g[a[1]] = a[2] }
    while((getline l < F2) > 0){ if(l ~ /^#/) continue; split(l, a, " "); k = a[1]" "a[2]; v5[k] = sprintf("%.3f %+.1f %d", a[5], a[7], a[12]) }
    while((getline l < F3) > 0){ split(l, a, " "); k = a[1]" "a[2]; m482[k] = sprintf("%.3f %+.1f %d", a[5], a[7], a[10]) }
    while((getline l < F4) > 0){ split(l, a, " "); k = a[1]" "a[2]; m200[k] = sprintf("%.3f %+.1f %d", a[5], a[7], a[10]) } }
  function F(x, f){ return (x ~ /nan/) ? "-" : sprintf(f, x) }
  !/^#/ { k = $1" "$2; printf "%s %s Q%d %d %d %.3f %.3f %+.1f%s %s %d %d | %d %s %d %s | %s->%s(%s) | %s | %s | %s\n", $1, ($1 in g) ? g[$1] : "?", $2, $3, $4, $5, $6, $7, $8 ? "E" : "", $15 ? "yes" : "NO", $14, $10,
          $16, F($17, "%.1f"), $18, F($19, "%.2f"), F($20, "%.0f"), F($21, "%.0f"), F($22, "%.0f"), (k in v5) ? v5[k] : "-", (k in m482) ? m482[k] : "-", (k in m200) ? m200[k] : "-" }' $NEW/quadrants.txt
echo
echo "## 4. Summary"
awk 'NR==FNR{g[$1]=$2; next} !/^#/ { c = (g[$1] ~ /hled/) ? "HLED" : "cosmic"; n[c]++; K[c, n[c]] = $12; if($15) e[c]++; if(!$22) nc[c]++; s[c] += $6 }
  END{ for(c in n){ m = n[c]; for(i = 1; i <= m; i++) v[i] = K[c, i]; for(i = 1; i <= m; i++) for(j = i + 1; j <= m; j++) if(v[j] < v[i]){ t = v[i]; v[i] = v[j]; v[j] = t }
         printf "K_S %s: %d SIABs, median %.3f (%.3f..%.3f), delta at the grid end %d, not converged %d, primaries per SIAB %.1f\n", c, m, (m % 2) ? v[(m + 1)/2] : 0.5*(v[m/2] + v[m/2 + 1]), v[1], v[m], e[c] + 0, nc[c] + 0, s[c]/m } }' $grp $NEW/siabs.txt
awk 'NR==FNR{g[$1]=$2; next} !/^#/ { c = (g[$1] ~ /hled/) ? "HLED" : "cosmic"; n[c]++; K[c, n[c]] = $5; if($8) e[c]++; if(!$15) nc[c]++ }
  END{ for(c in n){ m = n[c]; for(i = 1; i <= m; i++) v[i] = K[c, i]; for(i = 1; i <= m; i++) for(j = i + 1; j <= m; j++) if(v[j] < v[i]){ t = v[i]; v[i] = v[j]; v[j] = t }
         printf "K_Q %s: %d quadrants, median %.3f (%.3f..%.3f), delta at the grid end %d, not converged %d\n", c, m, (m % 2) ? v[(m + 1)/2] : 0.5*(v[m/2] + v[m/2 + 1]), v[1], v[m], e[c] + 0, nc[c] + 0 } }' $grp $NEW/quadrants.txt
awk '!/^#/ { n++; f[$8]++; p += $13; if($13 == 0) z++ } END{ printf "events %d: trigger fallback 0/1/2 = %d/%d/%d; primaries %d (%.1f per event); no primaries %d\n", n, f[0], f[1], f[2], p, p/n, z }' $NEW/applied_summary.txt
} > $O
rm -f $grp $grp.s482 $grp.s200 $grp.q482 $grp.q200
echo "devset_table.sh: wrote $O ($(wc -l < $O) lines)"
