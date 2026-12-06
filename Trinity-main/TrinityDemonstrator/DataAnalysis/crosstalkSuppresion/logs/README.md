# logs/

Logs of the runs of this folder's scripts, on Cedar. The folder is `XT_LOGS` in `../paths.sh` (default: this folder).

| Folder | Written by |
|---|---|
| `templates/` | `templates/run_scan.sh`, `run_search_sat.sh` (one log per night; a night whose log says `pulses averaged` is skipped on a rerun), `make_veto_glitchnights.sh` (reads those logs) |
| `templates/allpixels/` | `templates/run_scan_sat_allpixels.sh`, `run_allpixels.sh` (`runs.txt`, `progress.txt`, compile logs), `run_batch_all.sh` / `run_batch_resume.sh` (`batch.log`, `batch_step*.out`) |
| `allsignal/` | `allsignal/run_applyAllSignal.sh`, `allsignal/run_batchAllSignal.sh` |

Logs that belong to one run stay inside that run's output folder: `<scan>/logs/` of `run_scanAllSignal.sh` and
`run_scanNsource.sh`, `library/PrimaryPixelNNN/data/logs/` of the per-pixel chain (a rebuild: `templates/library/...`). Other scripts keep a `logs/`
folder next to them. Logs from before the move to Cedar (2026-12-02) are in `../.backup/crosstalkremoval_20261202/`.

The per-night logs of the template build are inputs, not only records, so they are kept here (on Cedar, not in git):
`templates/<night>_scan.log` (159) and `templates/<night>_search_sat.log` (307), copied 2026-12-03 from the lab machine's
`~/crosstalkremoval/logs/` (md5 checked). `make_veto_glitchnights.sh` takes the events read per night from them, and
`run_scan.sh` / `run_search_sat.sh` skip the nights they mark as done. The pools those nights made are in
`../templates/pools_backup/*.tar.gz`.

Files written here from the lab machine show group `nobody` on Cedar: `chgrp -R cos-lab-aotte6` them so the lab can read them.
