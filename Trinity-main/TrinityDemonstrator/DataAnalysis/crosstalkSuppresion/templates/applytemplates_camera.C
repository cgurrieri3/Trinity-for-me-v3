// =====================================================================================
//  applytemplates_camera.C  (crosstalkremoval, new 2026-11-04)
//
//  applytemplates.C's correction for EVERY held-out UNSATURATED event of source pixel j, writing only what the camera
//  images and the GIF need. Your request 2026-11-04: "create a gif where the before image shows then crosstalk applied
//  then next event repeat for all saturated and then go through and make one for the un saturated".
//  The fit, prediction and correction are applytemplates.C's, copied (applytemplates.C is not changed): primary refitted
//  with T_jj (FitPrimary), mates case 1 (A < SPLIT, z = A T_low) or case 2 (z = C), other quadrant pixels case 3
//  (z = A T), on the RAW trace (raw' = raw + z), pedestal taken again. No overlay / quadrant pages and no traces.txt
//  (865 events); per event only camera_pe.txt (applytemplates.C's format) and summary.txt, in <outdir>/image<NNNN>/, and
//  one line per event in <outdir>/heldout_summary.txt.
//  Flat channels (pedestal rms < 3 ADC, e.g. the "20 flat channels" state) are not corrected (applytemplates_sat.C).
//  Output folder applied<j>_heldout/ (default), so applied<j>/image0487/ is left as it is; image 0487 is written again here
//  and checked against it.
//  Usage (rootandexact.sif): root -l -b -q 'applytemplates_camera.C+(157,"response157","applied157_heldout")'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "rawpath.h"
#include <TFile.h>
#include <TTree.h>
#include <TSystem.h>
#include <TString.h>
#include <TMD5.h>
#include <TDatime.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>

namespace {
  const int    kPixels = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const double kADCperPE = 24.1;
  const double DU = 2.5, UMIN = -2500, UMAX = 2800;                 // template grid, ns (buildtemplates.C)
  const int    NB = (int)((UMAX - UMIN)/DU);
  const int    kFitFirst = -4, kFitLast = 6;                       // primary fit window (buildtemplates.C)
  const double kResFirst = -50, kResLast = 700;                    // ns after the primary's peak sample (applytemplates.C)
  const double kFlatADC = 3;                                       // pedestal rms below this = flat channel: not corrected (applytemplates_sat.C)
  enum Cls { kPrimary = 0, kMate = 1, kQuad = 2, kOther = 3 };
  inline double Centre(int b){ return UMIN + (b + 0.5)*DU; }
  inline double Interp(const std::vector<double>& T, double u){
    const double x = (u - UMIN)/DU - 0.5; int b = (int)floor(x); const double f = x - b;
    if(b < 0) return T[0]; if(b >= NB - 1) return T[NB-1];
    return T[b]*(1-f) + T[b+1]*f;
  }
  double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }
  // applytemplates.C ReadGrid
  bool ReadGrid(const char* fn, std::map<int, std::vector<double>>& T, bool primary, int source){
    std::ifstream in(fn); if(!in){ printf("ERROR: cannot open %s\n", fn); return false; }
    std::map<int,int> pixOfCol; if(primary) pixOfCol[1] = source;
    std::string l; int row = 0;
    while(std::getline(in, l)){
      if(l.rfind("# u_ns", 0) == 0 && !primary){ std::istringstream is(l.substr(1)); std::string tok; int col = 0;
        while(is >> tok){ if(col >= 1 && tok[0] == 'P') pixOfCol[col] = atoi(tok.c_str()+1); col++; } continue; }
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); std::vector<double> v; double x; while(is >> x) v.push_back(x);
      if(row >= NB || fabs(v[0] - Centre(row)) > 0.01){ printf("ERROR: %s row %d: u = %.2f, grid expects %.2f\n", fn, row, v[0], Centre(row)); return false; }
      for(auto& pc : pixOfCol){ auto& t = T[pc.second]; if(t.empty()) t.assign(NB, 0); t[row] = v[pc.first]; }
      row++;
    }
    if(row != NB){ printf("ERROR: %s has %d rows, the grid %d\n", fn, row, NB); return false; }
    return true;
  }
  struct AEvent {
    int num = 0; TString night; std::string file; long ev = 0; std::string sample;
    double Afile = 0, t0file = 0, chi2file = 0; int k0file = -1;
    int k0 = -1; double A = 0, t0 = 0, chi2ndf = 0; bool read = false;
    std::vector<short> raw; std::vector<float> ped, rms; std::vector<char> ok;
    inline double y(int c, int n) const { return ped[c] - raw[c*kSamples + n]; }
  };
  // applytemplates.C FitPrimary
  void FitPrimary(AEvent& e, int src, const std::vector<double>& T){
    auto eval = [&](double t0, double& A, double& chi2){
      double syt = 0, stt = 0, syy = 0;
      for(int n = e.k0 + kFitFirst; n <= e.k0 + kFitLast; n++){ const double tv = Interp(T, 10.0*n - t0), yv = e.y(src, n); syt += yv*tv; stt += tv*tv; syy += yv*yv; }
      A = stt > 0 ? syt/stt : 0; chi2 = syy - A*syt; };
    double best = 1e300, bestT = 10.0*e.k0, bestA = 0; const double c0 = 10.0*e.k0;
    std::vector<double> chis;
    for(int s = -40; s <= 40; s++){ double A, ch; eval(c0 + 0.25*s, A, ch); chis.push_back(ch); if(ch < best){ best = ch; bestT = c0 + 0.25*s; bestA = A; } }
    const int i = (int)lround((bestT - c0)/0.25) + 40;
    if(i > 0 && i < (int)chis.size()-1){ const double d = chis[i-1] - 2*chis[i] + chis[i+1];
      if(d > 0){ const double off = 0.5*(chis[i-1] - chis[i+1])/d; bestT += 0.25*off; double A, ch; eval(bestT, A, ch); bestA = A; best = ch; } }
    e.t0 = bestT; e.A = bestA;
    const double sig = std::max(1.0, (double)e.rms[src]);
    e.chi2ndf = best/(sig*sig)/(kFitLast - kFitFirst + 1 - 2);
  }
}

