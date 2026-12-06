// =====================================================================================
//  regressNsource.C  (crosstalkremoval/multiprimary, new 2026-11-06) - step N1 of the multi-source plan
//
//  Checks fitNsource.h on the two-primary pool events (../twoprimary/<pool>/dataset/pairs.root, read only):
//   R1  one source alone: FitSources == xtalk::FitPrimary (A, t0), every unsaturated primary         -> must be identical
//   R2  the pool's two primaries, cross terms x 1 (mode A) and x 0.6 (a mode B factor): FitSources vs fit2p::FitEvent
//       (one / both saturated: the same alternation -> must be identical; both unsaturated: fit2p scans an 81 x 81 time
//       grid, FitSources does coordinate descent -> differences reported: max, counts above 0.1 PE / 0.1 ns, worst events)
//   R3  information for the 20 PE rethink (your reminder): FindSources(20 PE raw, connected, primary's SIAB) on the same
//       events: N found, whether the pool's two primaries are among them, unconnected / outside-SIAB pixels >= 20 PE, and
//       "crosstalk-only" secondaries (below 20 PE once the other sources' fitted crosstalk is removed, mode A)
//  Output <outdir>/regression.txt, regression_events.txt, sources_pool.txt.  Usage: ./run_regressNsource.sh [outdir]
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IPlotTools.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "fitNsource.h"
#include <TFile.h>
#include <TTree.h>
#include <TString.h>
#include <TSystem.h>
#include <TMD5.h>
#include <TDatime.h>
#include <sstream>
#include <algorithm>
#include <vector>
#include <string>
#include <map>
#include <cmath>
#include <cstdio>

namespace rg {
  const int NPIX = fitN::kPixels, NS = fitN::kSamples, PEDFIRST = 0, PEDLAST = 99; const double ADCPE = fitN::kADCperPE, kFlatADC = 3;
  struct Max { double v = 0; std::string where; void Take(double x, const std::string& w){ if(std::isfinite(x) && fabs(x) > v){ v = fabs(x); where = w; } } };
  TString md5of(const char* fn){ TString s = "unavailable"; if(TMD5* m = TMD5::FileChecksum(fn)){ s = m->AsString(); delete m; } return s; }
}

