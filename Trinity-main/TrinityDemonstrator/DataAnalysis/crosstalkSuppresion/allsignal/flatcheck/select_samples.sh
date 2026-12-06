#!/bin/bash
# select_samples.sh [SCAN] (allsignal/flatcheck, 2026-11-20): sample events with flat pixels for Writeup/FlatPixelSamples (not hand-picked):
#   group 1 = flat pixels exactly 84,116,212,244: 4 nights spread evenly over its nights (first, 1/3, 2/3, last)
#   group 2 = flat pixels exactly 12,44,140,172:  3 nights (first, middle, last)
#   single  = the 6 most frequent one-pixel flat combinations: 1 night each (the middle one of its nights)
# Within a night the event is the median entry of the first file holding that combination (the select_examples.sh rule).
# -> samples_flat_list.txt "night file entry label" (label = group_combo_nightIndex/nNights_events), read by run_plotFlat.sh.
SCAN=${1:-scan_full}
cd "$(dirname "$(readlink -f "$0")")"
F=$SCAN/all_events_flat.txt; [ -s $F ] || { echo "no $F"; exit 1; }
OUT=samples_flat_list.txt
pick(){ # pick <combo> <night> -> "night file entry" of the median entry of the first file of that night with exactly that combo
  awk -v k="$1" -v n="$2" 'NR>1 && $1==n && $5==k' $F | awk 'NR==1{f=$2} $2==f{r[++m]=$1" "$2" "$3} END{print r[int((m+1)/2)]}'; }
spread(){ # spread <combo> <k> <name> -> k evenly spaced nights of the combo
  local combo=$1 k=$2 name=$3
  local nights=($(awk -v c="$combo" 'NR>1 && $5==c{print $1}' $F | sort -u)); local n=${#nights[@]}
  local ev=$(awk -v c="$combo" 'NR>1 && $5==c' $F | wc -l)
  local last=-1
  for ((j=0; j<k; j++)); do
    if [ $k -eq 1 ]; then i=$(( (n-1)/2 )); else i=$(awk -v j=$j -v n=$n -v k=$k 'BEGIN{printf "%d", j*(n-1)/(k-1) + 0.5}'); fi
    [ $i -eq $last ] && continue; last=$i
    echo "$(pick $combo ${nights[$i]}) ${name}_flat_${combo}_night$((i+1))of${n}_${ev}events"
  done; }
{ echo "# night file entry label - select_samples.sh $(date '+%F %T') from $F"
  spread 84,116,212,244 4 group1
  spread 12,44,140,172 3 group2
  awk 'NR>1 && $4==1{c[$5]++} END{for(k in c) print c[k], k}' $F | sort -k1,1rn -k2,2n | head -6 | while read cnt px; do spread $px 1 single; done
} > $OUT
echo "select_samples: $(grep -vc '^#' $OUT) events -> $PWD/$OUT"; cat $OUT
