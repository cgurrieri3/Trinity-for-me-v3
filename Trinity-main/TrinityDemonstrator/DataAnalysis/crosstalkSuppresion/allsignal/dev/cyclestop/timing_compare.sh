#!/bin/bash
# timing_compare.sh (2026-11-23, DECISIONS 110 TIMING / 113): the 2-cycle stop off vs on, same events side by side under the same load ->
# timing_summary.txt, one "key value ..." line per number (read by Writeup/make_numbers.sh). Pairs: time300_cs0|1 (300 random every-4th
# cosmic events, cosmic300.txt), time_cs0|1 (33 cosmic dev-set events); stop checks: <on run>/check_stops.txt (check_stops.sh).
cd "$(dirname "$(readlink -f "$0")")"
for p in time300 time; do
  awk -v p=$p 'FNR==NR{if(!/^#/){s0[$1]=$16}; next} !/^#/ && ($1 in s0){n++; a+=s0[$1]; b+=$16; if($0~/2cycle_stop/){c++; ac+=s0[$1]; bc+=$16}}
    END{printf "%s events %d off_s %.0f on_s %.0f change_pct %.1f flagged_events %d flagged_off_s %.1f flagged_on_s %.1f flagged_change_pct %.0f\n", p, n, a, b, 100*(b-a)/a, c, ac, bc, (c ? 100*(bc-ac)/ac : 0)}' ${p}_cs0/applied_summary.txt ${p}_cs1/applied_summary.txt
  A=${p}_cs1/analyze_vs_cs0.txt
  rnd(){ grep -m1 "^$1 $2" $A | sed -E 's/.* ([0-9]+) rounds in all.*/\1/'; }
  so=$(rnd ${p}_cs0 siabs.txt); sn=$(rnd ${p}_cs1 siabs.txt); qo=$(rnd ${p}_cs0 quadrants.txt); qn=$(rnd ${p}_cs1 quadrants.txt)
  ks=$(grep -m1 '^K_S stages stopped' $A | sed -E 's/.*2-cycle: ([0-9]+) .*/\1/'); kc=$(grep -m1 '^K_S stages still at' $A | sed -E 's/.*cap: ([0-9]+) .*/\1/')
  qs=$(grep -m1 '^quadrant steps stopped' $A | sed -E 's/.*2-cycle: ([0-9]+) .*/\1/')
  dks=$(grep -m1 '^# K_S changed in' $A | awk '{print $5, $NF}'); dkq=$(grep -m1 '^# K_Q changed in' $A | awk '{print $5, $NF}')
  tr=$(grep -m1 '^# corrected traces' $A | sed -E 's/.*\(compare_runs.sh, ([0-9]+) SIABs\): same ([0-9]+).*/\1 \2/')
  echo "$p rounds siab_off $so siab_on $sn quad_off $qo quad_on $qn ks_stops $ks ks_at_cap $kc q_stops $qs"
  echo "$p changed ks_n ${dks% *} ks_max ${dks#* } kq_n ${dkq% *} kq_max ${dkq#* } traces_siabs ${tr% *} traces_same ${tr#* }"
done
for r in time300_cs1 time_cs1 devset_default; do
  tail -1 $r/check_stops.txt | sed -E "s/^# ([0-9]+) stops: off run ended at the cap ([0-9]+), converged ([0-9]+) \(other ([0-9]+)\); exact comparisons \(same rounds before the stop\) ([0-9]+): cap ([0-9]+), converged ([0-9]+)$/stops $r n \1 cap \2 converged \3 other \4 exact \5 exact_cap \6 exact_converged \7/"; done
