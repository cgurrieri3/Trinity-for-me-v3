// =====================================================================================
//  CrosstalkTemplates.h  (crosstalkremoval Phase 4, new 2026-11-04)  -- loader of library/CrosstalkTemplates_v1.root
//
//  Header-only. Reads the packed template library written by packtemplates.C: one ROOT object per source pixel and case,
//  read the first time it is asked for and then kept in memory (a night's job only loads the sources its events need).
//  See library/ACCESS.md for the file layout, the units and the correction formula; accessexample.C uses this header.
//
//  Cases (index used by Get):
//    0 kMatesLow   SIAB mates, unsaturated source with A < 1500 ADC     z(u) = A * T(u)    T per ADC of A
//    1 kMatesHigh  SIAB mates, unsaturated source with A >= 1500 ADC    z(u) = C(u)        ADC
//    2 kQuadrant   the 48 quadrant pixels outside the source's SIAB    z(u) = A * T(u)    T per ADC of A
//    3..6          saturated source, floor run 1..4 (15 mates then 48 quadrant pixels)  z(u) = C_run(u)  ADC
//  u = ns after the source's fitted primary peak t0 (unsaturated) or after t_half, the half-height crossing of its rising
//  edge (saturated). Polarity: z is in signal units, y = pedestal - raw, so the correction of a raw trace is raw' = raw + z.
//  Grid: 2120 bins of 2.5 ns from u = -2500 ns (bin centres), linearly interpolated (as buildtemplates.C:94-97).
// =====================================================================================
#ifndef CROSSTALK_TEMPLATES_H
#define CROSSTALK_TEMPLATES_H
#include <TFile.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TTree.h>
#include <TNamed.h>
#include <TStopwatch.h>
#include <TROOT.h>
#include <string>
#include <vector>
#include <array>
#include <memory>
#include <map>
#include <cmath>
#include <cstdio>

namespace xtalk {

  enum Case { kMatesLow = 0, kMatesHigh = 1, kQuadrant = 2, kSatRun1 = 3, kSatRun2 = 4, kSatRun3 = 5, kSatRun4 = 6, kMatesWeak = 7, kQuadWeak = 8, kNCases = 9 };   // 7, 8: weak primaries (AS_WEAKADC / AS_WEAKLIB file, DECISIONS 121; built in lowamp/weak100)
  inline const char* CaseName(int c){ static const char* n[kNCases] = {"mates_low", "mates_high", "quadrant", "sat_run1", "sat_run2", "sat_run3", "sat_run4", "mates_weak", "quadrant_weak"}; return (c >= 0 && c < kNCases) ? n[c] : "?"; }

  const double kUMin = -2500, kDU = 2.5; const int kNBins = 2120;
  const double kSplitADC = 1500;                 // case 0 below, case 1 at and above (SIAB mates)

  // one (source, case): the receivers (pixel numbers, row order) and each receiver's template on the grid
  struct SourceCase {
    std::vector<int> receivers;
    std::vector<std::vector<float>> T;           // T[row][bin]
    int Row(int receiver) const { for(size_t i = 0; i < receivers.size(); i++) if(receivers[i] == receiver) return (int)i; return -1; }
  };

  // value of a grid template at u, linear between bin centres, clamped at the ends (buildtemplates.C Interp)
  template <class V> inline double Interp(const V& T, double u){
    const double x = (u - kUMin)/kDU - 0.5; const int b = (int)std::floor(x); const double f = x - b;
    if(b < 0) return T[0]; if(b >= kNBins - 1) return T[kNBins - 1];
    return T[b]*(1 - f) + T[b + 1]*f; }

  // per-pair flags (the "pairs" tree), loaded whole at Open
  struct PairInfo { int events = 0; bool calibrated = true, lowStatistics = false, notChecked = false; float peak = 0, peakU = 0, noise = 0, predErr = 0; };

  class Library {
  public:
    bool verbose = false;                        // true: one line per object read (switchable diagnostics)
    ~Library(){ if(fFile){ fFile->Close(); delete fFile; } if(fWeak){ fWeak->Close(); delete fWeak; } }

