#!/bin/bash
# run_injectAllSignal.sh <host list "night file entry"> <outdir> [scan dir] [tag]  (2026-11-17, plan ~/.claude/plans/okay-create-a-plan-soft-reef.md):
# injectAllSignal.C (the injection test of ../CrosstalkRemoval.h) on the hosts of the list. Reads <scan dir>/nights/<night>/events.root
# (default ../scan_all) and ../../library/. Pattern = ../run_applyAllSignal.sh: code + list copied to <outdir>/build/, settings + md5s to
# <outdir>/settings.txt, refuses an <outdir> with DONE. Refuses to run unless the model is the frozen CrosstalkRemoval.h 1201fe87 (DECISIONS 92).
# Settings: INJ_* (injectAllSignal.C header) and the model's AS_* environment variables; AS_VERBOSE default 0 here.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
EV=$1; OUT=$2; SCAN=${3:-../scan_all}; TAG=${4:-}; export AS_VERBOSE=${AS_VERBOSE:-0}
{ [ -f "$EV" ] && [ -n "$OUT" ]; } || { echo "usage: run_injectAllSignal.sh <host list> <outdir> [scan dir] [tag]"; exit 1; }
[ -e "$OUT/DONE" ] && { echo "run_injectAllSignal.sh: $OUT already has DONE - give a new folder"; exit 1; }
M=$(md5sum ../CrosstalkRemoval.h | cut -c1-8); [ "$M" = 1201fe87 ] || { echo "run_injectAllSignal.sh: CrosstalkRemoval.h md5 $M, not the frozen 1201fe87 - stop"; exit 1; }
klist -s 2>/dev/null || { echo "run_injectAllSignal.sh: no valid Kerberos ticket (the container is on /projects) - kinit first"; exit 1; }
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p "$OUT/build" logs
awk '!/^#/{print $1}' "$EV" | sort -u | while read n; do f=$SCAN/nights/$n/events.root; [ -f $f ] && echo $f || echo "MISSING $SCAN/nights/$n" >&2; done > "$OUT/files$TAG.txt"
cp injectAllSignal.C ../CrosstalkRemoval.h ../../multiprimary/fitNsource.h ../../twoprimary/fit2primary.h run_injectAllSignal.sh "$EV" "$OUT/build/"
echo "$(date '+%F %T') EV=$EV SCAN=$SCAN TAG=$TAG $(env | grep -E '^(AS|INJ)_' | sort | tr '\n' ' ')md5 injectAllSignal.C $(md5sum injectAllSignal.C | cut -c1-8) CrosstalkRemoval.h $M fitNsource.h $(md5sum ../../multiprimary/fitNsource.h | cut -c1-8) fit2primary.h $(md5sum ../../twoprimary/fit2primary.h | cut -c1-8)" >> "$OUT/settings.txt"
nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q \
  -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
  -e "gSystem->SetBuildDir(\"$OUT/build${TAG}\", kTRUE)" \
  -e ".x injectAllSignal.C+(\"$OUT/files$TAG.txt\",\"$EV\",\"$OUT\",\"../../library/CrosstalkTemplates_v1.root\",\"$TAG\")" 2>&1 | tee "$OUT/log$TAG.txt" > "logs/inject_$(basename $OUT)$TAG.log"
[ -z "$TAG" ] && date > "$OUT/DONE"
