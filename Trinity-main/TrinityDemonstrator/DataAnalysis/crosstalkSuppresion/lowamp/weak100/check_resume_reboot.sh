#!/bin/bash
# check_resume.sh: for each of the 19 units restarted after the 2026-11-27 18:02 reboot that has finished again, the rerun's
# rows must begin with the partial file's rows (all columns except sec0/sec1 = $(NF-2), $(NF-1)).
cd "$(dirname "$(readlink -f "$0")")"/lowamp/weak100/out/inj_batch250_44V_w100 || exit 1
P=partial_reboot_20261127
strip(){ grep -v '^#' "$1" | awk '{ $(NF-2) = ""; $(NF-1) = ""; print }'; }
for t in M0047 M0048 M0049 M0050 P0045 P0046 P0047 P0048 P0049 Q0046 Q0047 Q0048 Q0049 Q0050 U0045 U0046 U0047 U0048 U0049; do
  [ -e work/done/$t ] || { echo "$t not finished yet"; continue; }
  np=$(grep -vc '^#' $P/injections_$t.txt); nr=$(grep -vc '^#' injections_$t.txt)
  if diff -q <(strip $P/injections_$t.txt) <(strip injections_$t.txt | head -n $np) > /dev/null; then r=SAME; else r=DIFFERENT; fi
  sp=$(grep -vc '^#' $P/skipped_$t.txt); sr=$(grep -vc '^#' skipped_$t.txt)
  if diff -q <(grep -v '^#' $P/skipped_$t.txt) <(grep -v '^#' skipped_$t.txt | head -n $sp) > /dev/null; then s=SAME; else s=DIFFERENT; fi
  echo "$t partial rows $np, rerun rows $nr: first $np $r; skipped partial $sp / rerun $sr: $s"
done
