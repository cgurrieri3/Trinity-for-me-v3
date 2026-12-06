// =====================================================================================
//  extractListEvents.C  (crosstalkremoval/allsignal/listevents, new 2026-11-23)
//  User 2026-11-23: "see crosstalk correction on all the events in MakeThingsPretty/EventGiFs/EventGifs.txt" + "some sample
//  simulated events run through the crosstalk - 100". The crosstalk model (../CrosstalkRemoval.h) and its page driver
//  (../applyAllSignal.C) read stored events (tree "events": night, file, entry, raw[256*512]/S, nroi, roimusic[nroi]/I,
//  = ../scanAllSignal.C:233-247). This macro writes exactly the listed entries in that format, nothing else; the model is unchanged.
//
//  Input list: CSV "name,path,entry[,...]" (EventGifs.txt format; header line "Output,...", blank and '#' lines skipped);
//  a path starting /cedar is read under $XS_CEDAR (default /projects/.../Trinity/TrinityDemonstrator, as the gif tool's mount).
//  Every row is read from the "Test" tree, entry = the list's Event column (EventGifs.txt: "Test entry n", PlotEventGif).
//
//  DATA (file without a "Sim" tree): raw = Event::GetSignalValue(c) exactly as stored (= scanAllSignal.C:263, 333),
//  trigger record = Event::GetROIMusicID() exactly (scanAllSignal.C:308). night = the file's folder (Output/<night>/).
//
//  SIM (file with a "Sim" tree, CARE _tdem): the _tdem trace is NOT data-like (plotcamera-tdem-mode memory, checked here per
//  pixel): samples 0-155 and 356-511 are a flat filler (3783 ADC, rms 0) and the 200 CARE samples sit at 156-355 as
//  3783 - (raw - P); pulses peak near 175-220; a railed pixel sits on its own plateau (-15..48 ADC), not the data floor.
//  The model takes the pedestal + noise from samples 0-99 (a pixel with rms < 3 ADC is not used: CrosstalkRemoval.h:294),
//  amplitudes from 230-250 and "saturated" = min <= 1 ADC (fit2p::kFloorADC). So each sim event is made data-like:
//    1 rail: a pixel is railed when its minimum over 156-355 repeats on >= 2 consecutive samples AND lies >= 2000 ADC below
//      the mean of samples 157-166 (= TimeWalkCleaning EventCleaning.h GetRailLevels, SimSaturationPlateauSamples 2,
//      SimSaturationMinDepth 2000, SimPedestalStart 157 / 10 samples); its samples at that minimum are set to XS_RAIL (0 ADC).
//    2 shift: the brightest pixel (largest mean(157-166) - min(156-355)) has its first minimum sample pk; the CARE block is
//      moved by XS_TARGET - pk samples (XS_TARGET 240 = middle of the model's 230-250 window).
//    3 fill: every sample outside the moved CARE block = Gaussian(mu_c, sigma_c), rounded, mu_c / sigma_c = mean / rms of the
//      pixel's own CARE samples in [157, pk-12] and [pk+50, 355] (bright sim pixels are back on the baseline ~50 samples after
//      the peak, 000817883 E37 P89/P95/P161), seed = XS_SEED + hash(night, entry) -> the same event gives the same traces.
//    4 trigger record: GetROIMusicID() values in 0..31 only (the sims pad the record with -1, e.g. "31 -1").
//  The sim has no electronic crosstalk (CARE cfg "USECROSSTALK 0 0"), so whatever the model subtracts from it is shower light.
//  night = the list name (<= 15 characters: applyAllSignal.C reads night into char[16]).
//
//  Output: <outScan>/nights/<night>/events.root (tree "events"), <eventsOut> ("night file entry", the applyAllSignal list),
//  <indexOut> (one line per list row: name, night, file, entry, label as applyAllSignal.C:64-66 builds it, kind, bias, trigger,
//  sim conversion numbers). Duplicate rows (same file + entry) are stored once; every name is in the index.
//  Switchable cout XS_VERBOSE: 1 = one line per event; 2 = + per pixel of the sim conversion (railed, brightest 10).
//  Usage: run_listevents.sh <list> <name>
// =====================================================================================
#include <TFile.h>
#include <TTree.h>
#include <TRandom3.h>
#include <TSystem.h>
#include <TString.h>
#include "IEvent.h"
#include <fstream>
#include <sstream>
#include <map>
#include <set>
#include <vector>
#include <string>
#include <algorithm>
#include <functional>
#include <cmath>

