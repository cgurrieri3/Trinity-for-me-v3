#!/bin/bash
# make_candidates.sh (allsignal/cookie, 2026-11-20): candidate cookie events for cookiePlots.C, from the flat scan (../flatcheck/scan_full/
# all_events_flat.txt: every Test event with >= 1 pixel of rms < 3 ADC in samples 0-99, with flatstate = how many of the 20 cookie channels have
# rms < 3 ADC in samples 150-219). Candidates = flatstate >= 15. Order: each night's events shuffled (awk srand(SEED)), then the nights taken
# round-robin (1st event of every night, then the 2nd, ...), night order shuffled too - so a sample of the first N spreads over the nights.
# The cookie scan (cookieScan.C) is not used: it was still running; the flat scan has every Test cookie event (cookie <=> group-1 pixels
# 84,116,212,244 flat, 20250122 pilot) but no HLED entries.
SEED=${SEED:-20261120}
cd "$(dirname "$(readlink -f "$0")")"
F=../flatcheck/scan_full/all_events_flat.txt; [ -s $F ] || { echo "no $F"; exit 1; }
awk -v seed=$SEED 'BEGIN{srand(seed)} NR>1 && $8>=15{ if(!($1 in nk)) nk[$1] = rand(); print $1, $2, $3, rand(), nk[$1] }' $F |
  sort -k1,1 -k4,4g | awk '{r = ($1 == prev) ? r + 1 : 1; prev = $1; printf "%06d %.8f %s %s %s\n", r, $5, $1, $2, $3}' | sort -k1,1 -k2,2g |
  awk 'BEGIN{print "# night file entry - make_candidates.sh seed '"$SEED"' (flat scan flatstate >= 15, shuffled per night, nights round-robin)"} {print $3, $4, $5}' > candidates.txt
echo "make_candidates: $(grep -vc '^#' candidates.txt) candidates from $(grep -v '^#' candidates.txt | awk '{print $1}' | sort -u | wc -l) nights"; head -4 candidates.txt