    bool Open(const std::string& path){
      TStopwatch sw;
      TDirectory* keep = gDirectory;
      fFile = TFile::Open(path.c_str(), "READ"); if(keep) keep->cd();
      if(!fFile || fFile->IsZombie()){ printf("CrosstalkTemplates: cannot open %s\n", path.c_str()); return false; }
      if(auto* n = (TNamed*)fFile->Get("provenance")) fProvenance = n->GetTitle();
      if(auto* t = (TTree*)fFile->Get("pairs")){
        int src, cs, rcv, ev, cal, low, nc; float pk, pu, nz, pe;
        t->SetBranchAddress("source", &src); t->SetBranchAddress("case", &cs); t->SetBranchAddress("receiver", &rcv); t->SetBranchAddress("events", &ev);
        t->SetBranchAddress("calibrated", &cal); t->SetBranchAddress("low_statistics", &low); t->SetBranchAddress("not_checked", &nc);
        t->SetBranchAddress("peak", &pk); t->SetBranchAddress("peak_u", &pu); t->SetBranchAddress("noise", &nz); t->SetBranchAddress("prediction_error", &pe);
        for(Long64_t i = 0; i < t->GetEntries(); i++){ t->GetEntry(i); PairInfo& p = fPairs[Key(src, cs, rcv)];
          p.events = ev; p.calibrated = cal; p.lowStatistics = low; p.notChecked = nc; p.peak = pk; p.peakU = pu; p.noise = nz; p.predErr = pe; }
      }
      // weak primaries (DECISIONS 121): cases 7, 8 (built from 100-240 ADC sources, lowamp/weak100) from the file named by AS_WEAKLIB (unset = v1 only, as before)
      if(const char* w = getenv("AS_WEAKLIB")) if(*w){ TDirectory* k2 = gDirectory; fWeak = TFile::Open(w, "READ"); if(k2) k2->cd();
        if(!fWeak || fWeak->IsZombie()){ printf("CrosstalkTemplates: cannot open the weak library %s\n", w); return false; }
        printf("CrosstalkTemplates: weak library %s (cases mates_weak, quadrant_weak)\n", w); }
      fOpenSeconds = sw.RealTime();
      if(verbose) printf("CrosstalkTemplates: opened %s, %zu pairs, %.2f s\n", path.c_str(), fPairs.size(), fOpenSeconds);
      return true; }

    // the templates of one source and case; nullptr if the library has none (e.g. a saturated run without events)
    const SourceCase* Get(int source, int cs){
      if(source < 0 || source > 255 || cs < 0 || cs >= kNCases || !fFile) return nullptr;
      auto& slot = fCache[source][cs];
      if(slot.loaded) return slot.data.get();
      slot.loaded = true;
      TStopwatch sw;
      const std::string name = std::string(Form("P%03d/", source)) + CaseName(cs);
      TFile* from = cs >= kMatesWeak ? fWeak : fFile; if(!from) return nullptr;
      TH2F* h = (TH2F*)from->Get(name.c_str());
      if(!h){ if(verbose) printf("CrosstalkTemplates: %s not in the library\n", name.c_str()); return nullptr; }
      auto sc = std::make_unique<SourceCase>();
      const int nr = h->GetNbinsY(), nb = h->GetNbinsX();
      for(int r = 1; r <= nr; r++){ sc->receivers.push_back(atoi(h->GetYaxis()->GetBinLabel(r) + 1));   // label "P176" -> 176
        std::vector<float> v(nb); for(int b = 1; b <= nb; b++) v[b-1] = h->GetBinContent(b, r); sc->T.push_back(std::move(v)); }
      delete h;
      fBytes += (double)nr*nb*sizeof(float); fObjects++; fReadSeconds += sw.RealTime();
      if(verbose) printf("CrosstalkTemplates: read %s (%d receivers), %.3f s\n", name.c_str(), nr, sw.RealTime());
      slot.data = std::move(sc); return slot.data.get(); }

    // the primary template T_jj of an unsaturated source (peak = 1 at u = 0), for the A, t0 fit
    const std::vector<float>* Primary(int source){
      if(source < 0 || source > 255 || !fFile) return nullptr;
      if(fPrimaryLoaded[source]) return fPrimary[source].empty() ? nullptr : &fPrimary[source];
      fPrimaryLoaded[source] = true;
      TH1F* h = (TH1F*)fFile->Get(Form("P%03d/primary", source)); if(!h) return nullptr;
      fPrimary[source].resize(h->GetNbinsX()); for(int b = 1; b <= h->GetNbinsX(); b++) fPrimary[source][b-1] = h->GetBinContent(b);
      delete h; return &fPrimary[source]; }

