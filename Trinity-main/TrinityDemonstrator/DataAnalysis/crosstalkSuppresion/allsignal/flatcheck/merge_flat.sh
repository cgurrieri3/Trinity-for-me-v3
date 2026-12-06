#!/bin/bash
# merge_flat.sh [SCAN] (allsignal/flatcheck, 2026-11-17): the per-night flatScan.C outputs -> the lists and the summary.
#   <SCAN>/all_events_flat.txt   EVERY event with >= 1 flat pixel (rms of samples 0-99 < 3 ADC): night file entry n_flat flat_pixels n_out out_pixels flatstate
#   <SCAN>/all_events_out.txt    EVERY event with >= 1 pixel whose pedestal (mean 0-99) is outside 3000-4100 ADC (same columns)
#   <SCAN>/summary.txt           totals, per channel, flat-pixel combinations, per night (time line), out-of-range pixel classes
SCAN=${1:-scan_full}
cd "$(dirname "$(readlink -f "$0")")"
N=$(ls -d $SCAN/nights/*/ 2>/dev/null | grep -v '\.tmp/$' | sort)
[ -n "$N" ] || { echo "no nights in $SCAN"; exit 1; }
HDR="# night file entry n_flat flat_pixels n_out out_pixels flatstate   (flat = rms of samples 0-99 < 3 ADC; out = pedestal = mean of samples 0-99 outside 3000-4100 ADC; flatstate = scan's 20-channel count, >= 15 = 'f_flat' state); flatScan.C, merge_flat.sh $(date '+%F %T')"
{ echo "$HDR"; for d in $N; do awk 'NR>1 && $4>0{print $1, $2, $3, $4, $7, $5, $8, $6}' $d/events.txt; done; } > $SCAN/all_events_flat.txt
{ echo "$HDR"; for d in $N; do awk 'NR>1 && $5>0{print $1, $2, $3, $4, $7, $5, $8, $6}' $d/events.txt; done; } > $SCAN/all_events_out.txt
{
  echo "# merge_flat.sh $(date '+%F %T'): $SCAN, $(echo "$N" | wc -l) nights"
  echo "== totals"
  cat $SCAN/nights/*/counts.txt | grep -v '^#' | awk '{a[$1]+=$2; if(!($1 in o)){o[$1]=++n; k[n]=$1}} END{for(i=1;i<=n;i++) print k[i], a[k[i]]}'
  echo "== per channel (events flat, events out) - all nights"
  cat $SCAN/nights/*/per_channel.txt | grep -v '^#' | awk '{f[$1]+=$2; o[$1]+=$3} END{for(c in f) print c, f[c], o[c]}' | sort -n | awk '{printf "pixel %3d (SIAB %2d, index %2d): flat %8d  out %8d\n", $1, int($1/16), $1%16, $2, $3}'
  echo "== flat-pixel combinations (events, nights, first night, last night)"
  awk 'NR>1{c[$5]++; if(!(($5,$1) in s)){s[$5,$1]=1; nn[$5]++}; if(!($5 in fn) || $1<fn[$5]) fn[$5]=$1; if($1>ln[$5]) ln[$5]=$1} END{for(k in c) print c[k], nn[k], fn[k], ln[k], k}' $SCAN/all_events_flat.txt | sort -rn | head -40
  echo "== per night: events read, events with flat, with out, flatstate>=15"
  for d in $N; do n=$(basename $d); awk -v n=$n '{a[$1]=$2} END{printf "%s %d %d %d %d\n", n, a["events_read"], a["events_with_flat"], a["events_with_out"], a["events_flatstate_ge15"]}' $d/counts.txt; done
  echo "== out-of-range pixels: rms of samples 0-99 (ADC) and pedestal (ADC), quantiles 0 / 10 / 50 / 90 / 100 %"
  for col in 6 5; do cat $SCAN/nights/*/pixels.txt | awk -v c=$col 'NR>0 && $1 !~ /^#/ && $10 != "flat" {print $c}' | sort -g | awk -v c=$col '{v[NR]=$1} END{if(NR) printf "%s n %d: %g %g %g %g %g\n", (c==6?"rms0_99":"pedestal"), NR, v[1], v[int(NR*0.1)+1], v[int(NR*0.5)+1], v[int(NR*0.9)+1], v[NR]}'; done
  echo "== flat pixels: whole-trace rms (ADC) and max-min (ADC), quantiles 0 / 10 / 50 / 90 / 100 %"
  cat $SCAN/nights/*/pixels.txt | awk '$1 !~ /^#/ && $10 == "flat" {print $7, $9-$8}' > $SCAN/.flatq
  for col in 1 2; do sort -g -k$col $SCAN/.flatq | awk -v c=$col '{v[NR]=$c} END{if(NR) printf "%s n %d: %g %g %g %g %g\n", (c==1?"rms_all":"max-min"), NR, v[1], v[int(NR*0.1)+1], v[int(NR*0.5)+1], v[int(NR*0.9)+1], v[NR]}'; done; rm -f $SCAN/.flatq
} > $SCAN/summary.txt
echo "wrote $SCAN/all_events_flat.txt ($(($(wc -l < $SCAN/all_events_flat.txt)-1)) events), all_events_out.txt ($(($(wc -l < $SCAN/all_events_out.txt)-1)) events), summary.txt"
