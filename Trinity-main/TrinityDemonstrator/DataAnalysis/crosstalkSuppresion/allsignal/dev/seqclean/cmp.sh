#!/bin/bash
# cmp.sh <new dir> <reference dir>: per event in <new dir>, summary.txt non-# lines + camera_pe.txt + pixels.txt + rounds.txt vs the reference
N=$1; O=$2; same=0; diff=0
for d in $N/event_*; do e=$(basename $d); bad=""
  cmp -s <(grep -v '^#' $d/summary.txt) <(grep -v '^#' $O/$e/summary.txt) || bad="$bad summary"
  for f in camera_pe.txt pixels.txt rounds.txt; do cmp -s <(grep -v '^#' $d/$f) <(grep -v '^#' $O/$e/$f) || bad="$bad ${f%.txt}"; done
  if [ -z "$bad" ]; then same=$((same+1)); else diff=$((diff+1)); echo "DIFF $e:$bad"; fi; done
echo "$same same, $diff differ ($N vs $O)"
