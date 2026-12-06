#!/bin/bash
# select_examples.sh [SCAN] (allsignal/flatcheck, 2026-11-17): example events for the pages, chosen to show the variety:
#   flat: for each flat-pixel combination (most frequent first, up to 8 combinations) its first and its last night (one event each);
#   out : for each of the 6 pixels most often out of range (pedestal outside 3000-4100, not flat) one event, middle of its nights.
# Within a night the event is the median entry of the first file holding one (not hand-picked). -> <SCAN>/examples_flat.txt, examples_out.txt
SCAN=${1:-scan_full}
cd "$(dirname "$(readlink -f "$0")")"
F=$SCAN/all_events_flat.txt; O=$SCAN/all_events_out.txt
[ -f $F ] && [ -f $O ] || { echo "run merge_flat.sh first"; exit 1; }
pick(){ # pick <file> <awk condition on a row> <night> -> the median entry of the first file of that night
  awk -v n="$3" "NR>1 && \$1==n && ($2)" $1 | awk 'NR==1{f=$2} $2==f{r[++k]=$0} END{print r[int((k+1)/2)]}'; }
{ echo "# night file entry label - select_examples.sh $(date '+%F %T')"
  awk 'NR>1{c[$5]++} END{for(k in c) print c[k], k}' $F | sort -rn | head -8 | while read cnt combo; do
    nights=$(awk -v k="$combo" 'NR>1 && $5==k{print $1}' $F | sort -u)
    for n in $(echo "$nights" | head -1) $(echo "$nights" | tail -1); do
      r=$(pick $F "\$5==\"$combo\"" $n); echo "$r" | awk -v k="$combo" -v c=$cnt '{print $1, $2, $3, "flat_" k "_(" c "_events)"}'; done | sort -u
  done; } > $SCAN/examples_flat.txt
{ echo "# night file entry label - select_examples.sh $(date '+%F %T')"
  awk 'NR>1 && $4==0{n=split($7,p,","); for(i=1;i<=n;i++) c[p[i]]++} END{for(k in c) print c[k], k}' $O | sort -rn | head -6 | while read cnt px; do
    nights=$(awk -v p=$px 'NR>1 && $4==0 && (","$7",") ~ (","p",") {print $1}' $O | sort -u); nn=$(echo "$nights" | wc -l)
    n=$(echo "$nights" | sed -n "$(( (nn+1)/2 ))p")
    r=$(pick $O "\$4==0 && (\",\"\$7\",\") ~ \",$px,\"" $n); echo "$r" | awk -v p=$px -v c=$cnt '{print $1, $2, $3, "out_pixel" p "_(" c "_events)"}'
  done; } > $SCAN/examples_out.txt
echo "examples: flat $(($(wc -l < $SCAN/examples_flat.txt)-1)), out $(($(wc -l < $SCAN/examples_out.txt)-1))"; cat $SCAN/examples_flat.txt $SCAN/examples_out.txt
