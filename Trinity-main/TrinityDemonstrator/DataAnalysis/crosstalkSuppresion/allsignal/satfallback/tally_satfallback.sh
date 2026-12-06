#!/bin/bash
# tally_satfallback.sh <dir or file> [...]   (2026-11-20, AS_SATFALLBACK in ../CrosstalkRemoval.h)
#
# Counts the saturated-template fallbacks the model logged, so a missing template can be built once enough events have come in
# (user 2026-11-20: "That should be logged and if more events end up coming around then the template should be created").
# The model writes flag P<pix>_satrun<n>_used<m> (n = measured floor run, m = run of the template used) into Result::Flags(), which is
#   - allsignal runs:   <run>/event_<night>_<hhmmss>_<file>_E<entry>/summary.txt, line 2 "... N primaries (...) ... Flags <flags>. <t> s"
#   - CorrectedData:    <out>/<night>/CrosstalkFit/Merged_cr_<...>.txt, EVENT rows: $2 tree, $3 entry, $5 n_primaries, $17 flags
# Arguments: any mix of run folders, CorrectedData output folders, or single summary.txt / CrosstalkFit .txt files (searched recursively).
#
# Output (stdout):
#   EVENTS  one row per logged fallback: source label entry pixel run_measured run_used n_primaries_camera
#   TABLE   one row per (pixel, measured run): events, of them with this pixel the ONLY primary in the camera ("lone"), runs used.
# "lone" = the event looks like a template build event (one primary in the whole camera). It is only a candidate: the build index
# (buildtemplates_sat.C step 0, images<j>sat_all/index_build90.txt) has its own selection, which these events have not been through.
[ $# -ge 1 ] || { echo "usage: tally_satfallback.sh <dir or file> [...]"; exit 1; }
T=$(mktemp -d); trap 'rm -rf $T' EXIT
for a in "$@"; do
  if [ -f "$a" ]; then echo "$a"; else find "$a" \( -name summary.txt -path '*event_*' -o -name 'Merged_cr_*.txt' -path '*CrosstalkFit*' \) -type f 2>/dev/null; fi
done | sort -u > $T/files.txt
n=$(wc -l < $T/files.txt); [ "$n" -gt 0 ] || { echo "tally_satfallback.sh: no summary.txt or CrosstalkFit .txt under: $*"; exit 1; }

while read f; do
  case "$f" in
    */summary.txt)   # allsignal: label from the folder, primaries + flags from line 2
      lab=$(basename "$(dirname "$f")"); lab=${lab#event_}
      sed -n 2p "$f" | awk -v lab="$lab" '{ np = -1; for(i = 1; i < NF; i++) if($(i+1) == "primaries" || $(i+1) == "primary") np = $i
          fl = ""; for(i = 1; i < NF; i++) if($i == "Flags") fl = $(i+1); sub(/\.$/, "", fl)
          n = split(fl, a, ","); for(k = 1; k <= n; k++) if(a[k] ~ /^P[0-9]+_satrun[0-9]+_used[0-9]+$/){ split(a[k], b, /[P_a-z]+/)
            print "allsignal", lab, "-", b[2], b[3], b[4], np } }' ;;
    *)               # CorrectedData text file: EVENT rows
      lab=$(basename "$f" .txt); lab=${lab#Merged_cr_}
      awk -v lab="$lab" '$1 == "EVENT" && $17 ~ /satrun/ { n = split($17, a, ","); for(k = 1; k <= n; k++) if(a[k] ~ /^P[0-9]+_satrun[0-9]+_used[0-9]+$/){
            split(a[k], b, /[P_a-z]+/); print "CorrectedData", lab, $2 "_" $3, b[2], b[3], b[4], $5 } }' "$f" ;;
  esac
done < $T/files.txt > $T/events.txt

echo "# tally_satfallback.sh $(date '+%F %T'): $n files searched under: $*"
echo "# EVENTS: source label entry pixel run_measured run_used n_primaries_camera"
sort -k4,4n -k5,5n -k2,2 $T/events.txt | sed 's/^/EVENTS /'
echo "# TABLE: pixel run_measured events lone_events runs_used   (lone = only primary in the camera: candidate build event, see header)"
awk '{ k = $4 " " $5; ev[k]++; if($7 == 1) lone[k]++; u[k] = (u[k] ~ "(^|,)" $6 "(,|$)") ? u[k] : (u[k] == "" ? $6 : u[k] "," $6) }
     END { for(k in ev) printf "TABLE %s %d %d %s\n", k, ev[k], lone[k] + 0, u[k] }' $T/events.txt | sort -k2,2n -k3,3n
echo "# total fallbacks $(wc -l < $T/events.txt), (pixel, run) pairs $(awk '{print $4, $5}' $T/events.txt | sort -u | wc -l)"
