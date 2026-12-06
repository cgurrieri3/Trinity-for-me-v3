#!/bin/bash
# check_stops.sh <run with AS_CYCLESTOP 1> <same events, AS_CYCLESTOP 0>   (2026-11-23, user: "i want to ensure it is only happening on the
# proper events")
# For every 2-CYCLE STOP in the first run, the SAME fit (event, SIAB stage or quadrant step) in the second run: did it run to the round cap
# without converging (a real flip-flop: the stop only cut rounds that change nothing), or did it converge later (the stop cut a fit that
# would have settled)? "same_before" = every round line of that fit up to the stop round is identical in both runs (then the comparison is
# exact; a stop after an earlier stop of the same event can start from a different place).
# Output: one row per stop + a summary. Caps: SIAB stage 20 rounds (AS_MAXROUNDS), quadrant step 5 (AS_MAXQROUNDS).
ON=${1:?usage: check_stops.sh <run on> <run off>}; OFF=${2:?}
echo "# check_stops.sh $(date '+%F %T'): stops in $ON vs the same fit in $OFF"
echo "# event fit stop_round K_kept_pair off_last_round off_end same_before off_K_last2"
for f in "$ON"/event_*/rounds.txt; do
  ev=$(basename "$(dirname "$f")"); g="$OFF/$ev/rounds.txt"; [ -f "$g" ] || continue
  grep -E '2-CYCLE STOP at round' "$f" | while read -r line; do
    r=$(echo "$line" | sed -E 's/.*STOP at round ([0-9]+).*/\1/'); kk=$(echo "$line" | sed -E 's/.* K ([0-9.\/-]+),.*/\1/')
    if [[ "$line" =~ ^(S[0-9]+)\ \(stage\ ([0-9]+/[0-9]+)\) ]]; then fit="${BASH_REMATCH[1]} stage ${BASH_REMATCH[2]}"; cap=20
      pat="^${BASH_REMATCH[1]} stage ${BASH_REMATCH[2]} round "
    else q=$(echo "$line" | awk '{print $1}'); fit="$q quad"; cap=5; pat="^$q round "; fi
    last=$(grep -E "$pat[0-9]+:" "$g" | tail -1 | sed -E "s/.* round ([0-9]+):.*/\1/")
    end=$([ -z "$last" ] && echo none || { [ "$last" -ge $cap ] && echo cap || echo converged; })
    same=$(diff <(grep -E "$pat[0-9]+:" "$f" | head -$r) <(grep -E "$pat[0-9]+:" "$g" | head -$r) > /dev/null && echo yes || echo no)
    k2=$(grep -E "$pat[0-9]+:" "$g" | tail -2 | sed -E 's/.*-> K ([0-9.-]+).*/\1/; s/.*K_Q ([0-9.-]+).*/\1/' | paste -sd/)
    echo "$ev ${fit// /_} $r $kk ${last:-0} $end $same $k2"
  done
done > /tmp/check_stops_$$.txt
cat /tmp/check_stops_$$.txt
awk '{n++; e[$6]++; if($7 == "yes"){ s++; es[$6]++ }} END {printf "# %d stops: off run ended at the cap %d, converged %d (other %d); exact comparisons (same rounds before the stop) %d: cap %d, converged %d\n",
     n, e["cap"], e["converged"], n - e["cap"] - e["converged"], s, es["cap"], es["converged"]}' /tmp/check_stops_$$.txt
rm -f /tmp/check_stops_$$.txt
