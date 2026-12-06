// =====================================================================================
//  buildtemplate.C  (crosstalkremoval copy, see SOURCE.md for every change)
//
//  Adapted to pick the crosstalk images: SELMODE 1 in the 100-150 PE band, plus two checks
//  on the whole event marked "crosstalkremoval" below. Everything else is the template's.
//  Version 2 (2026-11-02): last argument SOURCEPIXEL keeps only images whose brightest pixel is that
//  pixel (-1 = any). It is applied after the crosstalk check, so crosstalk_checks.txt still lists
//  every pixel's images and gives the counts for the other pixels without a rescan.
//  Relaxed rules (2026-11-03): "Start with strong, unsaturated primary pulses fully contained in the
//  record. Allow small responses in other channels: those are the crosstalk to be measured. Requiring
//  them to be zero would bias the result." Two more last arguments, both off by default so older calls
//  give the same images:
//    REQUIRECROSSTALK  true (default) = the old cut "12 of the 15 SIAB mates lit and in time". false =
//                      the check is still computed and written to crosstalk_checks.txt, but rejects nothing.
//    SIABFRAC          <= 0 (default) = DOMFRAC applies to every other pixel, as before. > 0 = DOMFRAC
//                      applies only to pixels OUTSIDE the source's SIAB, and the 15 SIAB mates, which
//                      carry the crosstalk, must only stay below SIABFRAC of the source.
//  crosstalk_checks.txt gains four columns: brightest SIAB mate / source, its delay in bins, brightest
//  pixel outside the SIAB / source, and the primary's FWHM in samples (to flag glitches such as P77's
//  2-3 sample pulses; information only).
//  No amplitude band any more in run_scan.sh (BANDHI 0, 2026-11-03): only "no saturation" limits the primary.
//  Saturated sources (2026-11-03, your request: "start again but this time with P157 in the saturated case", "these
//  should be treated separately but you can share code"). Two more last arguments, both off by default, so every
//  earlier call gives the same output byte for byte:
//    SATURATEDSOURCE  true = the chosen pixel MUST be saturated: its minimum in W0..W1 at the ADC floor (<= kFloorADC).
//                     Its floor run (the floor samples joined to it) is t = 0 from its FIRST sample, must lie inside
//                     samples kSatRunFirst..kSatRunLast (200-299) and be at most kSatRunMax (30) long, and it must have
//                     no other floor sample (otherwise a dropout: trypeakprediction/Data/AllSaturated/README.md, the
//                     DataTrace.h rule). No OTHER pixel may touch the floor. HEADROOM is not applied. The second-pulse
//                     exemption after the minimum grows by (run length - 1). Writes <dumpdir>/saturation.txt.
//    EVENTLIST        a file of "<raw file name> <entry>" rows: only these entries are looked at ("" = all).
//
//  Build the single-pulse template that CARE uses to turn photo-electrons into an
//  analog trace, from real Trinity Demonstrator data, using "noise images".
//
//  Background
//  ----------
//  CARE (TraceGenerator::BuildTrace) adds one copy of a template pulse per photo-
//  electron, scaled by the pe amplitude and placed at the photon arrival time, and the
//  FADC stage digitises the sum.  The template therefore has to be the response of the
//  real readout (SiPM -> pre-amplifier -> AGET shaper -> 12-bit ADC at 10 ns) to one
//  short light flash, and it has to be measured where the trigger puts a signal in the
//  readout window.
//
//  Selection: two modes
//  --------------------
//  SELMODE 0, "noise image" (the default, used for the bulk of the sample):
//    a triggered event in which exactly ONE pixel carries a pulse in the trigger window
//    (one bright pixel in the image).  The event was triggered by that single pixel, so
//    its pulse is a signal-like pulse of the readout, and it sits where the trigger places
//    it: the minimum must be in time bins W0..W1 = 230..250.  Nothing is required of the
//    other pixels beyond their being below AMIN.
//
//  SELMODE 1, "dominant pixel" (used only for the high-amplitude part of the sample):
//    the brightest pixel of the event, provided the next brightest is below DOMFRAC of it
//    (2026-09-04: 20 %).  This mode exists because pulses of 80-120 pe never occur as
//    single-pixel events: in a sample of 470 such events every one lit 11 or more pixels
//    above 200 ADC, and the second brightest pixel was typically 10-30 % of the brightest.
//    Restricting this mode to an amplitude band (BANDLO..BANDHI) keeps it to the high-pe
//    pulses that mode 0 cannot deliver.
//
//  Per event (all numbers in ADC counts):
//    for every pixel 0..255:  baseline b = median of the 512 samples;
//                        noise sigma = 1.4826 * median(|sample - b|);
//                        A_win = b - min(trace[W0..W1])   (pulse height in the trigger window)
//                        pixels with b outside 3000..4100 are ignored (dead / not connected)
//    NOTE: the merged files carry 512 channels but only 0..255 are pixels.  Channels
//    256..511 hold no data, and channel 511 can ECHO the trace of the last channel read
//    once several files have been opened in one session, which made every single-pixel
//    event look like a two-pixel event.  Hence the loop stops at 256.
//    the chosen pixel is kept if
//      - its amplitude is within BANDLO..BANDHI, if a band is given
//      - its lowest sample is >= HEADROOM above ADC 0   (no saturation)
//      - the minimum of the whole trace is the one in W0..W1 (no bigger pulse elsewhere)
//      - the averaging window [-PRE, +POST] fits in the trace
//      - no second pulse in that window (two consecutive samples below
//        b - max(0.2 A, 2.5 sigma) further than ISO samples from the minimum)
//
//  Averaging
//  ---------
//  Every accepted pulse is aligned on its minimum sample (t = 0) and divided by its own
//  amplitude, so that its minimum is exactly -1.  The samples -PRE..+POST around the
//  minimum are summed over all pulses and divided by their number.
//
//  Output
//  ------
//  <outfile>   the template in CARE's format:
//                 first line   "<amplitude in mV if linear> <non-linearity>"  (unused when
//                              there is a single template; written as "750 1")
//                 then         "<time ns> <amplitude>"  one line per sample, negative pulse
//                 last line    "*"
//              CARE re-normalises the minimum to -1 and resamples with linear
//              interpolation to SINGLEPESAMPLING, so the 10 ns spacing is fine.
//  <dumpdir>/  (optional) pulse_NNNN.txt for every accepted pulse with the full raw
//              trace (sample, t_ns relative to the minimum, raw ADC, normalised value,
//              in_window flag); event_NNNN.txt with the pulse height of all 256 pixels of
//              that event, so the camera can be redrawn later without reading ROOT
//              (see eventpng.C); and index.txt listing file / tree / event / channel /
//              baseline / amplitude / minimum / number of other pixels above 5 sigma
//              (information only, not a cut).
//              Averaging the normalised column of the in_window rows of all files
//              reproduces <outfile> exactly.
//  stdout      counts of events and rejections per cut, mean FWHM, per-amplitude-bin
//              FWHM and overshoot, and the template value at a few times.
//
//  Usage (inside the rootandexact.sif container, which has ROOT and libExACT):
//
//    ls /path/to/RawDataMerged/*.root > filelist.txt       # ROOT cannot open paths with
//                                                          # ':' -> use colon-free symlinks
//    apptainer exec --bind /ospool/ap40/data:/ospool/ap40/data:ro rootandexact.sif bash -c '
//      export LD_LIBRARY_PATH=/exact/dict:$LD_LIBRARY_PATH
//      root -l -b -q -e "gSystem->AddIncludePath(\"-I/exact/include\")" \
//        "buildtemplate.C(\"filelist.txt\",\"template.txt\",\"Test\",1000,10.0,40,100,\"pulses\")"'
//
//  Arguments
//    filelist  text file with one raw ROOT file per line (read in this order)
//    outfile   template file to write
//    treename  TTree to read ("Test"; the BiFocal tree is empty in all files on disk)
//    NMAX      stop after this many accepted pulses
//    dt_ns     sampling time of the data in ns (10)
//    PRE,POST  samples before / after the minimum kept in the template (40,100 =
//              -400 ... +1000 ns; the pulse is back at baseline after ~500 ns)
//    dumpdir   directory for the per-pulse files ("" = do not write them)
//    AMIN      smallest pulse height of the bright pixel [ADC]          (200)
//    HEADROOM  the bright pixel's lowest sample must be >= this above 0 [ADC] (100)
//    W0,W1     time bins in which the bright pixel's minimum must lie  (230,250)
//    ISO       samples either side of the minimum exempt from the second-pulse check (8)
//    SELMODE   0 = one pixel only (default), 1 = brightest pixel dominating the image
//    DOMFRAC   SELMODE 1: the second brightest pixel must be below this fraction (0.20)
//    BANDLO,BANDHI  keep only amplitudes in this band [ADC]; BANDHI<=0 = no band
//
//  The composition of the final sample (at most 20 pulses per night, 30 % of them in the
//  80-120 pe band) is applied afterwards, by mergepulses.C, over the per-night dumps.
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include <TFile.h>
#include <TTree.h>
#include <TSystem.h>
#include <TString.h>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <set>