    // which case: a SIAB mate of an unsaturated source by its amplitude, a quadrant pixel always case 2; saturated by floor run
    static int UnsatCase(double A_ADC, bool isMate){ return isMate ? (A_ADC < kSplitADC ? kMatesLow : kMatesHigh) : kQuadrant; }
    static int SatCase(int floorRun){ return (floorRun >= 1 && floorRun <= 4) ? kSatRun1 + floorRun - 1 : -1; }   // 5+ samples: no template
    static bool LinearCase(int cs){ return cs == kMatesLow || cs == kQuadrant || cs == kMatesWeak || cs == kQuadWeak; }

    // the prediction for one receiver sample: z at time t_ns of a source with amplitude A (ADC, unsaturated) and time origin
    // t0 (fitted t0 or t_half); 0 when the library has no template for the pair
    double Predict(int source, int cs, int receiver, double t_ns, double origin_ns, double A_ADC){
      const SourceCase* s = Get(source, cs); if(!s) return 0; const int r = s->Row(receiver); if(r < 0) return 0;
      const double v = Interp(s->T[r], t_ns - origin_ns); return LinearCase(cs) ? A_ADC*v : v; }

    const PairInfo* Pair(int source, int cs, int receiver) const { auto it = fPairs.find(Key(source, cs, receiver)); return it == fPairs.end() ? nullptr : &it->second; }
    const std::string& Provenance() const { return fProvenance; }
    void PrintStats() const { printf("CrosstalkTemplates: opened in %.2f s; %d objects read, %.1f MB of templates in memory, %.2f s reading\n", fOpenSeconds, fObjects, fBytes/1e6, fReadSeconds); }

  private:
    static long Key(int s, int c, int r){ return (long)s*100000 + c*1000 + r; }
    struct Slot { bool loaded = false; std::unique_ptr<SourceCase> data; };
    TFile* fFile = nullptr; std::string fProvenance;
    TFile* fWeak = nullptr;                      // AS_WEAKLIB (weak primaries, DECISIONS 121)
    std::array<std::array<Slot, kNCases>, 256> fCache;
    std::array<std::vector<float>, 256> fPrimary; std::array<bool, 256> fPrimaryLoaded{};
    std::map<long, PairInfo> fPairs;
    double fBytes = 0, fReadSeconds = 0, fOpenSeconds = 0; int fObjects = 0;
  };

  // A and t0 of an unsaturated source pulse, as buildtemplates.C / applytemplates_camera.C FitPrimary: y = pedestal - raw of
  // the source, k0 = its peak sample (largest y in 230-250); least squares over samples k0-4..k0+6 with the primary
  // template, A analytic, t0 by a 0.25 ns scan over +-10 ns around 10 k0 and a parabola through the three best points.
  template <class Y> inline void FitPrimary(const Y& y, int k0, const std::vector<float>& T, double& A, double& t0){
    auto eval = [&](double tt, double& a, double& chi2){ double syt = 0, stt = 0, syy = 0;
      for(int n = k0 - 4; n <= k0 + 6; n++){ const double tv = Interp(T, 10.0*n - tt), yv = y[n]; syt += yv*tv; stt += tv*tv; syy += yv*yv; }
      a = stt > 0 ? syt/stt : 0; chi2 = syy - a*syt; };
    double best = 1e300, bestT = 10.0*k0, bestA = 0; const double c0 = 10.0*k0; std::vector<double> chis;
    for(int s = -40; s <= 40; s++){ double a, ch; eval(c0 + 0.25*s, a, ch); chis.push_back(ch); if(ch < best){ best = ch; bestT = c0 + 0.25*s; bestA = a; } }
    const int i = (int)std::lround((bestT - c0)/0.25) + 40;
    if(i > 0 && i < (int)chis.size() - 1){ const double d = chis[i-1] - 2*chis[i] + chis[i+1];
      if(d > 0){ const double off = 0.5*(chis[i-1] - chis[i+1])/d; bestT += 0.25*off; double a, ch; eval(bestT, a, ch); bestA = a; } }
    A = bestA; t0 = bestT; }
}
#endif