void regressNsource(const char* outdir = "regression", const char* pools = "P116_P117_pool_satok,P252_P253_pool_satok,P45_P46_pool_satok,P196_P197_pool_satok,P12_P13_pool_satok",
                    const char* library = "../library/CrosstalkTemplates_v1.root", double secPE = 20, int VERBOSE = 0)
{
  using namespace rg;
  xtalk::Library lib; if(!lib.Open(library)) return;
  gSystem->mkdir(outdir, kTRUE);
  FILE* fe = fopen(TString::Format("%s/regression_events.txt", outdir), "w");
  fprintf(fe, "# regressNsource.C %s. Per event: the pool's two primaries, fit2p::FitEvent (2p) vs fitNsource FitSources (N) at cross-term factor xs.\n", TDatime().AsSQLString());
  fprintf(fe, "# A in PE (unsaturated), t = t0 (unsat) or t_half (sat), ns; chi2w/ndf of the unsaturated windows\n");
  fprintf(fe, "# pool event category xs pix_a sat_a A_a_2p A_a_N t_a_2p t_a_N pix_b sat_b A_b_2p A_b_N t_b_2p t_b_N chi2ndf_2p chi2ndf_N sweeps flags_N\n");
  FILE* fs = fopen(TString::Format("%s/sources_pool.txt", outdir), "w");
  fprintf(fs, "# FindSources (secondaries >= %.1f PE RAW, connected, in the primary's SIAB) on the two-primary pool events. Sources primary first, PE raw.\n", secPE);
  fprintf(fs, "# pool event category N pool_PA_found pool_PB_found sources(pix:PE_raw:PE_after_other_sources_crosstalk) unconnected n_outside_SIAB max_outside_PE n_crosstalk_only\n");

  // R1 / R2 bookkeeping
  Max r1A, r1t; int r1n = 0;
  struct Cmp { Max A, t, th, chi; int n = 0, nA01 = 0, nt01 = 0, nSat = 0, nNotConv = 0; };
  std::map<std::pair<double,int>, Cmp> R2;                  // (xs, category)
  // R3 bookkeeping
  std::map<int, std::map<int, int>> nByCat; int nBothFound = 0, nEv = 0, nXtalkOnly = 0, nEvXtalkOnly = 0, nSecTotal = 0;
  std::map<int, int> xtalkOnlyByCat, secByCat;

  std::stringstream pl(pools); std::string pool;
  while(std::getline(pl, pool, ',')){
    const TString fn = TString::Format("../twoprimary/%s/dataset/pairs.root", pool.c_str());
    TFile fin(fn); TTree* t = (TTree*)fin.Get("pairs"); if(!t){ printf("ERROR: no tree pairs in %s\n", fn.Data()); continue; }
    Int_t PA, PB; static Short_t raw[NPIX*NS]; t->SetBranchAddress("PA", &PA); t->SetBranchAddress("PB", &PB); t->SetBranchAddress("raw", raw);
    printf("%s: %lld events\n", fn.Data(), t->GetEntries());
    for(Long64_t k = 0; k < t->GetEntries(); k++){ t->GetEntry(k); const int ev = k + 1;
      std::vector<double> ped(NPIX, 0), rms(NPIX, 0); std::vector<char> ok(NPIX, 0);
      for(int c = 0; c < NPIX; c++){ const short* r = &raw[c*NS]; double s = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) s += r[n]; const double p = s/(PEDLAST-PEDFIRST+1);
        if(p < 3000 || p > 4100) continue; double v = 0; for(int n = PEDFIRST; n <= PEDLAST; n++) v += (r[n]-p)*(r[n]-p); ped[c] = p; rms[c] = sqrt(v/(PEDLAST-PEDFIRST+1)); ok[c] = 1; }
      if(!ok[PA] || !ok[PB]) continue;
      fitN::Src P[2] = {fitN::MakeSrc(raw, PA, ped[PA], rms[PA]), fitN::MakeSrc(raw, PB, ped[PB], rms[PB])};
      const int cat = (P[0].sat + P[1].sat) == 0 ? 1 : (P[0].sat && P[1].sat) ? 2 : 3;
      const std::string tag = pool + Form(" %04d", ev);
      // ---- R1 ----
      for(int m = 0; m < 2; m++){ if(P[m].sat) continue; const std::vector<float>* T = lib.Primary(P[m].pix); if(!T) continue;
        std::vector<double> y(NS); for(int n = 0; n < NS; n++) y[n] = ped[P[m].pix] - raw[P[m].pix*NS + n];
        double A, t0; xtalk::FitPrimary(y, P[m].k0, *T, A, t0);
        fitN::Result F = fitN::FitSources(lib, raw, {P[m]}, true, 1.0, 0);
        r1A.Take(F.s[0].A - A, tag + Form(" P%d", P[m].pix)); r1t.Take(F.s[0].t - t0, tag + Form(" P%d", P[m].pix)); r1n++; }
      // ---- R2 ----
      for(double xs : {1.0, 0.6}){
        fit2p::Fit G = fit2p::FitEvent(lib, raw, P[0], P[1], true, false, xs);
        fitN::Result F = fitN::FitSources(lib, raw, {P[0], P[1]}, true, xs, 0);
        Cmp& C = R2[{xs, cat}]; C.n++; if(!F.converged) C.nNotConv++;
        for(int m = 0; m < 2; m++){ const fit2p::Prim& g = G.p[m]; const fitN::Src& q = F.s[m]; const std::string w = tag + Form(" P%d", q.pix);
          if(q.sat){ C.th.Take(q.thalf - g.thalf, w); C.nSat++; if(fabs(q.thalf - g.thalf) > 0.1) C.nt01++; }
          else { C.A.Take((q.A - g.A)/ADCPE, w); C.t.Take(q.t - g.t, w); if(fabs(q.A - g.A)/ADCPE > 0.1) C.nA01++; if(fabs(q.t - g.t) > 0.1) C.nt01++; } }
        const double c2 = G.ndf ? G.chi2w/G.ndf : NAN, cN = F.ndf ? F.chi2w/F.ndf : NAN; C.chi.Take(cN - c2, tag);
        auto val = [&](const fit2p::Prim& q, bool A){ return A ? (q.sat ? NAN : q.A/ADCPE) : (q.sat ? q.thalf : q.t); };
        fprintf(fe, "%s %d %.2f %d %d %.4f %.4f %.4f %.4f %d %d %.4f %.4f %.4f %.4f %.4f %.4f %d %s\n", tag.c_str(), cat, xs,
                P[0].pix, (int)P[0].sat, val(G.p[0], true), val(F.s[0], true), val(G.p[0], false), val(F.s[0], false),
                P[1].pix, (int)P[1].sat, val(G.p[1], true), val(F.s[1], true), val(G.p[1], false), val(F.s[1], false), c2, cN, F.sweeps, F.Flags().c_str()); }
      // ---- R3: FindSources on the same event ----
      fitN::Found S = fitN::FindSources(raw, ped, rms, ok, secPE, kFlatADC, CameraBin);
      std::vector<fitN::Src> init; for(int p : S.sources) init.push_back(fitN::MakeSrc(raw, p, ped[p], rms[p]));
      fitN::Result F = fitN::FitSources(lib, raw, init, true, 1.0, 0);
      int nxo = 0; TString list;
      for(size_t i = 0; i < S.sources.size(); i++){ const int p = S.sources[i]; double best = -1e9;
        for(int n = fit2p::kW0; n <= fit2p::kW1; n++){ double v = ped[p] - raw[p*NS + n]; for(size_t j = 0; j < F.s.size(); j++) if(j != i) v -= fitN::Cross(lib, F.s[j], p, n, 1.0); best = std::max(best, v); }
        const double after = best/ADCPE; if(i > 0 && after < secPE) nxo++;
        list += TString::Format("%s%d:%.1f:%.1f", i ? "," : "", p, S.pe[i], after); }
      TString unc; for(size_t i = 0; i < S.unconnected.size(); i++) unc += TString::Format("%s%d", i ? "," : "", S.unconnected[i]); if(!unc.Length()) unc = "-";
      const bool fa = std::find(S.sources.begin(), S.sources.end(), PA) != S.sources.end(), fb = std::find(S.sources.begin(), S.sources.end(), PB) != S.sources.end();
      fprintf(fs, "%s %d %zu %d %d %s %s %d %.1f %d\n", tag.c_str(), cat, S.sources.size(), fa, fb, list.Data(), unc.Data(), S.nOutside, S.maxOutsidePE, nxo);
      nEv++; nByCat[cat][std::min((int)S.sources.size(), 7)]++; if(fa && fb) nBothFound++;
      secByCat[cat] += S.sources.size() - 1; nSecTotal += S.sources.size() - 1; xtalkOnlyByCat[cat] += nxo; nXtalkOnly += nxo; if(nxo) nEvXtalkOnly++;
      if(VERBOSE) printf("%s cat %d: N %zu (%s)\n", tag.c_str(), cat, S.sources.size(), list.Data());
    }
  }
  fclose(fe); fclose(fs);

  FILE* o = fopen(TString::Format("%s/regression.txt", outdir), "w");
  auto both = [&](FILE* f, const char* fmt, auto... a){ fprintf(f, fmt, a...); printf(fmt, a...); };
  both(o, "# regressNsource.C %s. fitNsource.h md5 %s, ../twoprimary/fit2primary.h md5 %s, library %s md5 %s\n", TDatime().AsSQLString(),
       md5of("fitNsource.h").Data(), md5of("../twoprimary/fit2primary.h").Data(), library, md5of(library).Data());
  both(o, "R1 one source alone vs xtalk::FitPrimary: %d unsaturated primaries, max |dA| %.3g ADC (%s), max |dt| %.3g ns (%s)\n", r1n, r1A.v, r1A.where.c_str(), r1t.v, r1t.where.c_str());
  const char* catName[4] = {"", "both unsaturated", "both saturated", "one saturated"};
  for(auto& kv : R2){ const Cmp& C = kv.second;
    both(o, "R2 xs %.1f, category %d (%s): %d events; unsat max |dA| %.3g PE (%s), max |dt| %.3g ns (%s); sat max |dt_half| %.3g ns (%s); max |d chi2/ndf| %.3g (%s); events with |dA| > 0.1 PE: %d, |dt| > 0.1 ns: %d; not converged %d\n",
         kv.first.first, kv.first.second, catName[kv.first.second], C.n, C.A.v, C.A.where.c_str(), C.t.v, C.t.where.c_str(), C.th.v, C.th.where.c_str(), C.chi.v, C.chi.where.c_str(), C.nA01, C.nt01, C.nNotConv); }
  both(o, "R3 FindSources (%.0f PE raw, connected, primary's SIAB) on %d pool events: both pool primaries found in %d; secondaries %d in total, %d of them crosstalk-only (< %.0f PE after the other sources' crosstalk), in %d events\n",
       secPE, nEv, nBothFound, nSecTotal, nXtalkOnly, secPE, nEvXtalkOnly);
  for(auto& kv : nByCat){ TString s; for(auto& n : kv.second) s += TString::Format("  N=%d%s: %d", n.first, n.first == 7 ? "+" : "", n.second);
    both(o, "R3 category %d (%s): secondaries %d, crosstalk-only %d;%s\n", kv.first, catName[kv.first], secByCat[kv.first], xtalkOnlyByCat[kv.first], s.Data()); }
  fclose(o);
  printf("wrote %s/regression.txt, regression_events.txt, sources_pool.txt\n", outdir);
}