namespace xs {
  const int kPix = 256, kNS = 512, kCareFirst = 156, kCareLast = 355;
  const int kSimPedFirst = 157, kSimPedN = 10;            // EventCleaning.h SimPedestalStart / SimPedestalSamples
  const int kRailRun = 2;  const double kRailDepth = 2000; // EventCleaning.h SimSaturationPlateauSamples / SimSaturationMinDepth
  const int kNoisePreGap = 12, kNoisePostGap = 50;        // noise samples: [157, pk-12] and [pk+50, 355]
  int Env(const char* k, int d){ const char* v = gSystem->Getenv(k); return v ? atoi(v) : d; }

  struct SimInfo { int pk = -1, shift = 0, brightest = -1, nRailed = 0, nFillBad = 0; double brightY = 0, sigmaMed = 0, muMin = 0, muMax = 0; };

  // tdem traces -> data-like raw (header steps 1-3); returns the numbers for the index
  SimInfo SimToDataLike(const std::vector<std::vector<Int_t>>& tr, Short_t* raw, int target, int rail, unsigned seed, int verbose){
    SimInfo I; std::vector<double> ped(kPix, 0), mn(kPix, 0); std::vector<char> railed(kPix, 0);
    std::vector<std::vector<int>> t(kPix);
    for(int c = 0; c < kPix; c++){ t[c].assign(tr[c].begin(), tr[c].end());
      // filler check: 0-155 and 356-511 all equal sample 0
      for(int n = 0; n < kNS; n++) if((n < kCareFirst || n > kCareLast) && t[c][n] != t[c][0]){ I.nFillBad++; break; }
      double s = 0; for(int n = kSimPedFirst; n < kSimPedFirst + kSimPedN; n++) s += t[c][n]; ped[c] = s/kSimPedN;
      int m = *std::min_element(t[c].begin() + kCareFirst, t[c].begin() + kCareLast + 1); mn[c] = m;
      int run = 0, best = 0; for(int n = kCareFirst; n <= kCareLast; n++){ run = t[c][n] == m ? run + 1 : 0; best = std::max(best, run); }
      if(best >= kRailRun && ped[c] - m >= kRailDepth){ railed[c] = 1; I.nRailed++; for(int n = kCareFirst; n <= kCareLast; n++) if(t[c][n] == m) t[c][n] = rail; }
      const double y = ped[c] - m; if(I.brightest < 0 || y > I.brightY){ I.brightest = c; I.brightY = y; } }
    { const int b = I.brightest; int m = *std::min_element(t[b].begin() + kCareFirst, t[b].begin() + kCareLast + 1);
      for(int n = kCareFirst; n <= kCareLast; n++) if(t[b][n] == m){ I.pk = n; break; } }
    I.shift = target - I.pk;
    TRandom3 rng(seed); std::vector<double> sig(kPix); I.muMin = 1e9; I.muMax = -1e9;
    for(int c = 0; c < kPix; c++){
      double s = 0, q = 0; int k = 0;
      for(int n = kCareFirst + 1; n <= kCareLast; n++){ if(n > I.pk - kNoisePreGap && n < I.pk + kNoisePostGap) continue; s += t[c][n]; q += (double)t[c][n]*t[c][n]; k++; }
      const double mu = k ? s/k : t[c][0], sg = k > 1 ? sqrt(std::max(0.0, q/k - mu*mu)) : 0; sig[c] = sg; I.muMin = std::min(I.muMin, mu); I.muMax = std::max(I.muMax, mu);
      for(int n = 0; n < kNS; n++){ const int m = n - I.shift;
        const double v = (m >= kCareFirst && m <= kCareLast) ? t[c][m] : std::round(rng.Gaus(mu, sg));
        raw[c*kNS + n] = (Short_t)std::max(-32768.0, std::min(32767.0, v)); }
      if(verbose >= 2 && railed[c]) printf("  SIMCONV railed P%d: plateau %.0f ADC -> %d, depth %.0f ADC, noise mu %.1f sigma %.2f\n", c, mn[c], rail, ped[c] - mn[c], mu, sg); }
    std::vector<double> ss(sig); std::sort(ss.begin(), ss.end()); I.sigmaMed = ss[kPix/2];
    if(verbose >= 2){ std::vector<int> o(kPix); for(int c = 0; c < kPix; c++) o[c] = c; std::sort(o.begin(), o.end(), [&](int a, int b){ return ped[a] - mn[a] > ped[b] - mn[b]; });
      for(int i = 0; i < 10; i++){ const int c = o[i]; printf("  SIMCONV P%d y %.0f ADC%s, sigma %.2f\n", c, ped[c] - mn[c], railed[c] ? " (railed)" : "", sig[c]); } }
    return I; }