void applytemplates_camera(int SOURCE = 157, const char* respdir = "response157", const char* outdir = "applied157_heldout",
                           int PEDFIRST = 150, int PEDLAST = 219, double SPLIT = 1500, int W0 = 230, int W1 = 250,
                           const char* archive = rawpath::kArchive)
{
  int sx, sy; CameraBin(SOURCE, &sx, &sy);
  std::vector<int> cls(kPixels, kOther); std::vector<int> mates, quad;
  for(int p = 0; p < kPixels; p++){ int x, y; CameraBin(p, &x, &y);
    if(p == SOURCE) cls[p] = kPrimary; else if(p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB){ cls[p] = kMate; mates.push_back(p); }
    else if(x/8 == sx/8 && y/8 == sy/8){ cls[p] = kQuad; quad.push_back(p); } }
  std::vector<int> receivers = mates; receivers.insert(receivers.end(), quad.begin(), quad.end());
  std::map<int, std::vector<double>> Tjj, Tlow, Chigh, Tq;
  const TString fPrim = TString::Format("%s/primary_template.txt", respdir), fLow = TString::Format("%s/templates_mates_low_linear.txt", respdir),
                fHigh = TString::Format("%s/templates_mates_high_constant.txt", respdir), fQuad = TString::Format("%s/templates_quadrant_linear.txt", respdir);
  if(!ReadGrid(fPrim, Tjj, true, SOURCE) || !ReadGrid(fLow, Tlow, false, SOURCE) || !ReadGrid(fHigh, Chigh, false, SOURCE) || !ReadGrid(fQuad, Tq, false, SOURCE)) return;
  auto md5of = [](const char* fn){ TString s = "unavailable"; if(TMD5* m = TMD5::FileChecksum(fn)){ s = m->AsString(); delete m; } return s; };
  const TString mPrim = md5of(fPrim), mLow = md5of(fLow), mHigh = md5of(fHigh), mQuad = md5of(fQuad);

  // ---- every held-out event of events.txt ----
  std::vector<AEvent> E;
  { std::ifstream in(TString::Format("%s/events.txt", respdir).Data()); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); AEvent e; std::string night; double ape, exc;
      if(!(is >> e.num >> night >> e.file >> e.ev >> e.sample >> e.Afile >> ape >> e.t0file >> e.k0file >> e.chi2file >> exc)) continue;
      if(e.sample != "heldout") continue;
      e.night = night; E.push_back(e); } }
  printf("%zu held-out events in %s/events.txt\n", E.size(), respdir);
  gSystem->mkdir(outdir, kTRUE);
  FILE* sumf = fopen(TString::Format("%s/heldout_summary.txt", outdir), "w");
  fprintf(sumf, "# P%d UNSATURATED, every held-out event of %s/events.txt corrected as applytemplates.C does (applytemplates_camera.C, %s).\n", SOURCE, respdir, TDatime().AsSQLString());
  fprintf(sumf, "# rms in %+.0f..%+.0f ns after the primary's peak sample, mean over the class's pixels, PE; noise = mean pedestal rms. camera = largest signal in samples %d-%d, mean over the 63 corrected pixels; other = the 192 pixels of the other quadrants\n",
          kResFirst, kResLast, W0, W1);
  fprintf(sumf, "# image night event A_PE mates_case mates_before mates_after mates_noise quad_before quad_after quad_noise camera_before camera_after camera_other dA_vs_events_ADC flat_not_corrected\n");

  // ---- read grouped by file, correct, write ----
  std::vector<int> order(E.size()); std::iota(order.begin(), order.end(), 0);
  std::sort(order.begin(), order.end(), [&](int a, int b){ return E[a].file != E[b].file ? E[a].file < E[b].file : E[a].ev < E[b].ev; });
  std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr; int missing = 0, done = 0;
  double gMB = 0, gMA = 0, gQB = 0, gQA = 0, gCB = 0, gCA = 0, gCO = 0, maxdA = 0;
  for(int idx : order){
    AEvent& e = E[idx];
    if(e.file != openFile){
      if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = "";
      f = TFile::Open(rawpath::resolve(e.file.c_str(), e.night, archive)); if(!f || f->IsZombie()){ f = nullptr; missing++; continue; }
      t = (TTree*)f->Get("Test"); if(!t){ f->Close(); delete f; f = nullptr; missing++; continue; }
      ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = e.file;
    }
    if(!t){ missing++; continue; }
    t->GetEntry(e.ev);
    e.raw.assign(kPixels*kSamples, 0); e.ped.assign(kPixels, 0); e.rms.assign(kPixels, 0); e.ok.assign(kPixels, 0);
    for(int c = 0; c < kPixels; c++){
      std::vector<Int_t> tr = ev->GetSignalValue(c); if((int)tr.size() < kSamples) continue;
      const double p = Mean(tr, PEDFIRST, PEDLAST); if(p < 3000 || p > 4100) continue;
      double s = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) s += (tr[n]-p)*(tr[n]-p);
      e.ped[c] = p; e.rms[c] = sqrt(s/(PEDLAST-PEDFIRST+1)); e.ok[c] = 1;
      for(int n = 0; n < kSamples; n++) e.raw[c*kSamples+n] = tr[n];
    }
    if(!e.ok[SOURCE]){ missing++; continue; }
    { int k0 = W0; for(int n = W0; n <= W1; n++) if(e.y(SOURCE, n) > e.y(SOURCE, k0)) k0 = n; e.k0 = k0; }
    FitPrimary(e, SOURCE, Tjj[SOURCE]);
    maxdA = std::max(maxdA, fabs(e.A - e.Afile));
    const int mateCase = e.A < SPLIT ? 1 : 2;
    // prediction and correction (applytemplates.C steps 4-5)
    std::vector<double> rawc(kPixels*kSamples, 0), pedc(kPixels, 0); std::vector<int> caseOf(kPixels, 0);
    for(int c = 0; c < kPixels; c++){ for(int n = 0; n < kSamples; n++) rawc[c*kSamples+n] = e.raw[c*kSamples+n]; pedc[c] = e.ped[c]; }
    int nFlat = 0;
    for(int c : receivers){
      if(!e.ok[c]) continue;
      if(e.rms[c] < kFlatADC){ nFlat++; continue; }                 // flat channel: nothing to correct (caseOf stays 0)
      caseOf[c] = cls[c] == kMate ? mateCase : 3;
      for(int n = 0; n < kSamples; n++){ const double u = 10.0*n - e.t0;
        const double zz = caseOf[c] == 1 ? e.A*Interp(Tlow[c], u) : caseOf[c] == 2 ? Interp(Chigh[c], u) : e.A*Interp(Tq[c], u);
        rawc[c*kSamples+n] = e.raw[c*kSamples+n] + zz; }
      double s = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) s += rawc[c*kSamples+n]; pedc[c] = s/(PEDLAST-PEDFIRST+1);
    }
    auto yBefore = [&](int c, int n)->double{ return e.ped[c] - e.raw[c*kSamples+n]; };
    auto yAfter  = [&](int c, int n)->double{ return pedc[c] - rawc[c*kSamples+n]; };
    // per pixel rms in -50..+700 ns of the primary's peak sample (applytemplates.C)
    std::vector<double> rB(kPixels, 0), rA(kPixels, 0);
    for(int c : receivers){ if(!e.ok[c]) continue; int m = 0;
      for(int n = 0; n < kSamples; n++){ const double tns = 10.0*(n - e.k0); if(tns < kResFirst || tns > kResLast) continue; rB[c] += pow(yBefore(c, n), 2); rA[c] += pow(yAfter(c, n), 2); m++; }
      rB[c] = sqrt(rB[c]/m); rA[c] = sqrt(rA[c]/m); }
    const TString dir = TString::Format("%s/image%04d", outdir, e.num); gSystem->mkdir(dir, kTRUE);
    auto header = [&](FILE* o, const char* what){
      fprintf(o, "# %s\n", what);
      fprintf(o, "# applytemplates_camera.C (applytemplates.C's correction). Source P%d. HELD-OUT image %04d: night %s, %s, event %ld. Fitted A %.1f ADC (%.2f PE), t0 %.2f ns, peak sample %d.\n",
              SOURCE, e.num, e.night.Data(), e.file.c_str(), e.ev, e.A, e.A/kADCperPE, e.t0, e.k0);
      fprintf(o, "# Templates (buildtemplates.C): %s %s, %s %s, %s %s, %s %s\n", fPrim.Data(), mPrim.Data(), fLow.Data(), mLow.Data(), fHigh.Data(), mHigh.Data(), fQuad.Data(), mQuad.Data());
      fprintf(o, "# Cases: SIAB mates case %d (%s), other quadrant pixels case 3 (z = A T(u)). Correction on the RAW trace: raw' = raw + z (ADC); pedestal = mean of samples %d-%d, taken again from raw'.\n",
              mateCase, mateCase == 1 ? "z = A T_low(u), A < 1500 ADC" : "z = C(u), A >= 1500 ADC", PEDFIRST, PEDLAST);
    };
    { FILE* o = fopen(dir + "/summary.txt", "w"); header(o, "Per pixel: rms before and after the correction");
      fprintf(o, "# Window: %+.0f..%+.0f ns after the primary's peak sample. pixel SIAB camera_x camera_y class case noise_ADC rms_before_ADC rms_after_ADC rms_before_PE rms_after_PE\n", kResFirst, kResLast);
      for(int c : receivers){ int x, y; CameraBin(c, &x, &y);
        if(!e.ok[c]){ fprintf(o, "%d %d %d %d %s not_readable\n", c, c/kPixelsPerSIAB, x, y, cls[c] == kMate ? "SIAB_mate" : "quadrant"); continue; }
        fprintf(o, "%d %d %d %d %s %d %.1f %.1f %.1f %.2f %.2f\n", c, c/kPixelsPerSIAB, x, y, cls[c] == kMate ? "SIAB_mate" : "quadrant", caseOf[c], e.rms[c], rB[c], rA[c], rB[c]/kADCperPE, rA[c]/kADCperPE); }
      fclose(o); }
    double cB = 0, cA = 0, cO = 0; int nc = 0, no = 0;
    { FILE* o = fopen(dir + "/camera_pe.txt", "w"); header(o, "Every channel's PE before and after the correction, input of the camera images (cameraimages.C)");
      fprintf(o, "# EVENT image=%04d night=%s event=%ld source=%d A_PE=%.2f mates_case=%d window=%d-%d peak_sample=%d\n", e.num, e.night.Data(), e.ev, SOURCE, e.A/kADCperPE, mateCase, W0, W1, e.k0);
      fprintf(o, "# PE = signal / %.1f ADC; signal = pedestal - trace, pedestal = mean of samples %d-%d (after: of the corrected trace). peak = largest signal in samples %d-%d; snap = signal at the primary's peak sample %d. camera x, y = CameraBin (sky up).\n",
              kADCperPE, PEDFIRST, PEDLAST, W0, W1, e.k0);
      fprintf(o, "# pixel SIAB camera_x camera_y class case readable  peak_before_PE peak_before_sample peak_after_PE peak_after_sample  snap_before_PE snap_after_PE\n");
      const char* cn[4] = {"primary", "SIAB_mate", "quadrant", "other"};
      for(int c = 0; c < kPixels; c++){ int x, y; CameraBin(c, &x, &y);
        if(!e.ok[c]){ fprintf(o, "%d %d %d %d %s %d 0  nan -1 nan -1  nan nan\n", c, c/kPixelsPerSIAB, x, y, cn[cls[c]], caseOf[c]); continue; }
        int nb = W0, na = W0; for(int n = W0; n <= W1; n++){ if(yBefore(c, n) > yBefore(c, nb)) nb = n; if(yAfter(c, n) > yAfter(c, na)) na = n; }
        fprintf(o, "%d %d %d %d %s %d 1  %.3f %d %.3f %d  %.3f %.3f\n", c, c/kPixelsPerSIAB, x, y, cn[cls[c]], caseOf[c],
                yBefore(c, nb)/kADCperPE, nb, yAfter(c, na)/kADCperPE, na, yBefore(c, e.k0)/kADCperPE, yAfter(c, e.k0)/kADCperPE);
        if(caseOf[c] > 0){ cB += yBefore(c, nb)/kADCperPE; cA += yAfter(c, na)/kADCperPE; nc++; } else if(cls[c] == kOther){ cO += yBefore(c, nb)/kADCperPE; no++; } }
      fclose(o); }
    double mB = 0, mA = 0, mN = 0, qB = 0, qA = 0, qN = 0; int nm = 0, nq = 0;
    for(int c : mates) if(e.ok[c] && caseOf[c] > 0){ mB += rB[c]; mA += rA[c]; mN += e.rms[c]; nm++; }
    for(int c : quad)  if(e.ok[c] && caseOf[c] > 0){ qB += rB[c]; qA += rA[c]; qN += e.rms[c]; nq++; }
    fprintf(sumf, "%04d %s %ld %.2f %d %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %d\n", e.num, e.night.Data(), e.ev, e.A/kADCperPE, mateCase,
            mB/nm/kADCperPE, mA/nm/kADCperPE, mN/nm/kADCperPE, qB/nq/kADCperPE, qA/nq/kADCperPE, qN/nq/kADCperPE, cB/nc, cA/nc, cO/no, e.A - e.Afile, nFlat);
    gMB += mB/nm/kADCperPE; gMA += mA/nm/kADCperPE; gQB += qB/nq/kADCperPE; gQA += qA/nq/kADCperPE; gCB += cB/nc; gCA += cA/nc; gCO += cO/no; done++;
    e.raw.clear(); e.raw.shrink_to_fit();
    if(done % 100 == 0) printf("  %d events done\n", done);
  }
  if(ev) delete ev; if(f){ f->Close(); delete f; }
  if(done) fprintf(sumf, "# mean of the %d events: mates %.2f -> %.2f PE, quadrant %.2f -> %.2f PE, camera %.2f -> %.2f PE (other quadrants %.2f)\n", done, gMB/done, gMA/done, gQB/done, gQA/done, gCB/done, gCA/done, gCO/done);
  fclose(sumf);
  printf("done: %d events, %d not readable; refitted A vs events.txt: largest |dA| %.2f ADC\n", done, missing, maxdA);
  if(done) printf("mean of the %d events: mates %.2f -> %.2f PE, quadrant %.2f -> %.2f PE, camera (63 corrected, largest in %d-%d) %.2f -> %.2f PE, other quadrants %.2f PE\n",
                  done, gMB/done, gMA/done, gQB/done, gQA/done, W0, W1, gCB/done, gCA/done, gCO/done);
  printf("wrote %s/image<NNNN>/camera_pe.txt + summary.txt and %s/heldout_summary.txt\n", outdir, outdir);
}
