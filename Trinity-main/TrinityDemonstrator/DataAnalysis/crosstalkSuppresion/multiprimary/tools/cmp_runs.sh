#!/bin/bash
# cmp_runs.sh <new folder with event_*> <old folder with event_*> : summary.txt + camera_pe.txt identical apart from the run date in line 1
NEW=$1; OLD=$2; same=0; tot=0
strip(){ sed -E '1s/applytemplatesNsource\.C [0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2}\./applytemplatesNsource.C DATE./' "$1"; }
for d in $NEW/event_*; do l=$(basename $d); for f in summary.txt camera_pe.txt; do tot=$((tot+1))
  if cmp -s <(strip $d/$f) <(strip $OLD/$l/$f); then same=$((same+1)); else echo "DIFF $l/$f"; diff <(strip $d/$f) <(strip $OLD/$l/$f) | head -4 | cut -c1-200; fi; done; done
echo "$same/$tot files identical (run date in line 1 ignored): $NEW vs $OLD"