  TString Label(const std::string& night, const std::string& file, long entry){   // = applyAllSignal.C:64-66
    TString base = file.c_str(); const Ssiz_t tp = base.Index("T"); TString hms = tp > 0 ? TString(base(tp + 1, 8)).ReplaceAll(":", "") : TString("x");
    const Ssiz_t dot = base.Last('.'); TString part = dot > 4 ? TString(base(dot - 4, 4)) : TString("0");
    return TString::Format("%s_%s_%s_E%ld", night.c_str(), hms.Data(), part.Data(), entry); }
}

void extractListEvents(const char* list, const char* outScan, const char* eventsOut, const char* indexOut){
  using namespace xs;
  setvbuf(stdout, NULL, _IOLBF, 0);
  const TString cedar = gSystem->Getenv("XS_CEDAR") ? gSystem->Getenv("XS_CEDAR") : "/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator";
  const int target = Env("XS_TARGET", 240), rail = Env("XS_RAIL", 0), verbose = Env("XS_VERBOSE", 1); const unsigned seed0 = Env("XS_SEED", 20261123);
  printf("extractListEvents: list %s, XS_TARGET %d XS_RAIL %d XS_SEED %u XS_VERBOSE %d, /cedar = %s\n", list, target, rail, seed0, verbose, cedar.Data());

  struct Row { std::string name, path, night, file; long entry; };
  std::vector<Row> rows; { std::ifstream in(list); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#' || l.rfind("Output,", 0) == 0) continue; std::stringstream ss(l); std::string n, p, e;
      if(!std::getline(ss, n, ',') || !std::getline(ss, p, ',') || !std::getline(ss, e, ',')) continue;
      Row r; r.name = n; r.path = p.rfind("/cedar", 0) == 0 ? std::string(cedar.Data()) + p.substr(6) : p; r.entry = atol(e.c_str()); r.file = gSystem->BaseName(r.path.c_str()); rows.push_back(r); } }
  printf("extractListEvents: %zu rows\n", rows.size());

  // per night: the events to write
  struct Ev { std::string night, file; long entry; std::vector<Short_t> raw; std::vector<Int_t> roi; };
  std::map<std::string, std::vector<Ev>> byNight; std::map<std::string, std::string> keyNight;   // key = path + entry
  FILE* idx = fopen(indexOut, "w");
  fprintf(idx, "# extractListEvents.C %s, list %s; XS_TARGET %d XS_RAIL %d XS_SEED %u\n", TDatime().AsSQLString(), list, target, rail, seed0);
  fprintf(idx, "# name night file entry label kind bias_V n_roi roi brightest_pixel brightest_ADC | sim only: peak_sample shift n_railed noise_sigma_median_ADC fill_mean_min fill_mean_max filler_bad_pixels\n");
  std::set<std::string> usedNights; int nData = 0, nSim = 0, nDup = 0, nBad = 0;
  for(const Row& R : rows){
    const std::string key = R.path + " " + std::to_string(R.entry);
    TFile* f = TFile::Open(R.path.c_str()); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
    if(!t || R.entry >= t->GetEntries()){ printf("WARNING %s: cannot read Test entry %ld of %s\n", R.name.c_str(), R.entry, R.path.c_str()); fprintf(idx, "%s - - %ld - unreadable\n", R.name.c_str(), R.entry); nBad++; if(f) f->Close(); continue; }
    const bool sim = f->Get("Sim") != nullptr;
    std::string night;
    if(keyNight.count(key)) night = keyNight[key];
    else if(!sim){ night = gSystem->BaseName(gSystem->DirName(R.path.c_str())); }
    else { TString n = R.name.c_str(); n.ReplaceAll("20260924", ""); if(n.Length() > 15) n = n(0, 15); night = n.Data(); int k = 2; while(usedNights.count(night)){ night = (n(0, 13) + TString::Format("%d", k++)).Data(); } }
    IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(R.entry);
    std::vector<std::vector<Int_t>> tr(kPix); bool shortTr = false; for(int c = 0; c < kPix; c++){ tr[c] = ev->GetSignalValue(c); if((int)tr[c].size() < kNS) shortTr = true; }
    std::vector<float> hv = ev->Gethv(); double bias = 0; for(float v : hv) bias += v; bias = hv.empty() ? 0 : std::round(10*bias/hv.size())/10;   // = scanAllSignal.C:285
    std::vector<Int_t> roiAll = ev->GetROIMusicID(), roi;
    for(Int_t v : roiAll) if(!sim || (v >= 0 && v <= 31)) roi.push_back(v);
    if(roi.size() > 64) roi.resize(64);
    TString roiTxt; for(Int_t v : roiAll) roiTxt += TString::Format("%s%d", roiTxt.Length() ? "," : "", v); if(!roiTxt.Length()) roiTxt = "none";
    if(shortTr){ printf("WARNING %s: traces shorter than %d samples, skipped\n", R.name.c_str(), kNS); fprintf(idx, "%s %s %s %ld - short_traces\n", R.name.c_str(), night.c_str(), R.file.c_str(), R.entry); nBad++; f->Close(); continue; }
    const TString label = Label(night, R.file, R.entry);
    if(keyNight.count(key)){ nDup++;
      printf("extract %s: same event as an earlier row -> %s\n", R.name.c_str(), label.Data());
      fprintf(idx, "%s %s %s %ld %s %s %.1f %zu %s - - duplicate_row\n", R.name.c_str(), night.c_str(), R.file.c_str(), R.entry, label.Data(), sim ? "sim" : "data", bias, roi.size(), roiTxt.Data());
      f->Close(); continue; }
    keyNight[key] = night; usedNights.insert(night);
    Ev E; E.night = night; E.file = R.file; E.entry = R.entry; E.raw.assign(kPix*kNS, 0); E.roi = roi;
    if(!sim){ nData++;
      for(int c = 0; c < kPix; c++) for(int n = 0; n < kNS; n++) E.raw[c*kNS + n] = (Short_t)tr[c][n];
      int top = -1; double ytop = -1e9; for(int c = 0; c < kPix; c++){ double s = 0; for(int n = 0; n <= 99; n++) s += tr[c][n]; const double y = s/100 - *std::min_element(tr[c].begin() + 230, tr[c].begin() + 251); if(y > ytop){ ytop = y; top = c; } }
      if(verbose) printf("extract %-30s data  %s Test E%ld bias %.1f V, ROI %s, brightest P%d %.0f ADC (230-250) -> %s\n", R.name.c_str(), R.file.c_str(), R.entry, bias, roiTxt.Data(), top, ytop, label.Data());
      fprintf(idx, "%s %s %s %ld %s data %.1f %zu %s %d %.1f\n", R.name.c_str(), night.c_str(), R.file.c_str(), R.entry, label.Data(), bias, roi.size(), roiTxt.Data(), top, ytop);
    } else { nSim++;
      const unsigned seed = seed0 + (unsigned)std::hash<std::string>()(night + "_" + std::to_string(R.entry)) % 1000000007u;
      const SimInfo I = SimToDataLike(tr, E.raw.data(), target, rail, seed, verbose);
      if(verbose) printf("extract %-30s sim   %s Test E%ld, ROI %s (kept %zu), brightest P%d %.0f ADC, peak %d -> shift %+d, %d railed -> %d ADC, noise sigma median %.2f ADC, fill mean %.1f..%.1f, filler not flat in %d px -> %s\n",
                         R.name.c_str(), R.file.c_str(), R.entry, roiTxt.Data(), roi.size(), I.brightest, I.brightY, I.pk, I.shift, I.nRailed, rail, I.sigmaMed, I.muMin, I.muMax, I.nFillBad, label.Data());
      if(I.nFillBad) printf("WARNING %s: %d pixels have a filler that is not flat - not a standard _tdem trace\n", R.name.c_str(), I.nFillBad);
      fprintf(idx, "%s %s %s %ld %s sim %.1f %zu %s %d %.1f %d %d %d %.2f %.1f %.1f %d\n", R.name.c_str(), night.c_str(), R.file.c_str(), R.entry, label.Data(), bias, roi.size(), roiTxt.Data(),
              I.brightest, I.brightY, I.pk, I.shift, I.nRailed, I.sigmaMed, I.muMin, I.muMax, I.nFillBad); }
    byNight[night].push_back(E); f->Close();
  }
  fclose(idx);
  // write: one events.root per night (applyAllSignal reads <scan>/nights/<night>/events.root)
  FILE* evl = fopen(eventsOut, "w"); fprintf(evl, "# extractListEvents.C %s from %s: night file entry\n", TDatime().AsSQLString(), list);
  for(auto& kv : byNight){ const TString dir = TString::Format("%s/nights/%s", outScan, kv.first.c_str()); gSystem->mkdir(dir, kTRUE);
    TFile fo(dir + "/events.root", "RECREATE"); TTree tout("events", "extractListEvents.C: listed entries, scanAllSignal.C format");
    char sNight[16], sFile[256]; Long64_t entry; static Short_t raw[kPix*kNS]; Int_t nroi, roi[64];
    tout.Branch("night", sNight, "night/C"); tout.Branch("file", sFile, "file/C"); tout.Branch("entry", &entry, "entry/L");
    tout.Branch("nroi", &nroi, "nroi/I"); tout.Branch("roimusic", roi, "roimusic[nroi]/I"); tout.Branch("raw", raw, TString::Format("raw[%d]/S", kPix*kNS));
    for(const Ev& E : kv.second){ snprintf(sNight, sizeof(sNight), "%s", E.night.c_str()); snprintf(sFile, sizeof(sFile), "%s", E.file.c_str()); entry = E.entry;
      nroi = E.roi.size(); for(int k = 0; k < nroi; k++) roi[k] = E.roi[k]; std::copy(E.raw.begin(), E.raw.end(), raw); tout.Fill();
      fprintf(evl, "%s %s %ld\n", E.night.c_str(), E.file.c_str(), E.entry); }
    tout.Write(); fo.Close(); }
  fclose(evl);
  printf("extractListEvents: %d data + %d sim events stored in %zu night files, %d duplicate rows, %d unreadable/skipped -> %s, %s\n", nData, nSim, byNight.size(), nDup, nBad, eventsOut, indexOut);
}