// ---- crosstalkremoval settings ------------------------------------------------------------
const bool   kPrintEveryImage  = false;   // one line per image that reaches the crosstalk check
const double kADCperPE         = 24.1;    // the template's nominal conversion
const double kFloorADC         = 1;       // a sample at or below this is at the ADC floor (IUtilities::kSatADCFloor)
const int    kLastUsableSample = 499;     // traces can end in a steep dip at 507-510 (trypeakprediction/Data/DataTrace.h)
const double kLitPE            = 4;       // a SIAB pixel counts as lit at this own-peak PE
const int    kMinDelayBins     = 1;       // a lit pixel is in time when it peaks this many bins after the source ...
const int    kMaxDelayBins     = 4;       // ... up to this many
const int    kMinTimedPixels   = 12;      // of the 15 other pixels of the source's SIAB
const int    kPixelsPerSIAB    = 16;      // pixelID/16 is the SIAB (IPlotTools::FindBin)
const int    kSatRunFirst      = 200;     // SATURATEDSOURCE: the source's floor run must lie in these samples ...
const int    kSatRunLast       = 299;
const int    kSatRunMax        = 30;      // ... and be at most this long (longer = the read-out dropped to 0 ADC)

// Counts the other pixels of the source's SIAB that are lit, and the lit ones peaking in time with the crosstalk
// delay. Also gives the median own-peak height of those pixels relative to the source.
void CheckCrosstalkPresent(int source, const std::vector<double>& height, const std::vector<int>& peakBin,
                           int& nLit, int& nTimed, double& medianRatio)
{
  nLit = 0; nTimed = 0;
  const int firstPixel = source/kPixelsPerSIAB*kPixelsPerSIAB;
  std::vector<double> ratios;
  for(int p = firstPixel; p < firstPixel + kPixelsPerSIAB; p++){
    if(p == source || height[p] < 0) continue;
    ratios.push_back(height[p]/height[source]);
    if(height[p] < kLitPE*kADCperPE) continue;
    nLit++;
    const int delay = peakBin[p] - peakBin[source];
    if(delay >= kMinDelayBins && delay <= kMaxDelayBins) nTimed++;
  }
  medianRatio = 0;
  if(ratios.empty()) return;
  std::nth_element(ratios.begin(), ratios.begin()+ratios.size()/2, ratios.end());
  medianRatio = ratios[ratios.size()/2];
}

