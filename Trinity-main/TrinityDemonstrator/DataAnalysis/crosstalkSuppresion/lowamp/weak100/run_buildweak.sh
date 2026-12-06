#!/usr/bin/env bash
# run_buildweak.sh <nightlist> [workers] [tag]  (2026-11-25) - buildweak.C over the nights' files, all 256 sources, then hadd.
# Container, binds, ExACT setup and the night sharing = ../run_lowamp.sh scan. Needs a Kerberos ticket (/projects).
# Output out/build_<tag>/: parts/wNN/{sums.root,counts.txt} (KEPT: disjoint night groups = the split-half check), sums.root (hadd),
# counts_parts.txt. Logs logs/build_<tag>_wNN.log. Run detached (setsid nohup).
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
set -u
NL=$(readlink -f "$1"); W=${2:-8}; TAG=${3:-$(basename "$1" .txt)}
cd "$(dirname "$(readlink -f "$0")")"
export TMPDIR=$XT_TMP APPTAINER_TMPDIR=$XT_TMP; mkdir -p $TMPDIR
unset SINGULARITY_BIND APPTAINER_BIND SINGULARITY_BINDPATH APPTAINER_BINDPATH
RE=$XT_SIF
BINDS=$XT_BINDS,/tmp:/tmp
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
LISTS=$XT_ROOT/templates/lists
klist -s 2>/dev/null || { echo "no valid Kerberos ticket (kinit first)" >&2; exit 1; }
OUT=out/build_$TAG; [ -e $OUT ] && { echo "$OUT exists - give a new tag" >&2; exit 1; }
mkdir -p $OUT/parts logs
export RE BINDS SETUP
rm -f buildweak_C.so
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->CompileMacro("buildweak.C", "kO")' > logs/compile_buildweak.log 2>&1
[ -f buildweak_C.so ] || { cat logs/compile_buildweak.log; exit 1; }
for n in $(grep -v '^#' "$NL"); do [ -f $LISTS/$n.txt ] || { echo "missing $LISTS/$n.txt" >&2; exit 1; }; echo "$(wc -l < $LISTS/$n.txt) $n"; done | sort -rn |
  awk -v W=$W -v O=$OUT/parts '{ b = 0; for(i = 1; i < W; i++) if(load[i] < load[b]) b = i; load[b] += $1; printf "%s\n", $2 >> sprintf("%s/w%02d.nights", O, b) }
                               END { for(i = 0; i < W; i++) printf "worker %02d: %d files\n", i, load[i] }'
for f in $OUT/parts/w*.nights; do w=$(basename $f .nights); : > $OUT/parts/$w.list; for n in $(cat $f); do cat $LISTS/$n.txt >> $OUT/parts/$w.list; done; done
echo "$(date '+%F %T') run_buildweak.sh $NL workers $W -> $OUT md5 buildweak.C $(md5sum buildweak.C | cut -c1-8) lowampstack_47e68662.C $(md5sum lowampstack_47e68662.C | cut -c1-8)" | tee -a logs/runs.txt
for f in $OUT/parts/w*.list; do basename $f .list; done |
  xargs -P "$W" -I{} bash -c 'nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e "gSystem->Load(\"buildweak_C.so\")" -e "buildweak(\"'$OUT'/parts/{}.list\",\"'$OUT'/parts/{}\")" 2>&1 | grep -v "does not exist" > logs/build_'$TAG'_{}.log; echo "$(date "+%T") {}: $(grep "^done" logs/build_'$TAG'_{}.log)"'
apptainer exec --bind $BINDS "$RE" hadd -f $OUT/sums.root $OUT/parts/w*/sums.root > logs/build_${TAG}_hadd.log 2>&1 || { tail logs/build_${TAG}_hadd.log; exit 1; }
for d in $OUT/parts/w*/; do echo "## $(basename $d) nights: $(tr '\n' ' ' < $OUT/parts/$(basename $d).nights)"; cat $d/counts.txt; done > $OUT/counts_parts.txt
echo "$(date '+%F %T') build $TAG done" | tee -a logs/runs.txt
date > $OUT/DONE
