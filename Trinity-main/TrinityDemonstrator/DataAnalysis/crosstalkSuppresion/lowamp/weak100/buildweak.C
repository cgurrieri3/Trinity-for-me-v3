// =====================================================================================
//  buildweak.C  (crosstalkremoval/lowamp/weak100, new 2026-11-25)
//
//  Crosstalk templates of WEAK primaries (fitted A 100-240 ADC), every source pixel 0-255, built like the v1 library's linear
//  cases (buildtemplates.C step 6: T = sum A z / sum A^2 per 2.5 ns bin) so that the test model can treat 100-240 ADC pixels as
//  primaries "like higher ADC count primaries" (user 2026-11-25). Two cases per source, in the v1 receiver layout:
//    mates_weak     the 15 SIAB mates          z(u) = A T(u)   (v1 case 0 mates_low has the same form)
//    quadrant_weak  the 48 other quadrant pixels z(u) = A T(u) (v1 case 2 quadrant)
//  This macro only accumulates the sums (one worker = one part, parts add with hadd); packweak.C solves and writes the library.
//
//  Selection = Phase 1's (../lowampstack.C, frozen copy lowampstack_47e68662.C, its ReadEvent / Ev / QuadOf are used here), with
//  the user's "keep 100+ the same" (2026-11-25): Test tree, 44.0 V per entry, not the "20 flat channels" state; source ok + use;
//  its quadrant dark (no ok pixel y_raw >= 240 ADC, no ok pixel with a sample <= 1 ADC in 0-499); A, t0 = xtalk::FitPrimary with
//  the library primary of the source (k0 = largest y in 230-250); 100 <= A < 240 ADC (Phase 1 bins 100-200 + 200-240).
//  v1's relative one-source rules (outside the SIAB < 30 %, mates < 50 % of the source, CHECKLIST.md:23) are NOT used: for a
//  100-240 ADC source they sit at 30-120 ADC, inside the 230-250 noise maximum of an empty pixel (~40-60 ADC), so they would reject
//  on noise. v1 step 7 is flag-only in the prod build (STEP7FLAG), so no extra-pulse rejection here either.
//  Reference (Phase 1 finding: every event has light elsewhere and the dark quadrants shift ~ -2 ADC camera-wide; README.txt
//  RESULTS 2.): per event and sample, ref(k) = mean y over the outside-quadrant pixels at ring >= 4 (Chebyshev camera distance
//  from the source) that are ok and whose quadrant is dark; z_r(k) = y_r(k) - ref(k). An event without any reference pixel is
//  not used (counted). Phase 1 subtracted the same reference at the stack level (lowampplots.C:120); per event is the same
//  quantity for the linear estimator.
//  Grid = v1 (2.5 ns bins from u = -2500 ns, u = 10 k - t0); sums kept only for u in [-500, +1500) ns (bins 800-1599 of 2120)
//  to fit 256 sources in memory; packweak.C writes 0 outside (the v1 mates crosstalk has rung down by +1500 ns).
//
//  Usage (rootandexact.sif, see run_buildweak.sh): buildweak("<file list>", "parts/w00")
//  Output OUTDIR/sums.root: per source P<NNN>/ TH2D sAz sA2 sA2z2 sA3z sA4 + TH2F n (x = 800 u bins, y = 63 receivers, label
//  "P<r>", mates first), TH1D scalars (1 events used, 2 sum A, 3 sum A^2, 4 no reference, 5 eligible, 6 A < 100, 7 A >= 240);
//  OUTDIR/counts.txt.
// =====================================================================================
#include "lowampstack_47e68662.C"

namespace weak {
  const double kAMin = 100, kAMax = 240;        // ADC, fitted A of the weak primaries
  const double kU0 = -500, kU1 = 1500;          // ns, kept part of the v1 grid
  const int    kB0 = (int)std::lround((kU0 - xtalk::kUMin)/xtalk::kDU);    // 800
  const int    kNW = (int)std::lround((kU1 - kU0)/xtalk::kDU);             // 800
  const int    kRefRing = 4;                    // = lowampplots.C:61
  const int    kNRcv = 63;                      // 15 mates + 48 quadrant pixels
  const bool   kPrintEveryWeakCandidate = false;    // switchable per-candidate cout diagnostics
  struct Acc {
    std::vector<int> rcv, ref;                  // receivers (15 mates ascending, then 48 quadrant ascending), reference pixels
    std::vector<double> sAz, sA2, sA2z2, sA3z, sA4; std::vector<float> n;   // [ri*kNW + b]
    double N = 0, SA = 0, SA2 = 0; long nNoRef = 0, nElig = 0, nBelow = 0, nAbove = 0;
  };
}