void buildtemplate(const char* filelist, const char* outfile, const char* treename="Test",
                   int NMAX=1000, double dt_ns=10.0, int PRE=40, int POST=100, const char* dumpdir="",
                   double AMIN=200, double HEADROOM=100, int W0=230, int W1=250, int ISO=8,
                   int SELMODE=0, double DOMFRAC=0.20, double BANDLO=0, double BANDHI=0, int SOURCEPIXEL=-1,
                   bool REQUIRECROSSTALK=true, double SIABFRAC=-1, bool SATURATEDSOURCE=false, const char* EVENTLIST="")
{
  const double BASELO = 3000, BASEHI = 4100;   // a real channel has its baseline in this range
  const int    NCH    = 256;                   // real pixels; channels 256..511 are unused and 511 echoes another channel

  // ---- optional per-pulse dump ---------------------------------------------------------
  FILE* idx = nullptr;
  if(dumpdir && dumpdir[0]){
    gSystem->mkdir(dumpdir, kTRUE);
    idx = fopen(TString::Format("%s/index.txt", dumpdir), "w");
    fprintf(idx, "# pulse  file  tree  event  channel  baseline_ADC  amplitude_ADC  min_sample  n_other_pixels_above_5sigma\n");
  }
  // crosstalkremoval: every image reaching the crosstalk check, passed or not, so the cut can be judged from its distribution
  FILE* checks = nullptr;
  if(dumpdir && dumpdir[0]){
    checks = fopen(TString::Format("%s/crosstalk_checks.txt", dumpdir), "w");
    fprintf(checks, "# passed  file  tree  event  source_pixel  source_ADC  source_peak_bin  second_over_source  n_lit_of_15  n_in_time  median_SIAB_ratio"
                    "  max_mate_over_source  max_mate_delay  max_outside_over_source  primary_FWHM_samples\n");
    fprintf(checks, "# passed = crosstalk present (12 of 15 mates lit and in time); it rejects only when REQUIRECROSSTALK is true (here: %s)\n",
            REQUIRECROSSTALK ? "true" : "false");
  }

  // ---- accumulators and bookkeeping ----------------------------------------------------
  std::vector<double> sum(PRE+POST+1, 0.0);
  int n = 0, nfiles = 0, nEvents = 0;
  int rNoOutlier = 0, rMultiOutlier = 0, rHeadroom = 0, rNotGlobalMin = 0, rEdge = 0, rPile = 0;
  int rNotDominant = 0, rBand = 0;
  int rFloorOrDropout = 0, rNoCrosstalk = 0, nUnreadable = 0;   // crosstalkremoval
  int rOtherSourcePixel = 0;                                     // crosstalkremoval version 2
  int rNotSaturated = 0, rSourceDropout = 0, nNotListed = 0;     // SATURATEDSOURCE, EVENTLIST
  FILE* satOut = nullptr;                                        // SATURATEDSOURCE: the floor run of every accepted image
  if(SATURATEDSOURCE && dumpdir && dumpdir[0]){
    satOut = fopen(TString::Format("%s/saturation.txt", dumpdir), "w");
    fprintf(satOut, "# pulse  file  tree  event  channel  floor_run_samples  first_floor_sample  last_floor_sample   (floor: raw <= %g ADC)\n", kFloorADC);
  }
  std::set<std::string> wanted;                                  // EVENTLIST: "<file> <entry>"
  if(EVENTLIST && EVENTLIST[0]){ std::ifstream in(EVENTLIST); std::string fl; long en; while(in >> fl >> en) wanted.insert(fl + " " + std::to_string(en)); }
  double fwhmSum = 0;
  const double abin[4] = {AMIN, 400, 1000, 4000};
  double fwBin[3] = {0,0,0}, ovBin[3] = {0,0,0}; int nBin[3] = {0,0,0};

  std::vector<TString> names;
  { std::ifstream in(filelist); std::string l; while(std::getline(in, l)) if(!l.empty()) names.push_back(l.c_str()); }

  for(auto& fn : names){
    if(n >= NMAX) break;
    TFile f(fn); TTree* t = f.IsZombie() ? nullptr : (TTree*)f.Get(treename); if(!t){ nUnreadable++; continue; } nfiles++;
    IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev);

    for(long e = 0; e < t->GetEntries() && n < NMAX; e++){
      if(!wanted.empty() && !wanted.count(std::string(gSystem->BaseName(fn.Data())) + " " + std::to_string(e))){ nNotListed++; continue; }
      t->GetEntry(e); nEvents++;

      // ---- first pass over the camera: pulse height of every pixel in the trigger window ----
      int bestC = -1, nOut = 0, nAbove5s = 0;
      double bestA = 0, secondA = 0, bOut = 0, sigOut = 0;
      std::vector<Int_t> trOut;
      // per-pixel record of this event, so the camera can be redrawn later without ROOT
      std::vector<double> evB(NCH, -1), evA(NCH, -1);
      std::vector<int> evPeak(NCH, -1);     // crosstalkremoval: each pixel's own peak bin
      bool atFloor = false;                 // crosstalkremoval: any pixel at the ADC floor, in the pulse or a dropout
      std::vector<char> evFloor(NCH, 0);    // SATURATEDSOURCE: which pixels touch the floor
      for(int c = 0; c < NCH; c++){
        std::vector<Int_t> tr = ev->GetSignalValue(c);
        if(tr.size() < (size_t)(W1+1)) continue;
        std::vector<Int_t> s(tr); std::nth_element(s.begin(), s.begin()+s.size()/2, s.end());
        double b = s[s.size()/2];
        if(b < BASELO || b > BASEHI) continue;                       // not a real pixel
        int peakBin = std::min_element(tr.begin()+W0, tr.begin()+W1+1) - tr.begin();
        int mw = tr[peakBin];
        double Awin = b - mw;
        evPeak[c] = peakBin;
        if(*std::min_element(tr.begin(), tr.begin()+kLastUsableSample+1) <= kFloorADC){ atFloor = true; evFloor[c] = 1; }
        // noise of this pixel, for the second-pulse threshold and the record
        std::vector<double> dev; dev.reserve(tr.size()); for(int v : tr) dev.push_back(fabs(v-b));
        std::nth_element(dev.begin(), dev.begin()+dev.size()/2, dev.end());
        double sg = 1.4826*dev[dev.size()/2]; if(sg < 1) sg = 1;
        evB[c] = b; evA[c] = Awin;
        if(Awin >= AMIN) nOut++; else if(Awin >= 5*sg) nAbove5s++;
        if(Awin > bestA){ secondA = bestA; bestA = Awin; bestC = c; trOut = tr; bOut = b; sigOut = sg; }
        else if(Awin > secondA) secondA = Awin;
      }
      if(bestA < AMIN){ rNoOutlier++; continue; }             // nothing in the trigger window
      // relaxed rules: the brightest of the source's 15 SIAB mates and the brightest pixel outside its SIAB
      double maxMate = 0, maxOutside = 0; int maxMatePix = -1;
      for(int c = 0; c < NCH; c++){
        if(c == bestC || evA[c] < 0) continue;
        if(c/kPixelsPerSIAB == bestC/kPixelsPerSIAB){ if(evA[c] > maxMate){ maxMate = evA[c]; maxMatePix = c; } }
        else if(evA[c] > maxOutside) maxOutside = evA[c];
      }
      if(SELMODE == 0){
        if(nOut > 1){ rMultiOutlier++; continue; }            // a multi-pixel image, not a noise image
      } else if(SIABFRAC > 0){                                // relaxed: the mates may carry crosstalk up to SIABFRAC
        if(maxOutside >= DOMFRAC*bestA || maxMate >= SIABFRAC*bestA){ rNotDominant++; continue; }
      } else {
        if(secondA >= DOMFRAC*bestA){ rNotDominant++; continue; }   // no pixel dominates the image
      }
      if(BANDHI > 0 && (bestA < BANDLO || bestA > BANDHI)){ rBand++; continue; }
      int outlier = bestC;

      // ---- the chosen pixel ----
      std::vector<Int_t>& tr = trOut; double b = bOut, sig = sigOut;
      int imin = std::min_element(tr.begin()+W0, tr.begin()+W1+1) - tr.begin();   // minimum in the window
      double A = b - tr[imin];
      int satFirst = -1, satLast = -1;                                             // SATURATEDSOURCE: the floor run
      if(SATURATEDSOURCE){
        if(tr[imin] > kFloorADC){ rNotSaturated++; continue; }                     // the source is not saturated
        satFirst = imin; while(satFirst > 0 && tr[satFirst-1] <= kFloorADC) satFirst--;
        satLast = imin;  while(satLast < (int)tr.size()-1 && tr[satLast+1] <= kFloorADC) satLast++;
        bool dropout = satFirst < kSatRunFirst || satLast > kSatRunLast || satLast - satFirst + 1 > kSatRunMax;
        for(int k = 0; k <= kLastUsableSample && !dropout; k++) if(tr[k] <= kFloorADC && (k < satFirst || k > satLast)) dropout = true;
        if(dropout){ rSourceDropout++; continue; }
        imin = satFirst;                                                           // t = 0 at the first floor sample
      } else if(tr[imin] < HEADROOM){ rHeadroom++; continue; }                     // too close to saturation
      int iglob = std::min_element(tr.begin(), tr.end()) - tr.begin();
      if(tr[iglob] < tr[imin]){ rNotGlobalMin++; continue; }                       // a bigger pulse elsewhere
      if(imin < PRE || imin+POST >= (int)tr.size()){ rEdge++; continue; }
      bool pile = false; double thr = std::max(0.2*A, 2.5*sig);
      const int isoAfter = ISO + (SATURATEDSOURCE ? satLast - satFirst : 0);       // a saturated pulse is wider at the floor
      for(int k = -PRE; k < POST; k++){
        if((k >= -ISO && k <= isoAfter) || (k+1 >= -ISO && k+1 <= isoAfter)) continue;
        if(b - tr[imin+k] > thr && b - tr[imin+k+1] > thr){ pile = true; break; }
      }
      if(pile){ rPile++; continue; }

      // ---- crosstalkremoval: no pixel of the event may touch the ADC floor ----
      if(SATURATEDSOURCE){                                                        // the source's own run is allowed
        bool other = false; for(int c = 0; c < NCH; c++) if(c != outlier && evFloor[c]) other = true;
        if(other){ rFloorOrDropout++; continue; }
      } else if(atFloor){ rFloorOrDropout++; continue; }

      // ---- crosstalkremoval: the crosstalk must be there ----
      int nLit = 0, nTimed = 0; double medianRatio = 0;
      CheckCrosstalkPresent(outlier, evA, evPeak, nLit, nTimed, medianRatio);
      const bool hasCrosstalk = (nTimed >= kMinTimedPixels);
      // primary pulse width (FWHM, samples), written for every image so glitches (P77: 2-3 samples wide, no undershoot,
      // against ~4.8 for the electronics' pulse) can be flagged later. Information only, not a cut (2026-11-03).
      double half = b - A/2; int l = imin, r = imin;
      while(l > 0 && tr[l] < half) l--;
      while(r < (int)tr.size()-1 && tr[r] < half) r++;
      const double fl = l + (half-tr[l])/(double)(tr[l+1]-tr[l]);
      const double fr = r - (half-tr[r])/(double)(tr[r-1]-tr[r]);
      if(checks) fprintf(checks, "%d %s %s %ld %d %.1f %d %.3f %d %d %.3f %.3f %d %.3f %.2f\n", hasCrosstalk ? 1 : 0, gSystem->BaseName(fn.Data()),
                         treename, e, outlier, A, imin, secondA/bestA, nLit, nTimed, medianRatio,
                         maxMate/bestA, maxMatePix >= 0 ? evPeak[maxMatePix] - imin : -99, maxOutside/bestA, fr-fl);
      if(kPrintEveryImage)
        printf("image %s E%ld pixel %d: %.0f PE, peak bin %d, 2nd/1st %.3f, SIAB lit %d of 15, in time %d, median ratio %.3f -> %s\n",
               gSystem->BaseName(fn.Data()), e, outlier, A/kADCperPE, imin, secondA/bestA, nLit, nTimed, medianRatio,
               hasCrosstalk ? "kept" : "no crosstalk");
      if(!hasCrosstalk){ rNoCrosstalk++; if(REQUIRECROSSTALK) continue; }   // counted either way; rejects only if required

      // ---- crosstalkremoval version 2: only images of the chosen source pixel go on ----
      if(SOURCEPIXEL >= 0 && outlier != SOURCEPIXEL){ rOtherSourcePixel++; continue; }

      // ---- accepted: add the normalised pulse (negative going, exactly -1 at t = 0) ----
      for(int k = -PRE; k <= POST; k++) sum[k+PRE] += (tr[imin+k]-b)/A;

      fwhmSum += fr-fl;                                       // fl, fr: the FWHM computed before the checks line
      for(int q = 0; q < 3; q++) if(A >= abin[q] && A < abin[q+1]){
        fwBin[q] += fr-fl; nBin[q]++;
        double ov = 0; for(int k = 10; k <= 40; k++) ov = std::max(ov, (b-tr[imin+k])/A*-1.0);
        ovBin[q] += ov;
      }

      if(idx){
        fprintf(idx, "%04d %s %s %ld %d %.1f %.1f %d %d\n", n+1, gSystem->BaseName(fn.Data()), treename, e, outlier, b, A, imin, nAbove5s);
        if(satOut) fprintf(satOut, "%04d %s %s %ld %d %d %d %d\n", n+1, gSystem->BaseName(fn.Data()), treename, e, outlier, satLast - satFirst + 1, satFirst, satLast);
        FILE* po = fopen(TString::Format("%s/pulse_%04d.txt", dumpdir, n+1), "w");
        fprintf(po, "# %s tree %s event %ld channel %d ; baseline %.1f ADC (median of trace), amplitude %.1f ADC, minimum at sample %d\n",
                gSystem->BaseName(fn.Data()), treename, e, outlier, b, A, imin);
        fprintf(po, "# full trace, %zu samples of %g ns. columns: sample  t_ns(0=minimum)  raw_ADC  normalised=(raw-baseline)/amplitude  in_window(1=used for the average)\n",
                tr.size(), dt_ns);
        for(int k = 0; k < (int)tr.size(); k++)
          fprintf(po, "%d %g %d %.6f %d\n", k, (k-imin)*dt_ns, tr[k], (tr[k]-b)/A, (k >= imin-PRE && k <= imin+POST) ? 1 : 0);
        fclose(po);
      }
      n++;
    }
    delete ev;
  }
  if(idx) fclose(idx);
  if(checks) fclose(checks);
  if(satOut) fclose(satOut);

  // ---- summary --------------------------------------------------------------------------
  printf("files read: %d, events looked at: %d\n", nfiles, nEvents);
  if(SELMODE == 0)
    printf("selection: mode 0, exactly one pixel with A >= %g ADC in bins %d-%d", AMIN, W0, W1);
  else if(SIABFRAC > 0)
    printf("selection: mode 1, brightest pixel >= %g ADC in bins %d-%d, pixels outside its SIAB below %.0f%% of it, its SIAB mates below %.0f%%",
           AMIN, W0, W1, 100*DOMFRAC, 100*SIABFRAC);
  else
    printf("selection: mode 1, brightest pixel >= %g ADC in bins %d-%d with the 2nd brightest below %.0f%% of it", AMIN, W0, W1, 100*DOMFRAC);
  if(BANDHI > 0) printf(", amplitude %g-%g ADC (%.0f-%.0f pe)", BANDLO, BANDHI, BANDLO/24.1, BANDHI/24.1);
  printf(", lowest sample >= %g ADC, pile-up exemption +-%d samples\n", HEADROOM, ISO);
  printf("rejected events: no pixel above AMIN in the window %d, more than one pixel above AMIN %d, no dominant pixel %d, outside the amplitude band %d\n",
         rNoOutlier, rMultiOutlier, rNotDominant, rBand);
  printf("rejected outliers: too close to saturation %d, bigger pulse elsewhere in the trace %d, window at edge %d, second pulse in window %d\n",
         rHeadroom, rNotGlobalMin, rEdge, rPile);
  printf("crosstalkremoval rejected: pixel at the ADC floor or dropout %d, crosstalk not present %d; unreadable files %d\n",
         rFloorOrDropout, REQUIRECROSSTALK ? rNoCrosstalk : 0, nUnreadable);
  if(!REQUIRECROSSTALK) printf("crosstalkremoval relaxed: crosstalk not required; %d kept images have fewer than %d of 15 mates lit and in time\n",
                               rNoCrosstalk, kMinTimedPixels);
  if(SOURCEPIXEL >= 0) printf("crosstalkremoval version 2: images with crosstalk whose brightest pixel is not %d: %d\n", SOURCEPIXEL, rOtherSourcePixel);
  if(SATURATEDSOURCE) printf("SATURATEDSOURCE: source not saturated %d, source floor run outside samples %d-%d / longer than %d / another floor sample (dropout) %d; another pixel at the floor %d (in the floor count above)\n",
                             rNotSaturated, kSatRunFirst, kSatRunLast, kSatRunMax, rSourceDropout, rFloorOrDropout);
  if(!wanted.empty()) printf("EVENTLIST %s: %zu entries listed, %d entries of the files read not listed (skipped)\n", EVENTLIST, wanted.size(), nNotListed);
  printf("pulses averaged: %d   mean FWHM %.2f samples = %.1f ns\n", n, n ? fwhmSum/n : 0, n ? fwhmSum/n*dt_ns : 0);
  for(int q = 0; q < 3; q++) if(nBin[q])
    printf("  amplitude %4.0f-%4.0f ADC: %4d pulses, mean FWHM %.2f samples, mean overshoot %.3f\n", abin[q], abin[q+1], nBin[q], fwBin[q]/nBin[q], ovBin[q]/nBin[q]);
  if(n == 0) return;

  FILE* o = fopen(outfile, "w");
  fprintf(o, "750 1\n");
  double ovmax = 0; int kov = 0;
  for(int k = -PRE; k <= POST; k++){
    double v = sum[k+PRE]/n;
    fprintf(o, "%g %.6f\n", k*dt_ns, v);
    if(v > ovmax){ ovmax = v; kov = k; }
  }
  fprintf(o, "*\n"); fclose(o);
  printf("template written to %s : %d points, %g ns spacing, t=0 at the minimum\n", outfile, PRE+POST+1, dt_ns);
  printf("max overshoot %.3f of the amplitude at %+g ns\n", ovmax, kov*dt_ns);
  int pts[] = {-200,-100,-50,-30,-20,-10,0,10,20,30,50,100,200,300,500,1000};
  for(int p : pts){ int k = (int)round(p/dt_ns); if(k >= -PRE && k <= POST) printf("  t=%+5d ns  %.4f\n", p, sum[k+PRE]/n); }
}
