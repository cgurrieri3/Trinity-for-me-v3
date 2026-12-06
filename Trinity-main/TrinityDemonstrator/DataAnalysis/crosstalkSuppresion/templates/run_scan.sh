#!/usr/bin/env bash
# run_scan.sh - relaxed scan (2026-11-03), following step 3.1 of the analysis note
# (trinity_crosstalk_implementation-1.pdf, "Implementation concept v2.0"): "Start with strong, unsaturated primary pulses
# fully contained in the record. Allow small responses in other channels: those are the crosstalk to be measured.
# Requiring them to be zero would bias the result."
# Every file of every night, ANY source pixel, so one pass gives the pool of every source pixel (the note: "Collect many
# such events for each source pixel"). run_merge_pixel.sh then chooses per pixel.
# Primary pulse: brightest pixel, NO AMPLITUDE BAND (2026-11-03, your request: "no lower limit and no upper limit, just no
# saturation"; the 100-150 PE band is gone). It must still be a pulse, >= AMIN = 200 ADC (8.3 PE) in bins 230-250, the
# threshold the scan has always used to call something a pulse. No saturation, the cleaning's definition (the demonstrator
# rails at the bottom of the ADC range, IUtilities::kSatADCFloor = 1): no pixel of the event at the floor, and the primary's
# lowest sample >= HEADROOM = 100 ADC; the merge adds every primary sample inside 20-4075 ADC. Fully contained: the trace's
# global minimum, no second pulse in -40..+51 samples.
# Other channels (relaxed): crosstalk NOT required (REQUIRECROSSTALK false; still written to crosstalk_checks.txt); pixels
# outside the source's SIAB below 30% of it (DOMFRAC); the 15 SIAB mates below 50% of it (SIABFRAC, set from the 12-night
# test of 2026-11-03, see SOURCE.md).
# Replaces run_scan_pixel.sh (kept in superseded/20261103_before_relaxed/).
# Usage: ./run_scan.sh <workers> <night> [<night> ...]     (lists/<night>.txt must exist)
# Output: pool/<night>/ (index.txt, crosstalk_checks.txt, pulse_NNNN.txt), $LOGS/<night>_scan.log; finished nights are skipped
# Needs a Kerberos ticket.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
set -u
W=$1; shift
cd "$(dirname "$(readlink -f "$0")")"
export LOGS=$XT_LOGS/templates; mkdir -p $LOGS   # this script's logs (paths.sh XT_LOGS)
export TMPDIR=$XT_TMP APPTAINER_TMPDIR=$XT_TMP; mkdir -p $TMPDIR
unset SINGULARITY_BIND APPTAINER_BIND SINGULARITY_BINDPATH APPTAINER_BINDPATH
RE=$XT_SIF
BINDS=$XT_BINDS
if [ ! -e "$RE" ]; then echo "container not found: $RE (set ROOTANDEXACT_SIF)" >&2; exit 1; fi
SETUP='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include"); gSystem->Load("/exact/dict/libExACT.so"); gInterpreter->ProcessLine("#include \"IEvent.h\"");'
DOMFRAC=0.30             # pixels outside the source's SIAB, fraction of the source
SIABFRAC=0.50            # the source's 15 SIAB mates, fraction of the source
REQUIRECROSSTALK=false   # true = version 1's "12 of 15 mates lit and in time" cut
AMIN=200                 # ADC: smallest pulse that counts as a primary at all
HEADROOM=100             # ADC: the primary's lowest sample must stay this far above 0 (the rail)
BANDLO=0; BANDHI=0       # no amplitude band (BANDHI <= 0 switches it off); version 1 used 2410,3615 = 100-150 PE
export RE BINDS SETUP DOMFRAC SIABFRAC REQUIRECROSSTALK AMIN HEADROOM BANDLO BANDHI
mkdir -p pool $LOGS

# Build once so the parallel nights do not race each other for the library
rm -f buildtemplate_C.so
apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->CompileMacro("buildtemplate.C", "kO")' > $LOGS/compile_buildtemplate.log 2>&1
[ -f buildtemplate_C.so ] || { cat $LOGS/compile_buildtemplate.log; exit 1; }

run_one() { night=$1
  grep -q 'pulses averaged' "$LOGS/${night}_scan.log" 2>/dev/null && { echo "$night already done"; return; }
  apptainer exec --bind $BINDS "$RE" root -l -b -q -e "$SETUP" -e 'gSystem->Load("buildtemplate_C.so")' \
    -e "buildtemplate(\"lists/${night}.txt\",\"pool/$night.txt\",\"Test\",1000000,10.0,40,51,\"pool/$night\",$AMIN,$HEADROOM,230,250,8,1,$DOMFRAC,$BANDLO,$BANDHI,-1,$REQUIRECROSSTALK,$SIABFRAC)" \
    2>&1 | grep -v "does not exist" > "$LOGS/${night}_scan.log"
  echo "$night: $(grep 'pulses averaged' $LOGS/${night}_scan.log)"
}
export -f run_one
printf "%s\n" "$@" | xargs -P "$W" -I{} bash -c 'run_one {}'