void buildweak(const char* FILELIST, const char* OUTDIR,
               const char* LIBRARY = "../../library/CrosstalkTemplates_v1.root", long MAXENTRIES = -1)
{
  using namespace lowamp; using namespace weak;
  TStopwatch sw; gSystem->mkdir(OUTDIR, kTRUE);
  xtalk::Library lib; if(!lib.Open(LIBRARY)) return;
  std::vector<const std::vector<float>*> prim(kPix, nullptr); int nPrim = 0;
  for(int s = 0; s < kPix; s++){ prim[s] = lib.Primary(s); if(prim[s]) nPrim++; }
  printf("buildweak: %d of 256 sources have a library primary; A %.0f-%.0f ADC; u %.0f..%.0f ns (bins %d..%d)\n", nPrim, kAMin, kAMax, kU0, kU1, kB0, kB0 + kNW - 1);

  std::vector<Acc> acc(kPix);
  for(int s = 0; s < kPix; s++){ Acc& a = acc[s]; int sx, sy; CameraBin(s, &sx, &sy); const int qs = QuadOf(s);
    for(int r = 0; r < kPix; r++) if(r != s && r/kPixelsPerSIAB == s/kPixelsPerSIAB) a.rcv.push_back(r);
    for(int r = 0; r < kPix; r++) if(r/kPixelsPerSIAB != s/kPixelsPerSIAB && QuadOf(r) == qs) a.rcv.push_back(r);
    for(int r = 0; r < kPix; r++){ int x, y; CameraBin(r, &x, &y); if(QuadOf(r) != qs && std::max(std::abs(x - sx), std::abs(y - sy)) >= kRefRing) a.ref.push_back(r); }
    if((int)a.rcv.size() != kNRcv){ printf("buildweak: P%d has %zu receivers, not 63 - stop\n", s, a.rcv.size()); return; }
    if(!prim[s]) continue;
    a.sAz.assign(kNRcv*kNW, 0); a.sA2.assign(kNRcv*kNW, 0); a.sA2z2.assign(kNRcv*kNW, 0); a.sA3z.assign(kNRcv*kNW, 0); a.sA4.assign(kNRcv*kNW, 0); a.n.assign(kNRcv*kNW, 0); }

  long nFiles = 0, nUnreadable = 0, nEntries = 0, nBiasOther = 0, nBiasNan = 0, nFlat = 0;
  std::vector<std::string> files; { std::ifstream in(FILELIST); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') files.push_back(l); }
  printf("buildweak: %zu files from %s\n", files.size(), FILELIST);
  Ev E; std::vector<double> y(kSamples), ref(kSamples); std::vector<int> nref(kSamples);
  for(auto& fn : files){
    if(MAXENTRIES > 0 && nEntries >= MAXENTRIES) break;
    TFile* f = TFile::Open(fn.c_str()); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
    if(!t){ nUnreadable++; if(f){ f->Close(); delete f; } continue; }
    nFiles++; IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev);
    for(Long64_t e = 0; e < t->GetEntries(); e++){
      if(MAXENTRIES > 0 && nEntries >= MAXENTRIES) break;
      nEntries++; t->GetEntry(e); ReadEvent(ev, E);
      if(std::isnan(E.bias)){ nBiasNan++; continue; }
      if(std::fabs(E.bias - kBiasV) > 1e-3){ nBiasOther++; continue; }
      if(E.flatState){ nFlat++; continue; }
      for(int s = 0; s < kPix; s++){
        if(!prim[s] || !E.ok[s] || !E.use[s] || !E.dark[QuadOf(s)]) continue;
        Acc& a = acc[s]; a.nElig++;
        for(int k = 0; k < kSamples; k++) y[k] = E.y(s, k);
        int k0 = kW0; for(int k = kW0; k <= kW1; k++) if(y[k] > y[k0]) k0 = k;
        double A, t0; xtalk::FitPrimary(y, k0, *prim[s], A, t0);
        if(A < kAMin){ a.nBelow++; continue; } if(A >= kAMax){ a.nAbove++; continue; }
        // samples inside the kept u range
        const int k1 = std::max(0, (int)std::ceil((t0 + kU0)/10.0)), k2 = std::min(kSamples - 1, (int)std::floor((t0 + kU1)/10.0));
        for(int k = k1; k <= k2; k++){ ref[k] = 0; nref[k] = 0; }
        int nr = 0;
        for(int r : a.ref){ if(!E.ok[r] || !E.dark[QuadOf(r)]) continue; nr++;
          for(int k = k1; k <= k2; k++){ ref[k] += E.y(r, k); nref[k]++; } }
        if(!nr){ a.nNoRef++; continue; }
        for(int k = k1; k <= k2; k++) ref[k] /= nref[k];
        a.N += 1; a.SA += A; a.SA2 += A*A;
        const double A2 = A*A, A3 = A2*A, A4 = A2*A2;
        for(int ri = 0; ri < kNRcv; ri++){ const int r = a.rcv[ri]; if(!E.ok[r]) continue;
          for(int k = k1; k <= k2; k++){ const int b = Bin(10.0*k - t0) - kB0; if(b < 0 || b >= kNW) continue;
            const double z = E.y(r, k) - ref[k]; const int i = ri*kNW + b;
            a.sAz[i] += A*z; a.sA2[i] += A2; a.sA2z2[i] += A2*z*z; a.sA3z[i] += A3*z; a.sA4[i] += A4; a.n[i] += 1; } }
        if(kPrintEveryWeakCandidate) printf("cand %s E%lld P%d A %.1f t0 %.2f k0 %d ref pixels %d\n", gSystem->BaseName(fn.c_str()), e, s, A, t0, k0, nr);
      }
    }
    delete ev; f->Close(); delete f;
  }

  TFile out(Form("%s/sums.root", OUTDIR), "RECREATE");
  for(int s = 0; s < kPix; s++){ const Acc& a = acc[s]; if(!prim[s]) continue;
    TDirectory* d = out.mkdir(Form("P%03d", s)); d->cd();
    auto h2 = [&](const char* q, const std::vector<double>* v, const std::vector<float>* vf){
      TH2D h(q, Form("P%d weak 100-240 ADC: %s", s, q), kNW, kU0, kU1, kNRcv, -0.5, kNRcv - 0.5);
      for(int ri = 0; ri < kNRcv; ri++){ h.GetYaxis()->SetBinLabel(ri + 1, Form("P%d", a.rcv[ri]));
        for(int b = 0; b < kNW; b++) h.SetBinContent(b + 1, ri + 1, v ? (*v)[ri*kNW + b] : (*vf)[ri*kNW + b]); }
      h.Write(); };
    h2("sAz", &a.sAz, nullptr); h2("sA2", &a.sA2, nullptr); h2("sA2z2", &a.sA2z2, nullptr); h2("sA3z", &a.sA3z, nullptr); h2("sA4", &a.sA4, nullptr); h2("n", nullptr, &a.n);
    TH1D sc("scalars", "1 events used, 2 sum A, 3 sum A^2, 4 no reference, 5 eligible, 6 A < 100, 7 A >= 240", 7, 0.5, 7.5);
    sc.SetBinContent(1, a.N); sc.SetBinContent(2, a.SA); sc.SetBinContent(3, a.SA2); sc.SetBinContent(4, a.nNoRef); sc.SetBinContent(5, a.nElig);
    sc.SetBinContent(6, a.nBelow); sc.SetBinContent(7, a.nAbove); sc.Write(); }
  out.Close();
  FILE* c = fopen(Form("%s/counts.txt", OUTDIR), "w");
  fprintf(c, "# buildweak.C list %s library %s\nfiles %ld unreadable %ld entries %ld bias_nan %ld bias_not_44 %ld flat_state %ld\n", FILELIST, LIBRARY, nFiles, nUnreadable, nEntries, nBiasNan, nBiasOther, nFlat);
  fprintf(c, "# source eligible below100 above240 no_reference used sumA\n");
  for(int s = 0; s < kPix; s++){ const Acc& a = acc[s]; fprintf(c, "P%d %ld %ld %ld %ld %.0f %.1f\n", s, a.nElig, a.nBelow, a.nAbove, a.nNoRef, a.N, a.SA); }
  fclose(c);
  printf("done: %ld files (%ld unreadable), %ld entries, %ld not 44 V, %ld flat state, %.0f s\n", nFiles, nUnreadable, nEntries, nBiasOther, nFlat, sw.RealTime());
}
