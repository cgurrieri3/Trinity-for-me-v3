#!/bin/bash
# run_test.sh <event list> <out folder> [workers]  (2026-11-24, TEST ONLY): noFallbackTest.C on the list, round-robin chunks, one root per chunk.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
EV=$1; OUT=$2; W=${3:-6}
[ -f "$EV" ] && [ -n "$OUT" ] || { echo "usage: run_test.sh <event list> <out folder> [workers]"; exit 1; }
[ -e "$OUT" ] && { echo "$OUT exists - give a new folder"; exit 1; }
klist -s 2>/dev/null || { echo "no valid Kerberos ticket"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
MD=/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output
LIB=$XT_ROOT/library/CrosstalkTemplates_v1.root
mkdir -p "$OUT/work"; cp -p "$EV" "$OUT/work/eventlist_input.txt"
echo "$(date '+%F %T') $(wc -l < "$EV") events, $W workers; md5 CrosstalkRemoval.h(test) $(md5sum CrosstalkRemoval.h | cut -c1-8) master $(md5sum ../../CrosstalkRemoval.h | cut -c1-8) fitNsource.h $(md5sum ../../../multiprimary/fitNsource.h | cut -c1-8) noFallbackTest.C $(md5sum noFallbackTest.C | cut -c1-8); AS env: $(env | grep '^AS_' | tr '\n' ' ')" > "$OUT/settings.txt"
for ((k = 0; k < W; k++)); do awk -v W=$W -v k=$k '!/^#/ && NF >= 3 && (NR - 1) % W == k' "$EV" | sort -k1,1 -k2,2 -k3,3n > "$OUT/work/chunk_$k"; done
for ((k = 0; k < W; k++)); do mkdir -p "$OUT/work/build_$k"
  ( nice -n 10 apptainer exec --bind $BINDS "$RE" root -l -b -q \
      -e 'gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so")' \
      -e "gSystem->SetBuildDir(\"$OUT/work/build_$k\", kTRUE)" \
      -e ".x noFallbackTest.C+(\"$OUT/work/chunk_$k\",\"$MD\",\"$LIB\")" 2>&1 | grep -v '^Info in' > "$OUT/work/chunk_$k.log" ) &
done
wait
cat "$OUT"/work/chunk_*.log | grep '^EV ' | sort > "$OUT/ev.txt"; cat "$OUT"/work/chunk_*.log | grep '^CMP ' | sort > "$OUT/cmp.txt"
grep -h -i 'error\|MISSING\|cannot' "$OUT"/work/chunk_*.log > "$OUT/errors.txt"
echo "$(date '+%F %T') done: $(wc -l < "$OUT/cmp.txt") CMP lines, $(wc -l < "$OUT/errors.txt") error lines" | tee -a "$OUT/settings.txt"; touch "$OUT/DONE"
