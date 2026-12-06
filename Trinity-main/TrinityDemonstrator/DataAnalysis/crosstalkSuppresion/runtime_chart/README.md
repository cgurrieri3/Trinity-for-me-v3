# runtime_chart - run-time estimates for CorrectedData (Section "Estimated run times" of allsignal/Writeup/CrosstalkRemoval.pdf)

Code only in git; the inputs and outputs are on Cedar only (same folder): `hvcensus.txt`, `hvcensus_bynight.txt`,
`merged_sizes_20261125.txt`, `fulldata_files_20261124.txt`, `level44_nights.txt`, `numbers44.txt`, `tab_runtime44.tex`,
`RuntimeEstimates.pdf/.png` (copied 2026-12-04 from the earlier home folder ~/crosstalkremoval/runtime_chart; list and md5 check:
`../logs/notesources_20261204/`).

| file | what |
|---|---|
| `hvcensus.py` | per-file bias (`DataInfo.hvValues1`) and Test events from the lab machine's InfluxDB `TDFiles` -> `hvcensus.txt`. Lab machine only: `(. ../paths.sh; python3 hvcensus.py hvcensus.txt "$XT_DBQUERY")` |
| `make_runtime_table.py` | the rate / queue model (`INPUTS`, `estimate()`) and the run-time slide `RuntimeEstimates.pdf` |
| `make_runtime44.py` | the 44.0 V-only table of the note -> `numbers44.txt` (Rt* macros) and `tab_runtime44.tex` |

Run (2026-11-25): `python3_10.sif` with `--bind /projects`, in this folder. These are the estimates of 25 November (44.0 V files only,
before 41.5 V entries were corrected); they are not updated.
