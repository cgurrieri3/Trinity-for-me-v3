#!/bin/bash
# compare.sh (2026-11-12, Part 1 of plan continuring-to-work-in-enumerated-quasar): per event of examples_contshift/grid vs pages_v4:
# converged, rounds, delta_S, delta_Q (+ sigma), K, K_Q, rms after (SIAB, quadrant) and the own noise. Columns read by name from the header.
cd "$(dirname "$(readlink -f "$0")")/.."; NEW=${1:-examples_contshift/grid}; REF=${2:-pages_v4}   # compare.sh [new folder] [reference folder]
printf "%-28s %s %-9s %-7s %-12s %-12s %-15s %-15s %-15s %-15s %s\n" label N "conv(4->g)" "rnd" "dS(4->g)" "dQ(4->g)" "K(4->g)" "K_Q(4->g)" "SIABrms(4->g)" "quadrms(4->g)" "noise S/Q  sigma_dS/dQ"
for N in 2 3 4 5; do G=$NEW/primary$N/index.txt; O=$REF/primary$N/index.txt; [ -f $G ] || continue
  awk 'NR==FNR{ if(FNR==1){for(i=2;i<=NF;i++) o[$i]=i-1; next} if(/^#/) next; for(k in o) old[$2,k]=$(o[k]); next }
       FNR==1{for(i=2;i<=NF;i++) g[$i]=i-1; next} /^#/{next}
       { l=$2; printf "%-28s %s %s->%s       %2d->%-3d %6s->%-6s %6s->%-6s  %.3f->%.3f %.3f->%.3f %5.1f->%5.1f %5.1f->%5.1f  %4.1f/%4.1f  %.3f/%.3f\n",
           l, $(g["N"]), old[l,"converged"], $(g["converged"]), old[l,"rounds"], $(g["rounds"]), old[l,"dS"], $(g["dS"]), old[l,"dQ"], $(g["dQ"]),
           old[l,"K"], $(g["K"]), old[l,"quadK_diag"], $(g["quadK_diag"]), old[l,"siab_rms_after_ADC"], $(g["siab_rms_after_ADC"]),
           old[l,"quad_rms_after_ADC"], $(g["quad_rms_after_ADC"]), $(g["siab_noise_ADC"]), $(g["quad_noise_ADC"]), $(g["sigma_dS_samples"]), $(g["sigma_dQ_samples"]) }' $O $G
done
