#!/bin/bash
# analyze.sh <base run (AS_CYCLESTOP 0)> <new run>  (2026-11-20, DECISIONS 110): what the 2-cycle stop did on the same events.
# Sources: each event's rounds.txt ("2-CYCLE STOP" / "2-cycle test at the round cap" lines, CrosstalkRemoval.h CycleText), the tables
# siabs.txt ($1 label, $3 siab, $12 K_S, $14 delta_S, $21 rounds, $22 converged), quadrants.txt ($1 label, $2 quadrant, $5 K_Q, $7 delta_Q,
# $14 rounds, $15 converged), applied_summary.txt ($15 n_not_converged, $16 seconds, $NF flags) and ../cleanprim/compare_runs.sh
# (per SIAB rms after / own noise, better / worse = lower / higher by > 0.05). K, delta in samples (0.1 sample = 1 ns); A in ADC.
B=$1; N=$2
{ [ -d "$B" ] && [ -d "$N" ]; } || { echo "usage: analyze.sh <base run> <new run>"; exit 1; }
echo "# analyze.sh $(date '+%F %T'): base $B, new $N"
grep -h "AS_CYCLESTOP" "$N"/event_*/summary.txt | head -1 | grep -o "AS_CYCLESTOP.*" | sed 's/^/# settings: /'
cat "$N"/event_*/rounds.txt | awk '
  function num(re, off,   s){ if(!match($0, re)) return -1; return substr($0, RSTART + off, RLENGTH - off) + 0 }
  /^S[0-9]+ \(stage [0-9]+\/[0-9]+\) 2-CYCLE STOP/ { split($3, a, "/"); sub(/[^0-9]+$/, "", a[2]); ns++; if(a[1] + 0 == a[2] + 0) nsl++;
      if(num("round [0-9]+ kept", 6) < num("STOP at round [0-9]+", 14)) sp++; }
  /^Q[0-3] 2-CYCLE STOP/ { nq++; if(num("round [0-9]+ kept", 6) < num("STOP at round [0-9]+", 14)) qp++ }
  /^S[0-9]+ \(stage.*2-cycle test at the round cap/ { split($3, a, "/"); sub(/[^0-9]+$/, "", a[2]); cs++; if(a[1] + 0 == a[2] + 0) csl++ }
  /^Q[0-3] 2-cycle test at the round cap/ { cq++ }
  END { printf "K_S stages stopped on a 2-cycle: %d (last stage of its SIAB: %d; round r-1 kept: %d)\n", ns, nsl, sp
        printf "K_S stages still at the 20-round cap: %d (last stage: %d)\n", cs, csl
        printf "quadrant steps stopped on a 2-cycle: %d (round r-1 kept: %d); still at the 5-round cap: %d\n", nq, qp, cq }'
for R in "$B" "$N"; do
  awk -v r=$(basename $R) '!/^#/{n++; t += $21; nc += ($22 == 0)} END{printf "%s siabs.txt: %d SIABs, %d rounds in all, converged 0: %d\n", r, n, t, nc}' $R/siabs.txt
  awk -v r=$(basename $R) '!/^#/{n++; t += $14; nc += ($15 == 0)} END{printf "%s quadrants.txt: %d quadrants, %d rounds in all, converged 0: %d\n", r, n, t, nc}' $R/quadrants.txt
  awk -v r=$(basename $R) '!/^#/{s += $16; nc += $15; f = $NF; c += gsub(/_2cycle_stop/, "", f)} END{printf "%s applied_summary.txt: n_not_converged %d, _2cycle_stop flags %d, model seconds %.0f\n", r, nc, c, s}' $R/applied_summary.txt
done
echo "# fits whose result changed (base -> new): label  S<siab> or Q<quadrant>  K  delta  rounds  converged"
awk 'FNR == 1 { f++ } /^#/ { next } f == 1 { k = $1 " S" $3; K[k] = $12; D[k] = $14; R[k] = $21; C[k] = $22; next }
     { k = $1 " S" $3; if(K[k] != $12 || D[k] != $14) { n++; d = $12 - K[k]; ad = d < 0 ? -d : d; s += ad; if(ad > m) m = ad
         printf "  %s  K_S %s -> %s (%+.4f)  delta %s -> %s  rounds %s -> %s  conv %s -> %s\n", k, K[k], $12, d, D[k], $14, R[k], $21, C[k], $22 } }
     END { printf "# K_S changed in %d SIABs, largest |change| %.4f\n", n, m }' $B/siabs.txt $N/siabs.txt
awk 'FNR == 1 { f++ } /^#/ { next } f == 1 { k = $1 " Q" $2; K[k] = $5; D[k] = $7; R[k] = $14; C[k] = $15; next }
     { k = $1 " Q" $2; if(K[k] != $5 || D[k] != $7) { n++; d = $5 - K[k]; ad = d < 0 ? -d : d; if(ad > m) m = ad
         printf "  %s  K_Q %s -> %s (%+.4f)  delta %s -> %s  rounds %s -> %s  conv %s -> %s\n", k, K[k], $5, d, D[k], $7, R[k], $14, C[k], $15 } }
     END { printf "# K_Q changed in %d quadrants, largest |change| %.4f\n", n, m }' $B/quadrants.txt $N/quadrants.txt
bash ../cleanprim/compare_runs.sh "$B" "$N" "$N/compare_vs_$(basename $B).txt" > /dev/null
awk '!/^#/ && NF > 10 && ($NF == "same" || $NF == "better" || $NF == "worse") { c[$NF]++; n++ } END{printf "# corrected traces, per SIAB rms after / own noise (compare_runs.sh, %d SIABs): same %d, better %d, worse %d\n", n, c["same"], c["better"], c["worse"]}' "$N/compare_vs_$(basename $B).txt"
