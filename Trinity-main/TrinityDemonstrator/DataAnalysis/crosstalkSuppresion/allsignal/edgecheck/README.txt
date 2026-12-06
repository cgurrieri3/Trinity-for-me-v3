edgecheck/  (2026-11-23) - what the "template edge artefact" is (STATUS 11-16 R11b; CorrectedData README "Open")

WHAT IT IS
  Sample 0 of EVERY raw trace sits ~45 ADC below the pedestal (mean of samples 0-99); sample 1 on is normal (within ~1-3 ADC).
  It is the same with and without light next to the pixel, so it is the readout, not crosstalk:
    startDip_20241023_0432.txt part (1), 20241023 04:32:12 file, 311 non-flash Test entries:
      pixels in a quiet SIAB (all 16 < 100 ADC) 14208 traces: sample 0 = 46.2 ADC below pedestal, sample 1 = 1.4
      quiet pixels with a SIAB mate > 500 ADC    2336 traces: sample 0 = 43.8 ADC,                 sample 1 = 0.2
  (buildtemplates.C:270-272 already noted "sample 0 sits ~40 ADC off".)

HOW IT GOT INTO THE TEMPLATES
  A template is the receivers' (pedestal - raw) averaged over build events, on u = t - t0 (t0 = the source's fitted time; library/ACCESS.md).
  The source peaks at samples 230-250, so t0 = 2300-2500 ns, and a receiver's sample 0 lands at u = -t0 = -2500..-2300 ns.
  There the template averages the receivers' sample-0 dip (divided by A for the per-ADC cases) as if the source made it:
    template_P164_P165.txt (library/PrimaryPixel164/templates/P165.txt, case 1, per ADC of A): 0.018 at u = -2500..-2420 (gap-filled
    with the first filled value, buildtemplates.C FillGaps), 0.032 at -2414, decaying to ~0.002 by -2340 ns; real crosstalk peak 0.157
    at u ~ 0. Case 2 (ADC): 51 ADC at -2414. sat_run1: 74 ADC, sat_run3: 51 ADC.

WHAT IT DOES TO A CORRECTED TRACE
  The correction adds A x T(10 n - t0) to every receiver sample n, so every source adds its share of a "sample-0 dip" to samples 0-~8
  of its receivers (raw' = raw + z: those samples are lifted). That fills a little of the receiver's own sample-0 dip, but also lifts
  samples 1-8, which had no dip; with several sources the shares add up.
    startDip part (2), same file, TestDay_cleanprim Merged_cr_ vs raw, changed non-primary pixels, mean stored - raw:
      1-4 primaries (276 entries): sample 0 +3.0 ADC, sample 4 +0.6;  5-19 (30): +9.6, +1.6;  20-63 (5): +20.8, +2.7; pedestal (0-99) shift <= 0.2
    whole test night 20241023 (TestDay_cleanprim/20241023/CrosstalkFit/*.txt, PIXEL rows, |pedestal_after - pedestal_raw|):
      2,901,824 rows: mean 0.12 ADC; > 1 ADC 21,519 (0.74 %); > 2 ADC 2,952; > 5 ADC 249; max 22.0 ADC
  Before flashes were left out (2026-11-17) it was large: a flash has ~256 sources -> +519 ADC at sample 0 (STATUS 11-16, E171).
  The pulse window (230-250) is not touched; event cleaning's amplitude = pedestal(0-99) - trace, so it moves with the pedestal shift.

PAGES  EdgeArtefact.pdf (plotEdge.C): 1 raw sample-0 dip, 2 template P164 -> P165 with the band where sample 0 lands, 3 stored - raw.
MACRO  startDip.C <raw Merged_ file> <its Merged_cr_ file>   (container rootandexact.sif + ExACT, as run_batchAllSignal.sh)

DECISION (user 2026-11-23, DECISIONS 112): NO correction, left as it is - "the section of the trace that has signal is not effected".
  (Options that were listed: use the templates only for u > -300 ns; rebuild the library without sample 0; leave it.)
