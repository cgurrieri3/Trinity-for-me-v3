#!/bin/bash
# run_noiseprofile.sh [outdir] [seed] [maxev] [verbose] (2026-11-09, step 2, noise/START_noise.md): pure-noise profile per pixel
# in ADC (noiseprofile.C) from the events of Figure 2 = every row of ../pages/primary2..5/index.txt (read only, cols 3 4 5 =
# night file entry). Writes <outdir>/events.txt, NoiseProfiles.root, noise_table.txt, NoiseProfiles.pdf; log in logs/.
# outdir default "." (= noise/); maxev > 0 = test on the first maxev events. Refuses an outdir that already has NoiseProfiles.root.
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
OUT=${1:-.}; SEED=${2:-20261109}; MAXEV=${3:-0}; VERB=${4:-0}
R=$(readlink -m "$OUT"); case "$R/" in "$PWD/"*) ;; *) echo "run_noiseprofile.sh: $OUT is outside noise/ - refused"; exit 1;; esac
[ -e "$OUT/NoiseProfiles.root" ] && { echo "run_noiseprofile.sh: $OUT/NoiseProfiles.root exists - give a new folder"; exit 1; }
klist -s 2>/dev/null || echo "run_noiseprofile.sh: WARNING no valid Kerberos ticket (CameraOrientation.h is on /projects)"
RE=$XT_SIF
BINDS=$XT_BINDS
mkdir -p "$OUT" logs build
awk '!/^#/{print $3, $4, $5, $6}' ../pages/primary{2,3,4,5}/index.txt | sort -k1,1 -k2,2 -k3,3n > "$OUT/events.txt"
LOG=logs/noiseprofile_$(basename "$R")_$(date +%Y%m%d_%H%M%S).log
echo "$(date '+%F %T') $(wc -l < "$OUT/events.txt") events in the list ($(sort -u "$OUT/events.txt" | wc -l) unique), seed $SEED, maxev $MAXEV, out $OUT" | tee "$LOG"
T0=$(date +%s)
nice -n 10 ionice -c2 -n7 apptainer exec --bind $BINDS "$RE" root -l -b -q \
  -e "gSystem->AddIncludePath(\"-I/exact/dict/include\"); gInterpreter->AddIncludePath(\"/exact/dict/include\"); gSystem->Load(\"/exact/dict/libExACT.so\")" \
  -e "gSystem->SetBuildDir(\"$PWD/build\", kTRUE)" \
  -e ".x noiseprofile.C+(\"$OUT/events.txt\",\"../scan_all\",\"$OUT\",$SEED,$VERB,$MAXEV)" \
  2>&1 | grep -v "Info in <TCanvas::Print>" >> "$LOG"
echo "$(date '+%F %T') done in $(( $(date +%s) - T0 )) s" >> "$LOG"
# old results untouched (STATUS.md rule)
( cd .. && md5sum -c --quiet logs/protected_md5_20261109.txt && echo "protected md5s OK" || echo "PROTECTED MD5 CHECK FAILED" ) >> "$LOG" 2>&1
tail -12 "$LOG"; echo "log: noise/$LOG"
