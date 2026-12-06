// =====================================================================================
//  scanNsource.C  (crosstalkremoval/multiprimary, new 2026-11-06) - step N2 of the multi-source plan
//
//  Events with several crosstalk SOURCES in the brightest pixel's SIAB, for the N-source correction. Kept LOOSE on purpose
//  (your reminder to rethink the raw 20 PE secondary rule): every event is stored with its raw traces, so N can be counted
//  again later with another rule without reading the 159 nights again.
//    a  primary = the brightest pixel of the camera (largest y = pedestal - raw in samples W0..W1, readable, not flat), at
//       least MP_SECPE (20 PE)                                                                       [a_primary_below]
//    b  no pixel OUTSIDE the primary's SIAB at >= MP_OUTPE (20 PE): the sources all sit in one SIAB (your test scope);
//       this also removes flasher events (every pixel lit)                                           [b_outside]
//    c  burst glitch rule (../burst_nights.txt): the primary or a >= SECPE pixel of its SIAB on one of its burst nights
//                                                                                                    [c_burst_night]
//    d  ADC floor: a pixel with floor samples (raw <= 1 ADC in 0-499) must show ONE clean saturation run inside samples
//       200-299, at most 30 long (buildtemplate.C SATURATEDSOURCE rule); else a dropout                [d_floor_dropout]
//    e  event health (mergepulses.C / scan2primary.C k): primary's baseline drift <= MP_SELDROOPMAX (30 ADC), <=
//       MP_FRACDROOPMAX (5 %) of the pixels drift > 200 ADC, primary noise <= MP_SIGRATIOMAX (3) x the camera median
//                                                                                                    [e_drift, e_droop, e_noisy]
//    f  MP_FLATSKIP 1: the "20 flat channels" state left out (scan2primary.C m)                        [f_flat]
//  N = fitNsource.h FindSources (primary + pixels of its SIAB >= SECPE RAW, connected), the rule the fit uses; pedestal =
//  mean of samples 0-99 (applytemplates2primary.C). Stored per night and N bin (1, 2, ..., 6, 7+) up to MP_CAP1 (N = 1),
//  MP_CAPN (N = 2-6), MP_CAP7 (N >= 7) events; every event passing a-f is listed in candidates.txt with its N, sources and
//  whether it was stored, so the rates are known for all of them.
//  Output (<outdir>/): candidates.txt, counts.txt, flat_state_events.txt, sources.root (tree "sources": 256 raw traces +
//  the source list). Usage: scanNsource("<file list>", "<outdir>", "<night>"), settings from MP_* (run_scanNsource.sh)
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "fitNsource.h"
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

namespace nscan {
  const int    kPixels = 256, kSamples = 512, kPPS = 16, kLastUsable = 499;
  const double kADCperPE = 24.1, kFloorADC = 1, kBaseLo = 3000, kBaseHi = 4100;
  const int    kFlatChannels[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};
  const int    kFlatFirst = 150, kFlatLast = 219, kFlatMin = 15; const double kFlatADC = 3.0;   // buildtemplates.C FLATSKIP
  const int    kSatRunFirst = 200, kSatRunLast = 299, kSatRunMax = 30;                          // buildtemplate.C SATURATEDSOURCE
  double Env(const char* name, double def){ const char* v = gSystem->Getenv(name); return (v && v[0]) ? atof(v) : def; }
  double Median(std::vector<double> v){ if(v.empty()) return 0; std::nth_element(v.begin(), v.begin()+v.size()/2, v.end()); return v[v.size()/2]; }
  // the health numbers as scan2primary.C Measure: baseline = median of the trace, noise = 1.4826 MAD, drift = |median last 100 - first 100|
  struct Health { double sig = 0, drift = 0; };
  Health HealthOf(const std::vector<Int_t>& tr){ Health h; std::vector<double> all(tr.begin(), tr.end()); const double b = Median(all);
    std::vector<double> dev; dev.reserve(all.size()); for(double v : all) dev.push_back(fabs(v - b)); h.sig = 1.4826*Median(dev);
    if((int)tr.size() >= kSamples){ std::vector<double> f(all.begin(), all.begin()+100), l(all.end()-100, all.end()); h.drift = fabs(Median(l) - Median(f)); }
    return h; }
}

