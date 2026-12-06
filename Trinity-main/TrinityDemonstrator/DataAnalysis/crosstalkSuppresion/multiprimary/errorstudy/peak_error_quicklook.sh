#!/bin/bash
# peak_error_quicklook.sh (Opus, 2026-11-09 23:5x): error of the corrected peaks when crosstalk-only secondaries are KEPT (pages_v4, no dropping)
# instead of dropped (pages_v3_iter, MP_ITERDROP=1, kept only for this). Events = those where the iter run removed >= 1 secondary.
# Per source pixel kept in both runs: peak = peak_after_ADC of summary.txt's per-pixel block (col 8: largest corrected signal in samples
# 230-250, applytemplatesNsource.C "# per pixel" line), saturated flag = col 3 of the primary/secondary lines; noise = col 9 (pedestal rms).
# rel = |peak_v4 - peak_iter| / peak_iter. Output: errorstudy/peak_error_quicklook.txt. Quick look only; the full study is step 5.
cd "$(dirname "$(readlink -f "$0")")/.." && export LC_ALL=C; W=errorstudy/work_quicklook; mkdir -p $W
for o in pages_v4 pages_v3_iter; do find $o -mindepth 3 -maxdepth 3 -name summary.txt | xargs awk 'FNR==1{split(FILENAME,a,"/"); lab=a[3]; sub("event_","",lab); delete role; delete sat}
  $1=="primary"||$1=="secondary"{role[$2]=$1; sat[$2]=$3} $1~/^[0-9]+$/ && $2=="source"{print lab"_"$1, role[$1], sat[$1], $8, $9}' | sort > $W/$o.pk
  awk '{l=$1; sub(/_[0-9]+$/,"",l); n[l]++} END{for(l in n) print l, n[l]}' $W/$o.pk | sort > $W/n_$o; done
join $W/n_pages_v4 $W/n_pages_v3_iter | awk '$2!=$3{print $1}' > $W/changed
join $W/pages_v4.pk $W/pages_v3_iter.pk | awk -v F=$W/changed 'BEGIN{while((getline x < F)>0) ch[x]=1} {l=$1; sub(/_[0-9]+$/,"",l); if(!(l in ch)) next;
  d=$4-$8; print ($2=="primary"?"primary":"secondary"), $3, (d/$8<0?-d/$8:d/$8), (d<0?-d:d), (d<0?-d:d)/$5, $4, $8, $1}' > $W/pairs
{ echo "# $(date '+%F %T') peak_error_quicklook.sh: events v4 $(wc -l < $W/n_pages_v4), iter $(wc -l < $W/n_pages_v3_iter), with >= 1 secondary removed $(wc -l < $W/changed); source pixels kept in both $(wc -l < $W/pairs)"
  echo "# group n | rel = |peak_kept - peak_dropped|/peak_dropped: median 95% max | n > 5% | n > 10% | max |dPeak| ADC | max |dPeak|/noise"
  for g in "primary 0 0" "primary 1 0" "secondary 0 0" "secondary 0 482" "secondary 0 1000" "secondary 0 2000"; do set -- $g
    awk -v R=$1 -v SA=$2 -v T=$3 '$1==R && $2==SA && $7>=T' $W/pairs | sort -k3,3g | awk -v L="$1 sat=$2 peak_dropped>=$3ADC" '{r[NR]=$3; if($3>0.05)f++; if($3>0.10)o++; if($4>md)md=$4; if($5>ms)ms=$5; n=NR}
      END{if(n) printf "%-36s %4d | %.4f %.4f %.4f | %d | %d | %.1f | %.1f\n", L, n, r[int((n+1)/2)], r[int(0.95*n)], r[n], f, o, md, ms; else print L, "none"}'; done
  echo "# the 3 largest rel per group (rel, |dPeak| ADC, peak_kept, peak_dropped, label_pixel):"
  for R in primary secondary; do awk -v R=$R '$1==R' $W/pairs | sort -k3,3g | tail -3 | awk '{printf "  %s %.4f %.1f %.1f %.1f %s\n", $1, $3, $4, $6, $7, $8}'; done; } > errorstudy/peak_error_quicklook.txt
cat errorstudy/peak_error_quicklook.txt
