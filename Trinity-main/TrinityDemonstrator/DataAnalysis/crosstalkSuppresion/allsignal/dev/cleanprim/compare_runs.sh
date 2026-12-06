#!/bin/bash
# compare_runs.sh <base run> <new run> [out]  (2026-11-18, DECISIONS 104: AS_CLEANPRIM 0 vs 1 on the same events)
# Paired, per SIAB of every quadrant that holds sources in either run: mean rms_after / mean noise over the SIAB's pixels that are
# readable, receive crosstalk in both runs, and are NOT primaries in either run (the same pixel set in both runs, so a SIAB that lost
# its primaries in the new run is compared on the same pixels). Columns from each event's pixels.txt (applyAllSignal.C:121-128):
#   $1 pixel $2 siab $3 quadrant $4 role $6 readable $10 noise_ADC $21 n_own_terms $22 n_quadrant_terms $26 rms_before_ADC $27 rms_after_ADC
# Status per SIAB: P = has primaries in that run, - = none. better / worse = new rms/noise lower / higher by more than 0.05.
# Also per quadrant: K_Q, converged, from each run's quadrants.txt. Units ADC; ratios are rms/noise.
B=$1; N=$2; O=${3:-$N/compare_vs_$(basename $B).txt}
{ [ -d "$B" ] && [ -d "$N" ]; } || { echo "usage: compare_runs.sh <base run> <new run> [out]"; exit 1; }
T=$(mktemp -d)
for d in "$N"/event_*; do e=$(basename $d); [ -f "$B/$e/pixels.txt" ] && [ -f "$d/pixels.txt" ] || continue
  awk -v ev=${e#event_} 'FNR == 1 { f++ } /^#/ { next }
       f == 1 { rb[$1] = $4; tb[$1] = $21 + $22; ab[$1] = $27 }
       f == 2 { if(rb[$1] == "") next; tn = $21 + $22
                if($6 != 1 || tb[$1] == 0 || tn == 0 || $27 == "nan" || ab[$1] == "nan") next
                key = ev " " $3 " " $2
                if(rb[$1] == "source") pb[key] = 1; if($4 == "source") pn[key] = 1
                if(rb[$1] == "source" || $4 == "source") next
                n[key]++; sB[key] += $26; sA[key] += ab[$1]; sN[key] += $27; sz[key] += $10 }
       END { for(k in n) printf "%s %s %s %d %.3f %.3f %.3f %.3f\n", k, (k in pb) ? "P" : "-", (k in pn) ? "P" : "-", n[k], sB[k]/n[k], sA[k]/n[k], sN[k]/n[k], sz[k]/n[k] }' \
    "$B/$e/pixels.txt" "$d/pixels.txt"
done | sort -k1,1 -k3,3n > $T/siab.txt
{
echo "# compare_runs.sh $(date '+%F %T'): base = $B, new = $N"
echo "# per SIAB: event quadrant siab status_base status_new n_pixels rms_before rms_after_base rms_after_new noise | ratio_base ratio_new (rms_after/noise) change"
awk '{ rb = $8/$10; rn = $9/$10; d = rn - rb; c = d < -0.05 ? "better" : (d > 0.05 ? "WORSE" : "same"); printf "%s | %.3f %.3f %s\n", $0, rb, rn, c }' $T/siab.txt
echo
echo "# summary by SIAB status (base -> new): count, mean / median ratio base -> new, better / same / worse"
awk '{ rb = $8/$10; rn = $9/$10; d = rn - rb; s = $4 "->" $5; n[s]++; mb[s] += rb; mn[s] += rn; vb[s] = vb[s] " " rb; vn[s] = vn[s] " " rn
       if(d < -0.05) bt[s]++; else if(d > 0.05) w[s]++; else sm[s]++ }
     function med(str,   a, m, i, j, t){ m = split(str, a, " "); for(i = 1; i <= m; i++) for(j = i + 1; j <= m; j++) if(a[j] + 0 < a[i] + 0){ t = a[i]; a[i] = a[j]; a[j] = t }
       return m % 2 ? a[(m + 1)/2] : 0.5*(a[m/2] + a[m/2 + 1]) }
     END { for(s in n) printf "%-5s %3d SIABs: mean %.3f -> %.3f, median %.3f -> %.3f; better %d, same %d, worse %d\n", s, n[s], mb[s]/n[s], mn[s]/n[s], med(vb[s]), med(vn[s]), bt[s], sm[s], w[s] }' $T/siab.txt | sort
awk '{ rb = $8/$10; rn = $9/$10; d = rn - rb; n++; mb += rb; mn += rn; if(d < -0.05) bt++; else if(d > 0.05) w++; else sm++ }
     END { printf "all   %3d SIABs: mean %.3f -> %.3f; better %d, same %d, worse %d\n", n, mb/n, mn/n, bt, sm, w }' $T/siab.txt
echo
echo "# per quadrant: label quadrant | base: n_source_SIABs K_Q delta_Q converged rounds | new: same"
awk 'FNR == 1 { f++ } /^#/ { next } { k = $1 " " $2; v = sprintf("%s %s %s %s %s", $3, $5, $7, $15, $14) } f == 1 { b[k] = v } f == 2 { n[k] = v }
     END { for(k in n) printf "%s | %s | %s\n", k, (k in b) ? b[k] : "-", n[k]; for(k in b) if(!(k in n)) printf "%s | %s | -\n", k, b[k] }' \
    "$B/quadrants.txt" "$N/quadrants.txt" | sort
echo
echo "# quadrants not converged: base $(awk '!/^#/ && $15 == 0' "$B/quadrants.txt" | wc -l) of $(awk '!/^#/' "$B/quadrants.txt" | wc -l), new $(awk '!/^#/ && $15 == 0' "$N/quadrants.txt" | wc -l) of $(awk '!/^#/' "$N/quadrants.txt" | wc -l)"
echo "# SIABs with primaries: base $(awk '!/^#/' "$B/siabs.txt" | wc -l), new $(awk '!/^#/' "$N/siabs.txt" | wc -l); SIABs not converged: base $(awk '!/^#/ && $22 == 0' "$B/siabs.txt" | wc -l), new $(awk '!/^#/ && $22 == 0' "$N/siabs.txt" | wc -l)"
} > "$O"
rm -rf $T; echo "wrote $O"