void scanNsource(const char* filelist, const char* outdir, const char* night)
{
  using namespace nscan;
  const double SECPE = Env("MP_SECPE", 20), OUTPE = Env("MP_OUTPE", 20);
  const int    W0 = fit2p::kW0, W1 = fit2p::kW1;
  const double SELDROOPMAX = Env("MP_SELDROOPMAX", 30), FRACDROOPMAX = Env("MP_FRACDROOPMAX", 0.05), SIGRATIOMAX = Env("MP_SIGRATIOMAX", 3.0);
  const int    FLATSKIP = (int)Env("MP_FLATSKIP", 1), CAP1 = (int)Env("MP_CAP1", 2), CAPN = (int)Env("MP_CAPN", 5), CAP7 = (int)Env("MP_CAP7", 5);
  const int    PRINTEACH = (int)Env("MP_PRINTEACH", 1);
  const TString BURST = gSystem->Getenv("MP_BURST") ? gSystem->Getenv("MP_BURST") : "../templates/burst_nights.txt";
  // v2 options (2026-11-06, your requests "Why is the other cases of 4 and 5 so small. Find more" and "Also create a second set with
  // the secondary can be 10 PE"); all off by default = the first scan:
  //  MP_FULLNIGHT 1: read every night to the end (the first scan stopped once every cap was full: ~30 % of the events read)
  //  MP_REALMIN n: also store, with no cap, every event whose ESTIMATED number of real sources is >= n: the primary fitted alone
  //               (fitNsource FitSources), its predicted crosstalk removed from each secondary; a secondary still >= SECPE is real
  //  MP_SECPE2 x: count N a second time with secondaries >= x PE raw (N2) and store per night up to MP_CAP1_2 / MP_CAPN_2 / MP_CAP7_2
  //               events per N2 bin (the 10 PE set)
  const int    FULLNIGHT = (int)Env("MP_FULLNIGHT", 0), REALMIN = (int)Env("MP_REALMIN", 0);
  const double SECPE2 = Env("MP_SECPE2", 0);
  const int    CAP1_2 = (int)Env("MP_CAP1_2", 2), CAPN_2 = (int)Env("MP_CAPN_2", 5), CAP7_2 = (int)Env("MP_CAP7_2", 5);
  const int    capOf2[8] = {0, CAP1_2, CAPN_2, CAPN_2, CAPN_2, CAPN_2, CAPN_2, CAP7_2};
  const double PRIMPE = SECPE2 > 0 ? std::min(SECPE, SECPE2) : SECPE;      // the primary must reach the lower of the two cuts
  xtalk::Library lib; if(REALMIN > 0 && !lib.Open(gSystem->Getenv("MP_LIBRARY") ? gSystem->Getenv("MP_LIBRARY") : "../library/CrosstalkTemplates_v1.root")) return;
  const int    capOf[8] = {0, CAP1, CAPN, CAPN, CAPN, CAPN, CAPN, CAP7};
  // burst pixels of this night (the glitch rule: a pixel's candidates are dropped on its burst nights only)
  std::set<int> burstPix; { std::ifstream in(BURST.Data()); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue;
    std::istringstream ss(l); int p; std::string n; if(ss >> p >> n && n == night) burstPix.insert(p); } }
  const TString settings = TString::Format("SECPE %.1f PE (raw, connected, primary's SIAB); OUTPE %.1f PE; W %d-%d; SELDROOPMAX %.0f FRACDROOPMAX %.2f SIGRATIOMAX %.1f; FLATSKIP %d; caps N=1 %d, N=2-6 %d, N>=7 %d; burst pixels tonight %zu (%s)",
                                           SECPE, OUTPE, W0, W1, SELDROOPMAX, FRACDROOPMAX, SIGRATIOMAX, FLATSKIP, CAP1, CAPN, CAP7, burstPix.size(), BURST.Data());
  const TString settings2 = TString::Format("; FULLNIGHT %d; REALMIN %d; SECPE2 %.1f (caps N2=1 %d, 2-6 %d, >=7 %d)", FULLNIGHT, REALMIN, SECPE2, CAP1_2, CAPN_2, CAP7_2);
  printf("scanNsource %s: %s%s\n", night, settings.Data(), settings2.Data());
  gSystem->mkdir(outdir, kTRUE);
  FILE* cand = fopen(TString::Format("%s/candidates.txt", outdir), "w");
  fprintf(cand, "# scanNsource.C night %s; %s%s\n", night, settings.Data(), settings2.Data());
  fprintf(cand, "# every event with a primary >= the lower cut: night file entry primary primary_PE primary_sat n_SIAB_ge_SECPE N_sources sources(pix:PE:sat) n_unconnected max_outside_PE N2 est_real failed stored\n");
  fprintf(cand, "# N2 = N with secondaries >= SECPE2 (-1 off); est_real = estimated real sources (-1 not computed); stored = bits: 1 N bin, 2 est_real >= REALMIN, 4 N2 bin\n");
  FILE* flat = fopen(TString::Format("%s/flat_state_events.txt", outdir), "w"); fprintf(flat, "# night file entry channels_below\n");

  TFile fout(TString::Format("%s/sources.root", outdir), "RECREATE");
  TTree tout("sources", TString::Format("multi-source events, night %s", night));
  char sNight[16], sFile[256]; Long64_t entry; Int_t oN, oPrim, oNunc; Float_t oMaxOut; Int_t src[kPPS]; Float_t spe[kPPS]; Char_t ssat[kPPS];
  static Short_t raw[kPixels*kSamples];
  tout.Branch("night", sNight, "night/C"); tout.Branch("file", sFile, "file/C"); tout.Branch("entry", &entry, "entry/L");
  tout.Branch("N", &oN, "N/I"); tout.Branch("primary", &oPrim, "primary/I"); tout.Branch("src", src, "src[N]/I"); tout.Branch("pe", spe, "pe[N]/F"); tout.Branch("sat", ssat, "sat[N]/B");
  tout.Branch("n_unconnected", &oNunc, "n_unconnected/I"); tout.Branch("max_outside_PE", &oMaxOut, "max_outside_PE/F");
  Int_t oN2 = -1, oEst = -1, oWhy = 0; tout.Branch("N2", &oN2, "N2/I"); tout.Branch("est_real", &oEst, "est_real/I"); tout.Branch("stored_for", &oWhy, "stored_for/I");
  tout.Branch("raw", raw, TString::Format("raw[%d]/S", kPixels*kSamples));
  snprintf(sNight, sizeof(sNight), "%s", night);

  long nEvents = 0, rPrim = 0, rOut = 0, rBurst = 0, rFloor = 0, rDrift = 0, rDroop = 0, rNoisy = 0, rFlat = 0, nPass = 0; int nFiles = 0, nUnreadable = 0;
  long passN[8] = {0}, storedN[8] = {0}, passN2[8] = {0}, storedN2[8] = {0}, passReal = 0;
  std::vector<TString> names; { std::ifstream in(filelist); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') names.push_back(l.c_str()); }
  auto capsFull = [&](){ if(FULLNIGHT || REALMIN > 0) return false; for(int b = 1; b <= 7; b++) if(storedN[b] < capOf[b]) return false;
    if(SECPE2 > 0) for(int b = 1; b <= 7; b++) if(storedN2[b] < capOf2[b]) return false; return true; };

  for(auto& fn : names){
    if(capsFull()) break;
    TFile* f = TFile::Open(fn); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
    if(!t){ nUnreadable++; if(f){ f->Close(); delete f; } continue; }
    nFiles++; IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); const TString base_fn = gSystem->BaseName(fn.Data());
    for(Long64_t e = 0; e < t->GetEntries(); e++){
      if(capsFull()) break;
      t->GetEntry(e); nEvents++;
      std::vector<std::vector<Int_t>> tr(kPixels); std::vector<double> ped(kPixels, 0), rms(kPixels, 0), A(kPixels, -1e9); std::vector<char> ok(kPixels, 0);
      for(int c = 0; c < kPixels; c++){ tr[c] = ev->GetSignalValue(c); if((int)tr[c].size() < kSamples) continue;
        double s = 0; for(int n = 0; n <= 99; n++) s += tr[c][n]; const double p = s/100; if(p < kBaseLo || p > kBaseHi) continue;
        double v = 0; for(int n = 0; n <= 99; n++) v += (tr[c][n]-p)*(tr[c][n]-p); ped[c] = p; rms[c] = sqrt(v/100); ok[c] = 1;
        A[c] = p - *std::min_element(tr[c].begin() + W0, tr[c].begin() + W1 + 1); }
      // a, b
      int prim = -1; for(int c = 0; c < kPixels; c++) if(ok[c] && rms[c] >= kFlatADC && (prim < 0 || A[c] > A[prim])) prim = c;
      if(prim < 0 || A[prim] < PRIMPE*kADCperPE){ rPrim++; continue; }
      const int siab = prim/kPPS; double maxOut = 0;
      for(int c = 0; c < kPixels; c++) if(ok[c] && c/kPPS != siab) maxOut = std::max(maxOut, A[c]);
      if(maxOut >= OUTPE*kADCperPE){ rOut++; continue; }
      // the event's raw block and its sources (the fit's rule)
      for(int c = 0; c < kPixels; c++) for(int n = 0; n < kSamples; n++) raw[c*kSamples + n] = n < (int)tr[c].size() ? (Short_t)tr[c][n] : 0;
      fitN::Found S = fitN::FindSources(raw, ped, rms, ok, SECPE, kFlatADC, CameraBin);
      int nSIAB = 0; for(int c = siab*kPPS; c < (siab + 1)*kPPS; c++) if(c != prim && ok[c] && A[c] >= SECPE*kADCperPE) nSIAB++;
      // c-f, the first failed is the reason
      std::string failed;
      for(int c = siab*kPPS; c < (siab + 1)*kPPS && failed.empty(); c++) if((c == prim || A[c] >= SECPE*kADCperPE) && burstPix.count(c)) failed = "c_burst_night";
      if(failed.empty()) for(int c = 0; c < kPixels && failed.empty(); c++){ if(!ok[c]) continue; int a = -1, b = -1, nf = 0;
        for(int n = 0; n <= kLastUsable; n++) if(tr[c][n] <= kFloorADC){ if(a < 0) a = n; b = n; nf++; }
        if(nf && (nf != b - a + 1 || a < kSatRunFirst || b > kSatRunLast || nf > kSatRunMax)) failed = "d_floor_dropout"; }
      if(failed.empty()){ std::vector<double> sig; int nDroop = 0, npix = 0; Health hp = HealthOf(tr[prim]);
        for(int c = 0; c < kPixels; c++){ if(!ok[c]) continue; Health h = c == prim ? hp : HealthOf(tr[c]); npix++; sig.push_back(h.sig); if(h.drift > 200) nDroop++; }
        const double med = Median(sig);
        if(hp.drift > SELDROOPMAX) failed = "e_drift"; else if(npix == 0 || (double)nDroop/npix > FRACDROOPMAX) failed = "e_droop"; else if(hp.sig > SIGRATIOMAX*med) failed = "e_noisy"; }
      if(failed.empty()){ int nLow = 0;
        for(int c : kFlatChannels){ if(!ok[c]) continue; double mu = 0, q = 0; for(int n = kFlatFirst; n <= kFlatLast; n++) mu += tr[c][n]; mu /= (kFlatLast - kFlatFirst + 1);
          for(int n = kFlatFirst; n <= kFlatLast; n++) q += (tr[c][n]-mu)*(tr[c][n]-mu); if(sqrt(q/(kFlatLast - kFlatFirst + 1)) < kFlatADC) nLow++; }
        if(nLow >= kFlatMin){ fprintf(flat, "%s %s %lld %d\n", night, base_fn.Data(), e, nLow); if(FLATSKIP) failed = "f_flat"; } }
      const int N = S.sources.size(), bin = std::min(N, 7);
      // v2: N with the second cut, and the estimated real sources (only when it can reach REALMIN)
      int N2 = -1, est = -1;
      if(SECPE2 > 0) N2 = fitN::FindSources(raw, ped, rms, ok, SECPE2, kFlatADC, CameraBin).sources.size();
      if(failed.empty() && REALMIN > 0 && N >= REALMIN){
        fitN::Result P1 = fitN::FitSources(lib, raw, {fitN::MakeSrc(raw, prim, ped[prim], rms[prim])}, true, 1.0, 0); const fitN::Src& sp = P1.s[0];
        est = 1; for(int i = 1; i < N; i++){ const int c = S.sources[i]; const int cs = fitN::CaseFor(sp, c); double best = -1e9;
          for(int n = W0; n <= W1; n++) best = std::max(best, ped[c] - tr[c][n] - (fit2p::Row(lib, sp.pix, cs, c) ? lib.Predict(sp.pix, cs, c, 10.0*n, sp.Origin(), sp.Apred()) : 0));
          if(best >= SECPE*kADCperPE) est++; } }
      int why = 0; bool stored = false;
      if(failed.empty() && A[prim] >= SECPE*kADCperPE){ nPass++; passN[bin]++; if(storedN[bin] < capOf[bin]){ why |= 1; storedN[bin]++; } }
      if(failed.empty() && est >= REALMIN && REALMIN > 0){ passReal++; why |= 2; }
      if(failed.empty() && N2 > 0){ const int b2 = std::min(N2, 7); passN2[b2]++; if(storedN2[b2] < capOf2[b2]){ why |= 4; storedN2[b2]++; } }
      if(why){ stored = true;
        { oN2 = N2; oEst = est; oWhy = why;
          snprintf(sFile, sizeof(sFile), "%s", base_fn.Data()); entry = e; oN = std::min(N, kPPS); oPrim = prim; oNunc = S.unconnected.size(); oMaxOut = maxOut/kADCperPE;
          for(int i = 0; i < oN; i++){ src[i] = S.sources[i]; spe[i] = S.pe[i]; ssat[i] = tr[S.sources[i]][std::min_element(tr[S.sources[i]].begin()+W0, tr[S.sources[i]].begin()+W1+1) - tr[S.sources[i]].begin()] <= kFloorADC; }
          fout.cd(); tout.Fill(); } }
      else { if(failed == "c_burst_night") rBurst++; else if(failed == "d_floor_dropout") rFloor++; else if(failed == "e_drift") rDrift++;
             else if(failed == "e_droop") rDroop++; else if(failed == "e_noisy") rNoisy++; else if(failed == "f_flat") rFlat++; }
      TString list; for(int i = 0; i < N; i++){ const int p = S.sources[i]; const bool st = tr[p][std::min_element(tr[p].begin()+W0, tr[p].begin()+W1+1) - tr[p].begin()] <= kFloorADC;
        list += TString::Format("%s%d:%.1f:%d", i ? "," : "", p, S.pe[i], (int)st); }
      const bool primSat = tr[prim][std::min_element(tr[prim].begin()+W0, tr[prim].begin()+W1+1) - tr[prim].begin()] <= kFloorADC;
      fprintf(cand, "%s %s %lld %d %.1f %d %d %d %s %zu %.1f %d %d %s %d\n", night, base_fn.Data(), e, prim, A[prim]/kADCperPE, (int)primSat, nSIAB, N, list.Data(),
              S.unconnected.size(), maxOut/kADCperPE, N2, est, failed.empty() ? "ok" : failed.c_str(), why);
      if(PRINTEACH && stored) printf("stored %s %s E%lld: N %d (%s), outside max %.1f PE\n", night, base_fn.Data(), e, N, list.Data(), maxOut/kADCperPE);
    }
    delete ev; f->Close(); delete f;
  }
  fout.cd(); tout.Write(); fout.Close(); fclose(cand); fclose(flat);
  FILE* cnt = fopen(TString::Format("%s/counts.txt", outdir), "w");
  fprintf(cnt, "# scanNsource.C night %s: events removed by the first criterion failed; %s\n", night, settings.Data());
  fprintf(cnt, "files_read %d\nfiles_unreadable %d\nevents_read %ld\na_primary_below_SECPE %ld\nb_pixel_outside_SIAB_ge_OUTPE %ld\nc_burst_night %ld\nd_floor_dropout %ld\ne_drift %ld\ne_droop %ld\ne_noisy %ld\nf_flat %ld\npassed %ld\n",
          nFiles, nUnreadable, nEvents, rPrim, rOut, rBurst, rFloor, rDrift, rDroop, rNoisy, rFlat, nPass);
  for(int b = 1; b <= 7; b++) fprintf(cnt, "passed_N%d%s %ld stored %ld\n", b, b == 7 ? "plus" : "", passN[b], storedN[b]);
  if(REALMIN > 0) fprintf(cnt, "stored_est_real_ge_%d %ld\n", REALMIN, passReal);
  if(SECPE2 > 0) for(int b = 1; b <= 7; b++) fprintf(cnt, "passed_N2_%d%s %ld stored %ld\n", b, b == 7 ? "plus" : "", passN2[b], storedN2[b]);
  fclose(cnt);
  printf("night %s: %d files (%d unreadable), %ld events, %ld passed (N=1 %ld, 2 %ld, 3 %ld, 4 %ld, 5 %ld, 6 %ld, 7+ %ld), stored %ld\n", night, nFiles, nUnreadable, nEvents, nPass,
         passN[1], passN[2], passN[3], passN[4], passN[5], passN[6], passN[7], storedN[1]+storedN[2]+storedN[3]+storedN[4]+storedN[5]+storedN[6]+storedN[7]);
}
