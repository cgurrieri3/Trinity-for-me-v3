// =====================================================================================
//  scanAllSignal.C  (crosstalkremoval/allsignal, new 2026-11-14) - plan ~/.claude/plans/i-have-updates-on-dreamy-rain.md step 1.4b
//  (the PI's method, DECISIONS 76-81). = ../multisiab/scanMultiSIAB.C (md5 2191473b, the scan of multisiab/scan_all) with:
//    1  the hardware trigger cell read in the SAME GetEntry: Event::GetROIMusicID() (ExACT Event.h:89) -> branches nroi_all, nroi,
//       roimusic[nroi] (raw vector, first 64 values), trig_cell, trig_SIAB, trig_fallback, cell_best_ADC.
//       Cell -> MUSIC position m = IUtilities::GetMUSICPosition(cell) (ExACT's own MUSICs table, IUtilities.h:421) -> pixels 8m..8m+7
//       (IUtilities::GetMaximumPixelID, IUtilities.cpp:99-106) -> SIAB = pixel/16 = m/2 (every MUSIC lies inside one SIAB).
//       Trigger SIAB (DECISIONS 78 + R1 check 2026-11-14, allsignal/R1_roicheck.txt):
//         a record = 1-2 values, all in 0..31 (data: always 2 equal values; the HLED tree has 36 zeros = no record);
//         several distinct cells -> the one whose MUSIC holds the brightest pixel;
//         trig_fallback 0 = the cell's SIAB; 1 = no record -> the brightest pixel's SIAB; 2 = the cell's SIAB has no pixel
//         >= AS_PRIMADC raw (R1: 20241012 cell 24 = MUSIC 5 = P40-47 recorded with ~100 ADC there) -> the brightest pixel's SIAB.
//    2  classes at the PI's rule (DECISIONS 77, 79): primaries = in the trigger SIAB its brightest pixel + pixels with raw
//       y > AS_PRIMFRAC (0.20) x that brightest y and y >= AS_PRIMADC (240 ADC); in every other SIAB pixels with y > AS_PRIMADC;
//       saturated pixels always (readable, not flat pixels only, as the old candidates). No connection rule. y = the RAW clipped
//       amplitude (pedestal - min 230-250, also when saturated). Set 0-3 as before but counted on SIABs / quadrants with
//       primaries (set_new, nSIAB_new, nQuad_new, nprim, cprim[nc] = 1 for a primary); burst_new = the brightest pixel or a primary
//       on its burst night (left out of the new collection as rule c). Stored: up to AS_CAP (5) per night per new set 0-3, bit 1 << (12 + set).
//    3  forced events MS_FORCELIST (night file entry; lists/forced_old.txt = pages_v5 + multisiab step 3.4 lists) stored whatever
//       their class or reason, bit 65536 (old vs new event by event).
//  Old rules a-f, the old classes at 482 / 200 ADC, the old per-cut storing (bits 0-7, MS_CAP 5 as scan_all: these events are
//  the multisiab lists, so also forced - no extra events) and the flasher examples (bits 8-11) are UNCHANGED: candidates.txt
//  columns 1-29 and the old counts.txt lines must equal multisiab/scan_all for the same night (1-night test); new columns follow.
//  Switchable cout (MS_VERBOSE): 1 = per stored event the trigger cell, fallback and the new primaries + the old FindSources check;
//  2 = every event.
//  Usage: scanAllSignal("<file list>", "<outdir>", "<night>"), settings from MS_* / AS_* (run_scanAllSignal.sh)
//  ----- old header (scanMultiSIAB.C), still true for rules a-f and the old classes -----
//  scanMultiSIAB.C  (crosstalkremoval/multisiab, new 2026-11-12) - Part 3, step 3.1 of the plan
//  ~/.claude/plans/continuring-to-work-in-enumerated-quasar.md: sources over several SIABs and quadrants.
//
//  = ../multiprimary/scanNsource.C with its rule b ("no pixel outside the primary's SIAB >= 20 PE") taken out, read at the
//  LOWER of the two cuts (200 ADC), so that both collections (cut 482 ADC and cut 200 ADC) come from one scan. Raw traces
//  are stored, so the classes can be counted again later with another rule without reading the nights again.
//
//  Rules (the first failed is the event's reason; a, d, e, f as scanNsource.C):
//    a  the brightest pixel of the camera (largest y = pedestal - raw in samples 230-250, readable, not flat) >= the lower
//       cut (MS_CUTLO, 200 ADC)                                                                     [a_brightest_below]
//    b  NEW: flasher (MS_FLASHRULE 3, default since 2026-11-12 evening; your "too much is being kept from the flasher" with the
//       calibration script's cut): flasher = camera mean amplitude >= MS_FLASHMEAN (500 ADC) OR every quadrant lit.
//       Camera mean = the flasher calibration script's variable (ExACT Pulse::GetAmplitude() = pedestal mean 0-99 - min 230-250, >= 0,
//       summed over the 256 channels / 256, IUtilities::GetEventAmplitudeSum). 500 ADC: bright flashes are >= 700 ADC on 146 of the
//       159 nights (FlatfieldResiduals medianFlashADC, flashlevels.txt) and every event >= 500 on 8 test nights is flash-like, while
//       real events reach 360 ADC (bright sources whose crosstalk lights 1-3 quadrants). Every quadrant lit = the dimmest quadrant's
//       median y >= MS_FLASHQ (100 ADC) and >= MS_FLASHSIG (3; 4 kept 20251019 dim flashes at 3.4-4.0 x) x the event noise (median pedestal rms; noise alone gives about 2 x rms, up to 2.7 x on 8 nights):
//       the dim flashes (150-320 ADC camera mean: 20241022 at 42 V, 20250915, 20251019, 20251027), which overlap the real events' camera
//       mean. The calibration scripts' own cuts are logged (flash_v1/v2) and selectable: MS_FLASHRULE 2 = the two-bias
//       CalibrationFactor.cpp (/data/TrinityLabComputer/TrinityDemonstrator, 2026-11-05: 44 V 960 / from 20250629 800 / from 20251017
//       835 / from 20251204 650; 41.5 V 350 / from 20250629 200; other bias no cut), 1 = the single-cut copy on /projects (960; < 20241001
//       350; >= 20241017 835; >= 20251204 700); 0 = every quadrant lit only. Bias = the event's 4 hv values averaged, rounded to 0.1 V
//       (read after GetEntry; the two-bias script reads it before = the previous event's). The two-bias cut kept 117 flashes on
//       20241022 (42 V, no cut) and 48 on 20250820 (754-794 < 800), and 3,454 dim 44 V flashes on 20251019 (DECISIONS 69-70).
//       Backups: .bak20261112_v2median (camera median >= 100: removed real events), .bak20261112_v3quadrant (every quadrant lit only),
//       .bak20261112_v4calib (calibration script cut).                                               [b_flasher]
//    c  burst glitch rule (../burst_nights.txt), per cut: the brightest pixel or ANY pixel >= the cut on its burst night
//       (scanNsource: only the primary's SIAB) -> the event is left out of THAT cut's collection    [c_burst_night_<cut>]
//    d  ADC floor: a pixel with floor samples must show one clean saturation run inside 200-299, <= 30 long [d_floor_dropout]
//    e  event health of the brightest pixel and the camera (scan2primary.C k)                       [e_drift, e_droop, e_noisy]
//    f  MS_FLATSKIP 1: the "20 flat channels" state left out                                         [f_flat]
//  Classes, per cut X (482 and 200 ADC), from the RAW signal: candidates = readable, not flat pixels with y >= X.
//    set 0 = candidates in 1 SIAB (the multiprimary case)
//    set 1 = >= 2 SIABs, all in one quadrant
//    set 2 = >= 2 quadrants, one SIAB each
//    set 3 = >= 2 quadrants and >= 2 SIABs in at least one of them
//    (-1 = the brightest pixel is below X). The class can change once the crosstalk is subtracted (step 3.3 logs it).
//  Per touched SIAB (a "group"): its brightest candidate, how many candidates are connected to it through candidates of the
//  same SIAB (touching incl. diagonals = fitNsource.h FindSources rule), how many are not. For the brightest pixel's SIAB this
//  is FindSources exactly (cout check MS_VERBOSE >= 1 at the 482 cut).
//  Quadrant index q = 2 (y/8) + x/8 of the sky-up camera bin (CameraBin): Q3 = SIABs 0,1,4,5; Q2 = 2,3,6,7; Q1 = 8,9,12,13;
//  Q0 = 10,11,14,15 (checkquad.C, 2026-11-12: every SIAB is a 4 x 4 block inside one quadrant).
//
//  Stored (tree "events" in events.root, 256 raw traces + the classes): per night up to MS_CAP events per cut and set 1-3
//  (MS_CAP0 for set 0, default 0); the whole night is read so the counts are complete. Every event passing a is listed in
//  candidates.txt (classes, groups, reason, stored or not).
//  Usage: scanMultiSIAB("<file list>", "<outdir>", "<night>"), settings from MS_* (run_scanMultiSIAB.sh)
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "Pulse.h"
#include "IUtilities.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "../multiprimary/fitNsource.h"
#include <TFile.h>
#include <TTree.h>
#include <TSystem.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <set>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ascan {
  const int    kPixels = 256, kSamples = 512, kPPS = 16, kSIABs = 16, kLastUsable = 499;
  const double kFloorADC = 1, kBaseLo = 3000, kBaseHi = 4100, kFlatADC = 3.0;
  const int    kFlatChannels[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};
  const int    kFlatFirst = 150, kFlatLast = 219, kFlatMin = 15;                                  // buildtemplates.C FLATSKIP
  const int    kSatRunFirst = 200, kSatRunLast = 299, kSatRunMax = 30;                          // buildtemplate.C SATURATEDSOURCE
  const int    kNCuts = 2;                                                                       // [0] = high cut (482), [1] = low cut (200)
  double Env(const char* name, double def){ const char* v = gSystem->Getenv(name); return (v && v[0]) ? atof(v) : def; }
  double Median(std::vector<double> v){ if(v.empty()) return 0; std::nth_element(v.begin(), v.begin()+v.size()/2, v.end()); return v[v.size()/2]; }
  struct Health { double sig = 0, drift = 0; };
  Health HealthOf(const std::vector<Int_t>& tr){ Health h; std::vector<double> all(tr.begin(), tr.end()); const double b = Median(all);
    std::vector<double> dev; dev.reserve(all.size()); for(double v : all) dev.push_back(fabs(v - b)); h.sig = 1.4826*Median(dev);
    if((int)tr.size() >= kSamples){ std::vector<double> f(all.begin(), all.begin()+100), l(all.end()-100, all.end()); h.drift = fabs(Median(l) - Median(f)); }
    return h; }
  // the flasher calibration script's cut (ADC, camera mean amplitude) for a night and bias; -1 = no cut (see the header, rule b)
  double CalibFlashCut(int ver, int night, double bias){
    if(ver == 1){ double c = 960; if(night < 20241001) c = 350; if(night >= 20241017) c = 835; if(night >= 20251204) c = 700; return c; }
    if(fabs(bias - 44.0) < 0.01){ double c = 960; if(night >= 20250629) c = 800; if(night >= 20251017) c = 835; if(night >= 20251204) c = 650; return c; }
    if(fabs(bias - 41.5) < 0.01){ double c = 350; if(night >= 20250629) c = 200; return c; }
    return -1; }
  int QuadOf(int pix){ int x, y; CameraBin(pix, &x, &y); return 2*(y/8) + x/8; }
  int QuadOfSIAB(int s){ return QuadOf(s*kPPS); }

  // one touched SIAB at a cut: its brightest candidate and the candidates connected to it (FindSources rule) or not
  struct Group { int siab = -1, quad = -1, top = -1; double topADC = 0, topRatio = 0; bool topSat = false, trig = false; std::vector<int> connected, unconnected, prim; };
  // the event at one cut: groups ordered by their brightest candidate (largest first), and the set
  struct Classes { int set = -1, nSIAB = 0, nQuad = 0, nCand = 0; std::vector<Group> groups; };

  Classes Classify(const std::vector<double>& y, const std::vector<double>& rms, const std::vector<char>& use, const std::vector<char>& sat, double cut){
    Classes C; std::vector<std::vector<int>> cand(kSIABs);
    for(int c = 0; c < kPixels; c++) if(use[c] && y[c] >= cut){ cand[c/kPPS].push_back(c); C.nCand++; }
    for(int s = 0; s < kSIABs; s++){ if(cand[s].empty()) continue;
      Group G; G.siab = s; G.quad = QuadOfSIAB(s);
      G.top = *std::max_element(cand[s].begin(), cand[s].end(), [&](int a, int b){ return y[a] < y[b]; }); G.topADC = y[G.top]; G.topSat = sat[G.top]; G.topRatio = rms[G.top] > 0 ? y[G.top]/rms[G.top] : 0;
      // connected to the SIAB's brightest through candidates of the same SIAB (touching incl. diagonals, fitNsource.h FindSources)
      std::vector<char> in(kPixels, 0); std::vector<int> cl = {G.top}; in[G.top] = 1;
      for(size_t k = 0; k < cl.size(); k++){ int x0, y0; CameraBin(cl[k], &x0, &y0);
        for(int c : cand[s]){ if(in[c]) continue; int x, yy; CameraBin(c, &x, &yy); if(std::abs(x - x0) <= 1 && std::abs(yy - y0) <= 1){ in[c] = 1; cl.push_back(c); } } }
      for(int c : cand[s]) (in[c] ? G.connected : G.unconnected).push_back(c);   // connected includes the SIAB's brightest
      C.groups.push_back(G); }
    std::sort(C.groups.begin(), C.groups.end(), [](const Group& a, const Group& b){ return a.topADC > b.topADC; });
    C.nSIAB = C.groups.size(); std::set<int> qs; std::vector<int> perQ(4, 0);
    for(const Group& G : C.groups){ qs.insert(G.quad); perQ[G.quad]++; } C.nQuad = qs.size();
    if(C.nSIAB == 0) C.set = -1; else if(C.nSIAB == 1) C.set = 0; else if(C.nQuad == 1) C.set = 1;
    else C.set = *std::max_element(perQ.begin(), perQ.end()) >= 2 ? 3 : 2;
    return C; }

  // groups as text: S<siab>Q<quad>:P<top>:<ADC>[S]:n<connected>u<unconnected>:r<top's ADC / its pedestal rms>, ';'-separated ("-" = none)
  std::string GroupText(const Classes& C){ std::string s;
    for(const Group& G : C.groups){ if(!s.empty()) s += ";";
      s += Form("S%dQ%d:P%d:%.0f%s:n%zuu%zu:r%.1f", G.siab, G.quad, G.top, G.topADC, G.topSat ? "S" : "", G.connected.size(), G.unconnected.size(), G.topRatio); }
    return s.empty() ? std::string("-") : s; }

  // ---- new 2026-11-14: the trigger cell and the PI's primaries ----
  struct Trig { int nroi = 0, cell = -1, siab = -1, fallback = 0; double cellBest = -1; };
  Trig TriggerOf(const std::vector<Int_t>& roi, const std::vector<double>& y, const std::vector<char>& use, int top, double primADC){
    Trig T; T.nroi = roi.size();
    bool valid = !roi.empty() && roi.size() <= 2; for(int v : roi) if(v < 0 || v > 31) valid = false;
    if(!valid){ T.fallback = 1; T.siab = top/kPPS; return T; }
    std::set<int> cells(roi.begin(), roi.end());
    for(int cell : cells){ const int m = IUtilities::GetMUSICPosition(cell); double b = -1e9;
      for(int c = 8*m; c < 8*m + 8; c++) if(use[c]) b = std::max(b, y[c]);
      if(T.cell < 0 || b > T.cellBest){ T.cell = cell; T.cellBest = b; } }
    T.siab = IUtilities::GetMUSICPosition(T.cell)/2;                       // MUSIC m = pixels 8m..8m+7, SIAB = pixel/16 = m/2
    double sb = -1e9; for(int c = kPPS*T.siab; c < kPPS*(T.siab + 1); c++) if(use[c]) sb = std::max(sb, y[c]);
    if(sb < primADC){ T.fallback = 2; T.siab = top/kPPS; }
    return T; }
  // primaries at the PI's rule; prim[c] = 1 for a primary
  Classes ClassifyPI(const std::vector<double>& y, const std::vector<double>& rms, const std::vector<char>& use, const std::vector<char>& sat,
                     int trigSIAB, double primADC, double primFrac, std::vector<char>& prim){
    Classes C; prim.assign(kPixels, 0);
    for(int s = 0; s < kSIABs; s++){ std::vector<int> P;
      if(s == trigSIAB){ int t = -1; for(int c = kPPS*s; c < kPPS*(s + 1); c++) if(use[c] && (t < 0 || y[c] > y[t])) t = c;
        if(t >= 0 && y[t] >= primADC) for(int c = kPPS*s; c < kPPS*(s + 1); c++) if(use[c] && (c == t || sat[c] || (y[c] > primFrac*y[t] && y[c] >= primADC))) P.push_back(c); }
      else for(int c = kPPS*s; c < kPPS*(s + 1); c++) if(use[c] && (sat[c] || y[c] > primADC)) P.push_back(c);
      if(P.empty()) continue;
      Group G; G.siab = s; G.quad = QuadOfSIAB(s); G.trig = s == trigSIAB; G.prim = P;
      G.top = *std::max_element(P.begin(), P.end(), [&](int a, int b){ return y[a] < y[b]; }); G.topADC = y[G.top]; G.topSat = sat[G.top]; G.topRatio = rms[G.top] > 0 ? y[G.top]/rms[G.top] : 0;
      for(int c : P) prim[c] = 1; C.nCand += P.size(); C.groups.push_back(G); }
    std::sort(C.groups.begin(), C.groups.end(), [](const Group& a, const Group& b){ return a.topADC > b.topADC; });
    C.nSIAB = C.groups.size(); std::set<int> qs; std::vector<int> perQ(4, 0);
    for(const Group& G : C.groups){ qs.insert(G.quad); perQ[G.quad]++; } C.nQuad = qs.size();
    if(C.nSIAB == 0) C.set = -1; else if(C.nSIAB == 1) C.set = 0; else if(C.nQuad == 1) C.set = 1;
    else C.set = *std::max_element(perQ.begin(), perQ.end()) >= 2 ? 3 : 2;
    return C; }
  // new groups as text: [T]S<siab>Q<quad>:P<brightest primary>:<ADC>[S]:p<primaries> (T = trigger SIAB), ';'-separated ("-" = none)
  std::string GroupTextPI(const Classes& C){ std::string s;
    for(const Group& G : C.groups){ if(!s.empty()) s += ";"; s += Form("%sS%dQ%d:P%d:%.0f%s:p%zu", G.trig ? "T" : "", G.siab, G.quad, G.top, G.topADC, G.topSat ? "S" : "", G.prim.size()); }
    return s.empty() ? std::string("-") : s; }
}

