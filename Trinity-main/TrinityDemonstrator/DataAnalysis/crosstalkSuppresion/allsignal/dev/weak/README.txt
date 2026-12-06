dev/weak (2026-11-27, Opus) - port of the weak-primaries switch AS_WEAKADC / AS_WEAKLIB (lowamp/weak100/model, a 1201fe87 test copy) into the
master (DECISIONS 121, 122). Master after the port: allsignal/CrosstalkRemoval.h fdbe178b (was ef424a21), multiprimary/fitNsource.h bde037fb
(15ec947b), twoprimary/fit2primary.h 30f5edbb (b927d02e), library/CrosstalkTemplates.h 6437f8a5 (98df8077); backups *.bak20261127_preweak.
frozen_ef424a21/ = the 4 headers before the port in their relative layout (the "old" of the regression; never edit).

Weak primary (header step 2 of CrosstalkRemoval.h): unsaturated and its amplitude in the search that found it (SIABFit::primADC: raw, or for a
quadrant's later SIABs with AS_CLEANPRIM 1 the cleaned amplitude) below AS_PRIMADC; Work::MarkWeak sets the per-pixel mark when a SIAB's primary
list is made (AddSIAB) or replaced (FitQuadCleanPrim), MakeSrc copies it to Src::weak, fitNsource gives it cases 7/8.

regress/run_regress.sh [workers] (list454.txt = dev/nofallback's 440 random 20241023 + 14 LowTriggerEvents; list30.txt = every 15th, 31 rows):
  A  old (frozen ef424a21) vs new (master, switch unset), 454 entries: REG lines (md5 of the corrected traces, nPrim, trigger, flags) IDENTICAL
     454/454, SETTINGS text identical.  -> switch unset == ef424a21.
  B  legw (master, AS_WEAKADC 100 + AS_CLEANPRIM 0 AS_CYCLESTOP 0 AS_PEDRANGE 1 AS_SATFALLBACK 0 = the 1201fe87 rules) vs w100 (lowamp/weak100/
     model, AS_WEAKADC 100), 31 entries: REG IDENTICAL 31/31, WCASE identical apart from cpu (1024 weak sources, all cases 7/8).
     -> the port does what the tested injection model did.
  C  defw (master defaults = AS_CLEANPRIM 1 etc. + AS_WEAKADC 100), 31 entries: 31/31 flagged weak_primaries_<n>; 930 weak sources (per entry
     10-46, median 31), all caseM 7 + caseQ 8, all with a mates_weak template, 0 non-weak sources on 7/8, 0 saturated weak, search amplitude
     100.0-239.6 ADC; primaries 54 -> 984 (off -> on); CPU 1011 s for 31 entries (32.6 s each).
  (defw chunk_1 failed once on an ACLiC link race - legw and defw shared build/reg_neww_1; rerun alone in build/defw_1 -> out_defw/chunk_1.raw;
   chunk_1.linkfail.log kept.)
