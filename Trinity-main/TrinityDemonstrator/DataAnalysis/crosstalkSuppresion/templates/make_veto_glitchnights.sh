#!/bin/bash
# Phase 4, glitch rule (your decision 2026-11-04: "just remove nights when the glitch occurs only for that pixel, dont apply
# something to all nights"). A BURST NIGHT of pixel p = a night inside 20241001-20251231 where p has >= 10 narrow candidates
# (primary FWHM < 3.5 samples) per 10k events read, counting the unsaturated pool/, the saturated search pool_sat_search/ and
# p's own AllSaturated scan pools_sat_list/P<p>/ together. Every candidate of p on its burst nights (any FWHM, both chains) is
# written to veto_glitchnights.txt (veto.txt's format "<merged file> <event> <source pixel>"); no FWHM cut anywhere else.
# Events read per night: $LOGS/<night>_scan.log (pool/), $LOGS/<night>_search_sat.log (search), the larger where a night was read by both; the AllSaturated scans read only
# listed entries, so their narrow candidates are counted against the night's pool/ events read (same nights).
# Writes veto_glitchnights.txt and burst_nights.txt. Usage: ./make_veto_glitchnights.sh
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/templates; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
NF=20241001; NL=20251231; S=$(mktemp -d)
for f in $LOGS/2*_scan.log $LOGS/2*_search_sat.log; do n=$(basename $f | cut -c1-8); awk -v n=$n '/^files read:/{print n, $7}' $f; done \
  | awk '{if($2>e[$1]) e[$1]=$2} END{for(n in e) print n, e[n]}' > $S/events_read.txt
{ for d in pool/2*/ pool_sat_search/2*/ pools_sat_list/P*/pool/2*/; do n=$(basename $d); [ $n -ge $NF ] && [ $n -le $NL ] || continue
    [ -f $d/crosstalk_checks.txt ] && awk -v n=$n -v d=$d '!/^#/{print n, $5, $15, $2, $4, d}' $d/crosstalk_checks.txt; done; } > $S/cands.txt
# narrow per (pixel, night); a pixel's AllSaturated rows are also in pools_sat_list of OTHER pixels only if listed there, so de-duplicate on file+event+pixel
sort -u -k4,4 -k5,5 -k2,2 $S/cands.txt > $S/cands_u.txt
awk 'FNR==NR{e[$1]=$2; next} $3<3.5{n[$2" "$1]++} END{for(k in n){split(k,a," "); if(e[a[2]]>0 && n[k]*1e4/e[a[2]]>=10) print a[1], a[2], n[k], e[a[2]], n[k]*1e4/e[a[2]]}}' \
  $S/events_read.txt $S/cands_u.txt | sort -k1,1n -k2,2 > $S/burst.txt
{ echo "# burst nights (make_veto_glitchnights.sh, $(date '+%F %T')): pixel night narrow_candidates events_read narrow_per_10k"; cat $S/burst.txt; } > burst_nights.txt
{ echo "# Glitch burst-night veto (make_veto_glitchnights.sh, $(date '+%F %T')): every candidate of a pixel on one of its burst nights (burst_nights.txt)."
  echo "# <merged file> <event> <source pixel>"
  awk 'FNR==NR{b[$1" "$2]=1; next} ($2" "$1) in b {print $4, $5, $2}' $S/burst.txt $S/cands_u.txt | sort -u; } > veto_glitchnights.txt
echo "burst nights: $(wc -l < $S/burst.txt) (pixels: $(awk '{print $1}' $S/burst.txt | sort -u | tr '\n' ' ')); vetoed candidates: $(grep -vc '^#' veto_glitchnights.txt)"
rm -rf $S
