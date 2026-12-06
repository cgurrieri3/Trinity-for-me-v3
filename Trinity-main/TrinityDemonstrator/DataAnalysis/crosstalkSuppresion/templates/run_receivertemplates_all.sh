#!/bin/bash
# receivertemplates.C for every receiver pixel 0-255 -> ../library/ReceiverTemplates_all.pdf (next to the library in use) (9 pages per pixel, 2304 pages)
# 2026-11-05: run with the /data container copy because the Kerberos ticket had expired (/projects unreadable); plotting only
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"
RE=$XT_SIF
BINDS=$XT_BINDS,/tmp:/tmp
INC='gSystem->AddIncludePath("-I/exact/dict/include"); gInterpreter->AddIncludePath("/exact/dict/include");'
echo "$(date '+%F %T') start"
nice -n 10 ionice -c3 apptainer exec --bind $BINDS $RE root -l -b -q -e "$INC" 'receivertemplates.C+("../library/CrosstalkTemplates_v1.root","all","../library/ReceiverTemplates_all.pdf","")' 2>&1 | grep -v "Info in <TCanvas::Print>"
echo "$(date '+%F %T') end, exit ${PIPESTATUS[0]}"