void scanAllSignal(const char* filelist, const char* outdir, const char* night)
{
  using namespace ascan;
  const double CUT[kNCuts] = {Env("MS_CUTHI", 482), Env("MS_CUTLO", 200)};
  const int    FLASHRULE = (int)Env("MS_FLASHRULE", 3);  // rule b: 3 = camera mean >= FLASHMEAN or every quadrant lit; 2/1 = calibration script two-bias / single cut; 0 = quadrants only
  const double FLASHMEAN = Env("MS_FLASHMEAN", 500);     // ADC, camera mean amplitude (calibration script variable)
  const double FLASHQ = Env("MS_FLASHQ", 100), FLASHSIG = Env("MS_FLASHSIG", 3);   // every quadrant lit: dimmest quadrant's median >= FLASHQ and >= FLASHSIG x noise
  const int    W0 = fit2p::kW0, W1 = fit2p::kW1;
  const double SELDROOPMAX = Env("MS_SELDROOPMAX", 30), FRACDROOPMAX = Env("MS_FRACDROOPMAX", 0.05), SIGRATIOMAX = Env("MS_SIGRATIOMAX", 3.0);
  const int    FLATSKIP = (int)Env("MS_FLATSKIP", 1), CAP = (int)Env("MS_CAP", 10), CAP0 = (int)Env("MS_CAP0", 0);
  // examples for the flasher rule, per night up to CAPFLASH of each: removed by the camera mean (bit 8); removed by every quadrant lit
  // only (camera mean < FLASHMEAN, the dim flashes, bit 9); kept with camera mean >= 250 ADC (bright real events, bit 10); kept with the
  // dimmest quadrant >= 0.75 x its line (closest to the quadrant rule, bit 11)
  const int    CAPFLASH = (int)Env("MS_CAPFLASH", 3);
  const int    VERBOSE = (int)Env("MS_VERBOSE", 0);   // 1: per stored event its groups + the FindSources check; 2: every event passing a
  const TString BURST = gSystem->Getenv("MS_BURST") ? gSystem->Getenv("MS_BURST") : "../burst_nights.txt";
  const int    capOf[4] = {CAP0, CAP, CAP, CAP};
  // new 2026-11-14: the PI's rule + forced events
  const double PRIMADC = Env("AS_PRIMADC", 240), PRIMFRAC = Env("AS_PRIMFRAC", 0.20);
  const int    CAPNEW = (int)Env("AS_CAP", 5);
  const TString FORCELIST = gSystem->Getenv("MS_FORCELIST") ? gSystem->Getenv("MS_FORCELIST") : "";
  std::set<std::string> forced; if(FORCELIST.Length()){ std::ifstream in(FORCELIST.Data()); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue;
    std::istringstream ss(l); std::string n, fn; long long e; if(ss >> n >> fn >> e && n == night) forced.insert(fn + " " + std::to_string(e)); } }
  std::set<int> burstPix; { std::ifstream in(BURST.Data()); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue;
    std::istringstream ss(l); int p; std::string n; if(ss >> p >> n && n == night) burstPix.insert(p); } }
  const TString settings = TString::Format("cuts %.0f and %.0f ADC (raw y = pedestal - raw, samples %d-%d); flasher rule %d (3 = camera mean >= %.0f ADC or every quadrant lit: dimmest quadrant >= %.0f ADC and >= %.1f x noise; examples %d per kind); SELDROOPMAX %.0f FRACDROOPMAX %.2f SIGRATIOMAX %.1f; FLATSKIP %d; caps per cut: set0 %d, sets1-3 %d; burst pixels tonight %zu (%s); NEW: PI rule primaries trigger SIAB brightest + > %.2f x it and >= %.0f ADC, other SIABs > %.0f ADC, saturated always; new sets cap %d; forced %zu tonight (%s)",
                                           CUT[0], CUT[1], W0, W1, FLASHRULE, FLASHMEAN, FLASHQ, FLASHSIG, CAPFLASH, SELDROOPMAX, FRACDROOPMAX, SIGRATIOMAX, FLATSKIP, CAP0, CAP, burstPix.size(), BURST.Data(), PRIMFRAC, PRIMADC, PRIMADC, CAPNEW, forced.size(), FORCELIST.Length() ? FORCELIST.Data() : "none");
  printf("scanAllSignal %s: %s\n", night, settings.Data());
  gSystem->mkdir(outdir, kTRUE);
  FILE* cand = fopen(TString::Format("%s/candidates.txt", outdir), "w");
  fprintf(cand, "# scanAllSignal.C night %s; %s\n", night, settings.Data());
  fprintf(cand, "# every event whose brightest pixel >= %.0f ADC: night file entry brightest brightest_ADC brightest_sat median_ADC noise_ADC qmin_ADC cammean_ADC bias_V flash_mean flash_quad flash_v1 flash_v2 failed"
                " set_%.0f nSIAB_%.0f nQuad_%.0f nCand_%.0f groups_%.0f burst_%.0f set_%.0f nSIAB_%.0f nQuad_%.0f nCand_%.0f groups_%.0f burst_%.0f stored_old nroi cells trig_cell trig_SIAB trig_fallback cell_best_ADC brightest_SIAB set_new nSIAB_new nQuad_new nPrim prim_groups burst_new forced stored\n",
          CUT[1], CUT[0], CUT[0], CUT[0], CUT[0], CUT[0], CUT[0], CUT[1], CUT[1], CUT[1], CUT[1], CUT[1], CUT[1]);
  fprintf(cand, "# failed = first of b-f (cut independent); set -1 = brightest below the cut; noise = median pedestal rms (0-99) of the readable pixels; qmin = the dimmest quadrant's median signal; cammean = camera mean Pulse amplitude (calibration script); flash_mean = cammean >= FLASHMEAN; flash_quad = every quadrant lit; flash_v1/v2 = flasher by the single-cut / two-bias calibration script; groups S<siab>Q<quad>:P<brightest>:<ADC>[S = saturated]:n<connected incl. it>u<unconnected>:r<its ADC / its pedestal rms>;"
                " burst 1 = a pixel >= the cut (or the brightest) on its burst night; stored = bits 1 << (4 i + set), i = 0 high cut, 1 low cut; 256 = removed by the camera mean, 512 = removed by every quadrant lit only, 1024 = kept with camera mean >= 250, 2048 = kept closest to the quadrant line;"
                " NEW columns 29+: stored_old = the old bits only (= scanMultiSIAB's last column); cells = the raw ROIMusicID values (','-joined, first 4); trig_fallback 0 = the cell's SIAB, 1 = no record, 2 = the cell's SIAB below AS_PRIMADC; cell_best_ADC = the chosen cell's MUSIC brightest y;"
                " prim_groups [T = trigger SIAB]S<siab>Q<quad>:P<brightest primary>:<ADC>[S]:p<primaries>; stored = all bits: + 1 << (12 + set_new) new sets, 65536 forced\n");
  FILE* flat = fopen(TString::Format("%s/flat_state_events.txt", outdir), "w"); fprintf(flat, "# night file entry channels_below\n");

  TFile fout(TString::Format("%s/events.root", outdir), "RECREATE");
  TTree tout("events", TString::Format("all-signal scan (PI rule + trigger cell), night %s", night));
  char sNight[16], sFile[256]; Long64_t entry; Int_t oTop, oSet[kNCuts], oNS[kNCuts], oNQ[kNCuts], oBurst[kNCuts], oWhy; Float_t oTopADC, oMed, oNoise, oQmin, oCamMean, oBias;
  Int_t oNc; Int_t cpix[kPixels]; Float_t cadc[kPixels]; Char_t csat[kPixels];
  static Short_t raw[kPixels*kSamples];
  tout.Branch("night", sNight, "night/C"); tout.Branch("file", sFile, "file/C"); tout.Branch("entry", &entry, "entry/L");
  tout.Branch("brightest", &oTop, "brightest/I"); tout.Branch("brightest_ADC", &oTopADC, "brightest_ADC/F"); tout.Branch("median_ADC", &oMed, "median_ADC/F"); tout.Branch("noise_ADC", &oNoise, "noise_ADC/F"); tout.Branch("qmin_ADC", &oQmin, "qmin_ADC/F"); tout.Branch("cammean_ADC", &oCamMean, "cammean_ADC/F"); tout.Branch("bias_V", &oBias, "bias_V/F");
  tout.Branch("set", oSet, TString::Format("set[%d]/I", kNCuts)); tout.Branch("nSIAB", oNS, TString::Format("nSIAB[%d]/I", kNCuts));
  tout.Branch("nQuad", oNQ, TString::Format("nQuad[%d]/I", kNCuts)); tout.Branch("burst", oBurst, TString::Format("burst[%d]/I", kNCuts));
  tout.Branch("stored_for", &oWhy, "stored_for/I");
  tout.Branch("nc", &oNc, "nc/I"); tout.Branch("cpix", cpix, "cpix[nc]/I"); tout.Branch("cadc", cadc, "cadc[nc]/F"); tout.Branch("csat", csat, "csat[nc]/B");
  // new 2026-11-14
  Int_t oNroiAll, oNroi, oRoi[64], oTrigCell, oTrigSIAB, oTrigFb, oTopSIAB, oSetN, oNSN, oNQN, oNPrim, oBurstN, oForced; Float_t oCellBest; Char_t cprim[kPixels];
  tout.Branch("nroi_all", &oNroiAll, "nroi_all/I"); tout.Branch("nroi", &oNroi, "nroi/I"); tout.Branch("roimusic", oRoi, "roimusic[nroi]/I");
  tout.Branch("trig_cell", &oTrigCell, "trig_cell/I"); tout.Branch("trig_SIAB", &oTrigSIAB, "trig_SIAB/I"); tout.Branch("trig_fallback", &oTrigFb, "trig_fallback/I");
  tout.Branch("cell_best_ADC", &oCellBest, "cell_best_ADC/F"); tout.Branch("brightest_SIAB", &oTopSIAB, "brightest_SIAB/I");
  tout.Branch("set_new", &oSetN, "set_new/I"); tout.Branch("nSIAB_new", &oNSN, "nSIAB_new/I"); tout.Branch("nQuad_new", &oNQN, "nQuad_new/I");
  tout.Branch("nprim", &oNPrim, "nprim/I"); tout.Branch("burst_new", &oBurstN, "burst_new/I"); tout.Branch("forced", &oForced, "forced/I");
  tout.Branch("cprim", cprim, "cprim[nc]/B");
  tout.Branch("raw", raw, TString::Format("raw[%d]/S", kPixels*kSamples));
  snprintf(sNight, sizeof(sNight), "%s", night);

  long nEvents = 0, rA = 0, rFlash = 0, rFloor = 0, rDrift = 0, rDroop = 0, rNoisy = 0, rFlat = 0, nCheck = 0, nCheckBad = 0; int nFiles = 0, nUnreadable = 0;
  long rBurst[kNCuts] = {0}, passSet[kNCuts][4] = {{0}}, storedSet[kNCuts][4] = {{0}}, below[kNCuts] = {0}, storedFlash[4] = {0}, nBias[3] = {0}, nFlashV[3] = {0}, nShort = 0;
  long nTrig[3] = {0}, nTrigOK[3] = {0}, nTrigMatch = 0, nTrigMatchOK = 0, belowNew = 0, rBurstNew = 0, passNew[4] = {0}, storedNew[4] = {0}, nForcedStored = 0;
  std::vector<TString> names; { std::ifstream in(filelist); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') names.push_back(l.c_str()); }

  for(auto& fn : names){
    TFile* f = TFile::Open(fn); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
    if(!t){ nUnreadable++; if(f){ f->Close(); delete f; } continue; }
    nFiles++; IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); const TString base_fn = gSystem->BaseName(fn.Data());
    for(Long64_t e = 0; e < t->GetEntries(); e++){
      t->GetEntry(e); nEvents++;
      // pedestal (mean 0-99), rms, signal y = pedestal - min(230-250), saturated = that min at the floor (scanNsource.C)
      std::vector<std::vector<Int_t>> tr(kPixels); std::vector<double> ped(kPixels, 0), rms(kPixels, 0), y(kPixels, -1e9);
      std::vector<char> ok(kPixels, 0), use(kPixels, 0), sat(kPixels, 0);
      for(int c = 0; c < kPixels; c++){ tr[c] = ev->GetSignalValue(c); if((int)tr[c].size() < kSamples) continue;
        double s = 0; for(int n = 0; n <= 99; n++) s += tr[c][n]; const double p = s/100; if(p < kBaseLo || p > kBaseHi) continue;
        double v = 0; for(int n = 0; n <= 99; n++) v += (tr[c][n]-p)*(tr[c][n]-p); ped[c] = p; rms[c] = sqrt(v/100); ok[c] = 1;
        const int mn = *std::min_element(tr[c].begin() + W0, tr[c].begin() + W1 + 1); y[c] = p - mn; sat[c] = mn <= kFloorADC; use[c] = rms[c] >= kFlatADC; }
      // a: the brightest pixel
      int top = -1; for(int c = 0; c < kPixels; c++) if(use[c] && (top < 0 || y[c] > y[top])) top = c;
      if(top < 0 || y[top] < CUT[1]){ rA++; continue; }
      // b (new): flasher = median signal of the readable pixels
      std::vector<double> yr, sr; for(int c = 0; c < kPixels; c++) if(ok[c]){ yr.push_back(y[c]); sr.push_back(rms[c]); } const double med = Median(yr), noise = Median(sr);
      std::vector<std::vector<double>> yq(4); for(int c = 0; c < kPixels; c++) if(ok[c]) yq[QuadOf(c)].push_back(y[c]);
      double qmin = 1e9; for(int q = 0; q < 4; q++) qmin = std::min(qmin, yq[q].empty() ? 0.0 : Median(yq[q]));
      const double quadLine = std::max(FLASHQ, FLASHSIG*noise); const bool flashLike = qmin >= quadLine;
      // the calibration script's camera mean amplitude (ExACT Pulse, all 256 channels; a channel without 512 samples counts 0)
      std::vector<float> amps(kPixels, 0);
      for(int c = 0; c < kPixels; c++){ if((int)tr[c].size() < kSamples){ nShort++; continue; } Pulse pl(tr[c]); amps[c] = pl.GetAmplitude(); }
      const double camMean = IUtilities::GetEventAmplitudeSum(amps)/kPixels;
      std::vector<float> hv = ev->Gethv(); double bias = 0; for(float v : hv) bias += v; bias = hv.empty() ? 0 : std::round(10*bias/hv.size())/10;
      nBias[fabs(bias - 44.0) < 0.01 ? 0 : (fabs(bias - 41.5) < 0.01 ? 1 : 2)]++;
      const int nightNum = atoi(night); const double cut1 = CalibFlashCut(1, nightNum, bias), cut2 = CalibFlashCut(2, nightNum, bias);
      const bool flash1 = cut1 > 0 && camMean >= cut1, flash2 = cut2 > 0 && camMean >= cut2;
      if(flash1) nFlashV[1]++; if(flash2) nFlashV[2]++;
      const bool flashMean = camMean >= FLASHMEAN;
      const bool isFlash = FLASHRULE == 3 ? (flashMean || flashLike) : (FLASHRULE == 2 ? flash2 : (FLASHRULE == 1 ? flash1 : flashLike));
      std::string failed; if(isFlash) failed = "b_flasher";
      // d-f: as scanNsource.C (cut independent)
      if(failed.empty()) for(int c = 0; c < kPixels && failed.empty(); c++){ if(!ok[c]) continue; int a = -1, b = -1, nf = 0;
        for(int n = 0; n <= kLastUsable; n++) if(tr[c][n] <= kFloorADC){ if(a < 0) a = n; b = n; nf++; }
        if(nf && (nf != b - a + 1 || a < kSatRunFirst || b > kSatRunLast || nf > kSatRunMax)) failed = "d_floor_dropout"; }
      if(failed.empty()){ std::vector<double> sig; int nDroop = 0, npix = 0; Health hp = HealthOf(tr[top]);
        for(int c = 0; c < kPixels; c++){ if(!ok[c]) continue; Health h = c == top ? hp : HealthOf(tr[c]); npix++; sig.push_back(h.sig); if(h.drift > 200) nDroop++; }
        const double m = Median(sig);
        if(hp.drift > SELDROOPMAX) failed = "e_drift"; else if(npix == 0 || (double)nDroop/npix > FRACDROOPMAX) failed = "e_droop"; else if(hp.sig > SIGRATIOMAX*m) failed = "e_noisy"; }
      if(failed.empty()){ int nLow = 0;
        for(int c : kFlatChannels){ if(!ok[c]) continue; double mu = 0, q = 0; for(int n = kFlatFirst; n <= kFlatLast; n++) mu += tr[c][n]; mu /= (kFlatLast - kFlatFirst + 1);
          for(int n = kFlatFirst; n <= kFlatLast; n++) q += (tr[c][n]-mu)*(tr[c][n]-mu); if(sqrt(q/(kFlatLast - kFlatFirst + 1)) < kFlatADC) nLow++; }
        if(nLow >= kFlatMin){ fprintf(flat, "%s %s %lld %d\n", night, base_fn.Data(), e, nLow); if(FLATSKIP) failed = "f_flat"; } }
      if(failed == "b_flasher") rFlash++; else if(failed == "d_floor_dropout") rFloor++; else if(failed == "e_drift") rDrift++;
      else if(failed == "e_droop") rDroop++; else if(failed == "e_noisy") rNoisy++; else if(failed == "f_flat") rFlat++;
      // classes at both cuts; c (burst) per cut
      Classes C[kNCuts]; int burst[kNCuts] = {0, 0};
      for(int i = 0; i < kNCuts; i++){ C[i] = Classify(y, rms, use, sat, CUT[i]);
        if(burstPix.count(top)) burst[i] = 1;
        for(int c = 0; c < kPixels && !burst[i]; c++) if(use[c] && y[c] >= CUT[i] && burstPix.count(c)) burst[i] = 1; }
      // NEW: trigger cell -> trigger SIAB (fallback), the PI's primaries, burst_new
      const std::vector<Int_t> roi = ev->GetROIMusicID();
      const Trig T = TriggerOf(roi, y, use, top, PRIMADC);
      std::vector<char> prim; const Classes CN = ClassifyPI(y, rms, use, sat, T.siab, PRIMADC, PRIMFRAC, prim);
      int burstN = burstPix.count(top) ? 1 : 0; for(int c = 0; c < kPixels && !burstN; c++) if(prim[c] && burstPix.count(c)) burstN = 1;
      nTrig[T.fallback]++; if(T.fallback == 0 && T.siab == top/kPPS) nTrigMatch++;
      if(failed.empty()){ nTrigOK[T.fallback]++; if(T.fallback == 0 && T.siab == top/kPPS) nTrigMatchOK++; }
      const bool isForced = forced.count(std::string(base_fn.Data()) + " " + std::to_string(e)) > 0;
      // FindSources check: at the high cut the brightest pixel's group must be fitNsource.h FindSources' sources exactly
      if(VERBOSE >= 1 && failed.empty() && C[0].set >= 0){
        for(int c = 0; c < kPixels; c++) for(int n = 0; n < kSamples; n++) raw[c*kSamples + n] = (Short_t)tr[c][n];
        fitN::Found S = fitN::FindSources(raw, ped, rms, ok, CUT[0]/fitN::kADCperPE, kFlatADC, CameraBin);
        const Group* G0 = nullptr; for(const Group& G : C[0].groups) if(G.top == top) G0 = &G;
        std::vector<int> a = S.sources, b = G0 ? G0->connected : std::vector<int>(); std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end());
        nCheck++; if(a != b){ nCheckBad++; printf("CHECK FindSources %s %s E%lld: FindSources %zu sources, group %zu\n", night, base_fn.Data(), e, a.size(), b.size()); } }
      int why = 0;
      for(int i = 0; i < kNCuts; i++){ if(C[i].set < 0){ below[i]++; continue; } if(!failed.empty()) continue;
        if(burst[i]){ rBurst[i]++; continue; }
        passSet[i][C[i].set]++; if(storedSet[i][C[i].set] < capOf[C[i].set]){ storedSet[i][C[i].set]++; why |= 1 << (4*i + C[i].set); } }
      { int fb = -1; if(failed == "b_flasher") fb = flashMean ? 0 : 1;
        else if(failed.empty() && camMean >= 250) fb = 2; else if(failed.empty() && qmin >= 0.75*quadLine) fb = 3;
        if(fb >= 0 && storedFlash[fb] < CAPFLASH){ storedFlash[fb]++; why |= 256 << fb; } }
      const int whyOld = why;
      if(CN.set < 0) belowNew++; else if(failed.empty()){ if(burstN) rBurstNew++; else { passNew[CN.set]++; if(storedNew[CN.set] < CAPNEW){ storedNew[CN.set]++; why |= 1 << (12 + CN.set); } } }
      if(isForced){ why |= 65536; nForcedStored++; }
      if(why){
        for(int c = 0; c < kPixels; c++) for(int n = 0; n < kSamples; n++) raw[c*kSamples + n] = (Short_t)tr[c][n];
        snprintf(sFile, sizeof(sFile), "%s", base_fn.Data()); entry = e; oTop = top; oTopADC = y[top]; oMed = med; oNoise = noise; oQmin = qmin; oCamMean = camMean; oBias = bias; oWhy = why;
        for(int i = 0; i < kNCuts; i++){ oSet[i] = C[i].set; oNS[i] = C[i].nSIAB; oNQ[i] = C[i].nQuad; oBurst[i] = burst[i]; }
        oNc = 0; for(int c = 0; c < kPixels; c++) if(use[c] && y[c] >= CUT[1]){ cpix[oNc] = c; cadc[oNc] = y[c]; csat[oNc] = sat[c]; cprim[oNc] = prim[c]; oNc++; }
        oNroiAll = roi.size(); oNroi = std::min<int>(roi.size(), 64); for(int k = 0; k < oNroi; k++) oRoi[k] = roi[k];
        oTrigCell = T.cell; oTrigSIAB = T.siab; oTrigFb = T.fallback; oCellBest = T.cellBest; oTopSIAB = top/kPPS;
        oSetN = CN.set; oNSN = CN.nSIAB; oNQN = CN.nQuad; oNPrim = CN.nCand; oBurstN = burstN; oForced = isForced;
        fout.cd(); tout.Fill();
        if(VERBOSE >= 1) printf("stored %s %s E%lld (bits %d): brightest P%d %.0f ADC%s, median %.0f, noise %.1f; cut %.0f set %d (%s); cut %.0f set %d (%s)\n", night, base_fn.Data(), e, why, top, y[top],
                                sat[top] ? " SAT" : "", med, noise, CUT[0], C[0].set, GroupText(C[0]).c_str(), CUT[1], C[1].set, GroupText(C[1]).c_str());
        if(VERBOSE >= 1) printf("   new %s %s E%lld: %s, cell %d (MUSIC best %.0f ADC) -> trigger SIAB %d fallback %d (brightest's SIAB %d); new set %d, %d primaries: %s%s\n", night, base_fn.Data(), e, failed.empty() ? "ok" : failed.c_str(),
                                T.cell, T.cellBest, T.siab, T.fallback, top/kPPS, CN.set, CN.nCand, GroupTextPI(CN).c_str(), isForced ? " [forced]" : ""); }
      else if(VERBOSE >= 2) printf("event %s %s E%lld: %s, sets %d / %d; trigger SIAB %d fallback %d, new set %d (%s)\n", night, base_fn.Data(), e, failed.empty() ? "ok" : failed.c_str(), C[0].set, C[1].set, T.siab, T.fallback, CN.set, GroupTextPI(CN).c_str());
      fprintf(cand, "%s %s %lld %d %.1f %d %.1f %.1f %.1f %.1f %.1f %d %d %d %d %s %d %d %d %d %s %d %d %d %d %d %s %d %d", night, base_fn.Data(), e, top, y[top], (int)sat[top], med, noise, qmin, camMean, bias, (int)flashMean, (int)flashLike, (int)flash1, (int)flash2,
              failed.empty() ? "ok" : failed.c_str(), C[0].set, C[0].nSIAB, C[0].nQuad, C[0].nCand, GroupText(C[0]).c_str(), burst[0],
              C[1].set, C[1].nSIAB, C[1].nQuad, C[1].nCand, GroupText(C[1]).c_str(), burst[1], whyOld);
      { std::string cs; for(size_t k = 0; k < roi.size() && k < 4; k++){ if(k) cs += ","; cs += std::to_string(roi[k]); } if(roi.size() > 4) cs += ",..."; if(cs.empty()) cs = "-";
        fprintf(cand, " %zu %s %d %d %d %.1f %d %d %d %d %d %s %d %d %d\n", roi.size(), cs.c_str(), T.cell, T.siab, T.fallback, T.cellBest, top/kPPS,
                CN.set, CN.nSIAB, CN.nQuad, CN.nCand, GroupTextPI(CN).c_str(), burstN, (int)isForced, why); }
    }
    delete ev; f->Close(); delete f;
  }
  fout.cd(); tout.Write(); fout.Close(); fclose(cand); fclose(flat);
  FILE* cnt = fopen(TString::Format("%s/counts.txt", outdir), "w");
  fprintf(cnt, "# scanAllSignal.C night %s: events removed by the first criterion failed; %s\n", night, settings.Data());
  fprintf(cnt, "files_read %d\nfiles_unreadable %d\nevents_read %ld\na_brightest_below_%.0f %ld\nb_flasher %ld\nd_floor_dropout %ld\ne_drift %ld\ne_droop %ld\ne_noisy %ld\nf_flat %ld\nflasher_examples_stored %ld %ld kept_cammean_ge_250_stored %ld kept_near_quadrant_line_stored %ld\nbias_44V %ld bias_41.5V %ld bias_other %ld\nflasher_v1_single_cut %ld flasher_v2_two_bias %ld (rule b = rule %d)\nchannels_without_512_samples %ld\n",
          nFiles, nUnreadable, nEvents, CUT[1], rA, rFlash, rFloor, rDrift, rDroop, rNoisy, rFlat, storedFlash[0], storedFlash[1], storedFlash[2], storedFlash[3], nBias[0], nBias[1], nBias[2], nFlashV[1], nFlashV[2], FLASHRULE, nShort);
  for(int i = 0; i < kNCuts; i++){ fprintf(cnt, "cut_%.0f_brightest_below %ld\ncut_%.0f_c_burst_night %ld\n", CUT[i], below[i], CUT[i], rBurst[i]);
    for(int s = 0; s < 4; s++) fprintf(cnt, "cut_%.0f_set%d %ld stored %ld\n", CUT[i], s, passSet[i][s], storedSet[i][s]); }
  if(VERBOSE >= 1) fprintf(cnt, "check_FindSources %ld bad %ld\n", nCheck, nCheckBad);
  fprintf(cnt, "NEW trigger (events passing a): fallback0_cell %ld fallback1_no_record %ld fallback2_cell_below_%.0f %ld; cell SIAB == brightest's SIAB %ld\n", nTrig[0], nTrig[1], PRIMADC, nTrig[2], nTrigMatch);
  fprintf(cnt, "NEW trigger (events passing a-f): fallback0_cell %ld fallback1_no_record %ld fallback2_cell_below_%.0f %ld; cell SIAB == brightest's SIAB %ld\n", nTrigOK[0], nTrigOK[1], PRIMADC, nTrigOK[2], nTrigMatchOK);
  fprintf(cnt, "new_no_primary %ld\nnew_c_burst_night %ld\n", belowNew, rBurstNew);
  for(int k = 0; k < 4; k++) fprintf(cnt, "new_set%d %ld stored %ld\n", k, passNew[k], storedNew[k]);
  fprintf(cnt, "forced_listed %zu forced_stored %ld\n", forced.size(), nForcedStored);
  fclose(cnt);
  printf("night %s: %d files (%d unreadable), %ld events; cut %.0f sets 0-3: %ld %ld %ld %ld; cut %.0f: %ld %ld %ld %ld; flasher %ld%s\n", night, nFiles, nUnreadable, nEvents,
         CUT[0], passSet[0][0], passSet[0][1], passSet[0][2], passSet[0][3], CUT[1], passSet[1][0], passSet[1][1], passSet[1][2], passSet[1][3], rFlash,
         VERBOSE >= 1 ? Form("; FindSources check %ld, bad %ld", nCheck, nCheckBad) : "");
  printf("night %s NEW: sets 0-3 %ld %ld %ld %ld (stored %ld %ld %ld %ld); fallback 0/1/2 %ld/%ld/%ld; forced %ld of %zu stored\n", night, passNew[0], passNew[1], passNew[2], passNew[3],
         storedNew[0], storedNew[1], storedNew[2], storedNew[3], nTrig[0], nTrig[1], nTrig[2], nForcedStored, forced.size());
}
