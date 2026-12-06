#!/bin/bash
# Phase 4 Step 1, glitch decision pages: tables from columns that already exist (no raw reads). Nights 20241001-20251231 only.
#   glitch/fwhm_unsat.txt  night pulse_index_dir pixel ADC FWHM_samples file event   (pool/<night>/crosstalk_checks.txt, every candidate)
#   glitch/fwhm_sat.txt    the same from pool_sat_search/<night>/ (the AllSaturated per-pixel scans exist only for P157, P181 so far)
#   glitch/events_unsat.txt  night events_looked_at files   ($XT_LOGS/templates/<night>_scan.log, run_scan.sh)
#   glitch/events_sat.txt    night events_looked_at files   ($XT_LOGS/templates/<night>_search_sat.log, run_search_sat.sh)
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")/.."
LOGS=$XT_LOGS/templates   # the night logs of run_scan.sh / run_search_sat.sh (paths.sh XT_LOGS)
NF=20241001; NL=20251231   # the dataset range (your decision 2026-11-04)
O=decisionplots/glitch
for kind in unsat sat; do
  P=pool; [ $kind = sat ] && P=pool_sat_search
  { echo "# $kind candidates of every pixel ($P/<night>/crosstalk_checks.txt): night pixel source_ADC FWHM_samples file event"
    for d in $P/2*/; do n=$(basename $d); [ $n -ge $NF ] && [ $n -le $NL ] || continue; [ -f $d/crosstalk_checks.txt ] || continue
      awk -v n=$n '!/^#/{print n, $5, $6, $15, $2, $4}' $d/crosstalk_checks.txt; done; } > $O/fwhm_$kind.txt
done
{ echo "# night events_looked_at files_read ($XT_LOGS/templates/<night>_scan.log)"
  for f in $LOGS/2*_scan.log; do n=$(basename $f _scan.log); [ $n -ge $NF ] && [ $n -le $NL ] || continue; awk -v n=$n '/^files read:/{gsub(",","",$3); print n, $7, $3}' $f; done; } > $O/events_unsat.txt
{ echo "# night events_looked_at files_read ($XT_LOGS/templates/<night>_search_sat.log)"
  for f in $LOGS/2*_search_sat.log; do n=$(basename $f _search_sat.log); [ $n -ge $NF ] && [ $n -le $NL ] || continue; awk -v n=$n '/^files read:/{gsub(",","",$3); print n, $7, $3}' $f; done; } > $O/events_sat.txt
wc -l $O/*.txt
