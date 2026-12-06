# paths.sh - every machine-specific path of the crosstalk code, in one place. Each run_*.sh sources this file.
# Set any of them in your environment before running a script to override the default, e.g.
#   XT_EXACT_BIND=/data/TrinityLabComputer/Trinity/exact:/exact ./run_pages.sh ...
XT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"     # this crosstalkSuppresion folder

# Container with ROOT and ExACT (built by DataAnalysis/containers/build_rootandexact.sh)
XT_SIF=${XT_SIF:-/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/containers/rootandexact.sif}

# ExACT: empty = the build inside the container (/exact). To use a host build instead, give "<host path>/exact:/exact".
XT_EXACT_BIND=${XT_EXACT_BIND:-}

# Folders visible inside the container: the lab's /projects tree (raw data, TimeWalkCleaning) and this folder
XT_BINDS=${XT_BINDS:-/projects/cos-lab-aotte6:/projects/cos-lab-aotte6,$XT_ROOT:$XT_ROOT${XT_EXACT_BIND:+,$XT_EXACT_BIND}}

# Raw merged data. Also written in templates/rawpath.h and inside every templates/lists*/<night>.txt.
XT_ARCHIVE=${XT_ARCHIVE:-/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output}

# Per-pixel overlay pages (templates/run_allpixels.sh stages uover, sover; about 0.7 GB per source pixel)
XT_OVERLAYS=${XT_OVERLAYS:-/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/crosstalkSuppresion/overlays}

# Scratch space for apptainer
XT_TMP=${XT_TMP:-${TMPDIR:-/tmp}}

# LaTeX container (latexmk, pdfcrop) for the notes (*/Writeup/make_*.sh)
XT_LATEX_SIF=${XT_LATEX_SIF:-/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/containers/latex.sif}

# Logs of this folder's own runs: <XT_LOGS>/templates/ (template builds), <XT_LOGS>/allsignal/ (pages). Logs that belong to one
# run stay inside that run's output folder (<scan>/logs/, library/PrimaryPixelNNN/data/logs/; a rebuild: templates/library/PrimaryPixelNNN/data/logs/).
XT_LOGS=${XT_LOGS:-$XT_ROOT/logs}

# The lab machine's InfluxDB query script (holds the database password); read only by runtime_chart/hvcensus.py. Lab machine only.
XT_DBQUERY=${XT_DBQUERY:-/data/TrinityLabComputer/Database/file_db/scripts/dbQ/dbQuery.py}

# Folder with the event-plots scripts make_event_plots.sh + ComparePng.C. Only allsignal/flatcheck/run_plotFlat.sh with
# PF_CHECK=1 uses it (an optional cross-check against MakeCamera). Empty = that check is not available.
XT_EVENTPLOTS=${XT_EVENTPLOTS:-}
