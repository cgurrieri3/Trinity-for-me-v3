// =====================================================================================
//  applyAllSignal.C  (crosstalkremoval/allsignal, new 2026-11-14) - plan ~/.claude/plans/i-have-updates-on-dreamy-rain.md step 1.2
//  Analysis driver of the callable model CrosstalkRemoval.h (xtr::Model::Correct): reads scan files, runs the model on the events
//  of a list, writes text files per event and tables; PAGES 1: the pages of AllSignalPages.h (PNG, + PDF with PDFS 1; 2026-11-15).
//
//  Input: scan files with tree "events" (scanAllSignal.C / ../multisiab/scanMultiSIAB.C) or "sources" (../multiprimary/scanNsource.C);
//  branches night, file, entry, raw; nroi + roimusic when present (scanAllSignal.C; else no trigger record -> trig_fallback 1).
//  Settings: the model's AS_* environment variables (xtr::Settings::FromEnv, listed in CrosstalkRemoval.h); VERBOSE = AS_VERBOSE.
//  Per event <outdir>/event_<label>/:
//    summary.txt     '#' lines: trigger, settings, per SIAB K_S / delta_S / stages / rounds, per quadrant K_Q / delta_Q. Non-# lines in
//                    applyMultiSIAB.C's format (applyMultiSIAB.C:428-435): primary rows "primary|secondary pixel sat raw_ADC
//                    ADC_after_others_crosstalk A_joint t0_or_thalf A_single floor_run case_mates rms_before rms_after", then
//                    "pixel class corrected scale rms_before rms_after peak_before peak_after noise" per pixel of the touched quadrants.
//                    With AS_SIGNALS 0 + AS_PRIMRULE 0 these lines must equal applyMultiSIAB.C / pages_v5 (regression R4).
//    camera_pe.txt   pixel class readable peak_before_ADC peak_after_ADC (applyMultiSIAB.C:437-438 format)
//    pixels.txt      NEW: every pixel's role, own signal A_i / t_i (+ error, K-A correlation), the factors and delays used
//    rounds.txt      every stage / round line of the SIAB fits and the quadrant step (the model's hist)
//  Tables <outdir>/applied_summary<tag>.txt, siabs<tag>.txt, quadrants<tag>.txt: one line per event / source SIAB / quadrant.
//  Metrics as applyMultiSIAB.C:385-392: rms over -50..+700 ns after the pixel's quadrant's earliest source (untouched quadrants:
//  the event's earliest), peak = largest y in samples 230-250, after = corrected trace with its pedestal (0-99) recomputed.
//  Pages (PAGES 1, AllSignalPages.h): camera_before_after, quadrant_Q<q>, fit_S<s>, ksum_S<s> + krecv_S<s>, kquad_Q<q> + krecv_Q<q>.
//  Usage: ./run_applyAllSignal.sh <event list "night file entry"> <outdir> [scan dir] [pages] [pdfs]
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "CrosstalkRemoval.h"
#include "AllSignalPages.h"
#include <TFile.h>
#include <TTree.h>
#include <TSystem.h>
#include <TString.h>
#include <TDatime.h>
#include <TStopwatch.h>
#include <fstream>
#include <sstream>
#include <tuple>

void applyAllSignal(const char* fileList, const char* eventList, const char* outdir, int PAGES = 0, int VERBOSE = 1,
                    const char* library = "../library/CrosstalkTemplates_v1.root", int PDFS = 1, const char* tag = "")
{
  using namespace xtr;
  setvbuf(stdout, NULL, _IOLBF, 0);
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird);          // pages: = applyMultiSIAB.C:140-142
  gStyle->SetLineScalePS(0.6); gStyle->SetLineStyleString(11, "6 4");
  Settings set = Settings::FromEnv(); set.verbose = VERBOSE;
  Model model; if(!model.Open(library)) return;
  gSystem->mkdir(outdir, kTRUE);
  std::set<std::tuple<std::string, std::string, long>> want;
  { std::ifstream in(eventList); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string n, f; long e; if(ss >> n >> f >> e) want.emplace(n, f, e); } }
  std::vector<std::string> files; { std::ifstream in(fileList); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') files.push_back(l); }
  printf("applyAllSignal: %zu events wanted from %zu scan files; settings %s\n", want.size(), files.size(), set.Text().c_str());
  if(PAGES) printf("applyAllSignal: pages on (AllSignalPages.h), PDFs %s\n", PDFS ? "too" : "off");
  const TString day = TDatime().AsSQLString();
  std::vector<std::string> sumLines, siabLines, quadLines; int nDone = 0;

  for(const std::string& fn : files){
    TFile fin(fn.c_str()); TTree* t = (TTree*)fin.Get("events"); if(!t) t = (TTree*)fin.Get("sources"); if(!t){ printf("no events/sources tree in %s\n", fn.c_str()); continue; }
    char night[16], file[256]; Long64_t entry; static Short_t raw[NPIX*NS]; Int_t nroi = 0, roi[64];
    t->SetBranchAddress("night", night); t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry); t->SetBranchAddress("raw", raw);
    const bool hasRoi = t->GetBranch("roimusic") && t->GetBranch("nroi"); if(hasRoi){ t->SetBranchAddress("nroi", &nroi); t->SetBranchAddress("roimusic", roi); }
    for(Long64_t ke = 0; ke < t->GetEntries(); ke++){ t->GetEntry(ke);
      if(!want.count(std::make_tuple(std::string(night), std::string(file), (long)entry))) continue;
      TString base = file; const Ssiz_t tp = base.Index("T"); TString hms = tp > 0 ? TString(base(tp + 1, 8)).ReplaceAll(":", "") : TString("x");
      const Ssiz_t dot = base.Last('.'); TString part = dot > 4 ? TString(base(dot - 4, 4)) : TString("0");
      const TString label = TString::Format("%s_%s_%s_E%lld", night, hms.Data(), part.Data(), entry);
      std::vector<Int_t> rv; if(hasRoi) rv.assign(roi, roi + std::min(nroi, 64));
      if(VERBOSE) printf("\n==== %s\n", label.Data());
      TStopwatch sw; const Result r = model.Correct(raw, rv, set); const double secs = sw.RealTime();
      if(!r.ok){ printf("WARNING %s: model not ok (%s), skipped\n", label.Data(), r.why.c_str()); continue; }
      if(r.siabs.empty()){ printf("WARNING %s: no primaries, nothing corrected (flags %s)\n", label.Data(), r.Flags().c_str()); }

      // ---- metrics (applyMultiSIAB.C:380-397, same arithmetic) ----
      const std::vector<Pixel>& P = r.pix;
      auto yB = [&](int c, int n)->double{ return P[c].ped - raw[c*NS + n]; };
      std::vector<double> pedc(NPIX); for(int c = 0; c < NPIX; c++) pedc[c] = P[c].ped;
      for(int c = 0; c < NPIX; c++){ if(!(P[c].nOwn + P[c].nQ)) continue; double s = 0; for(int n = 0; n <= 99; n++) s += r.corrected[c*NS + n]; pedc[c] = s/100; }
      auto yA = [&](int c, int n)->double{ return pedc[c] - r.corrected[c*NS + n]; };
      std::vector<int> quadTouched(4, -1); for(size_t qi = 0; qi < r.quads.size(); qi++) quadTouched[r.quads[qi].q] = qi;
      double trefAll = 1e300; for(const QuadFit& Q : r.quads) trefAll = std::min(trefAll, Q.tref);
      std::vector<double> rmsB(NPIX, NAN), rmsA(NPIX, NAN), camBA(NPIX, NAN), camA(NPIX, NAN);
      for(int c = 0; c < NPIX; c++){ if(!P[c].ok) continue; const double tr = quadTouched[P[c].quad] >= 0 ? r.quads[quadTouched[P[c].quad]].tref : trefAll; double b = 0, a = 0; int k = 0;
        for(int n = 0; n < NS; n++){ const double u = 10.0*n - tr; if(u < kResFirst || u > kResLast) continue; b += yB(c,n)*yB(c,n); a += yA(c,n)*yA(c,n); k++; }
        rmsB[c] = sqrt(b/k); rmsA[c] = sqrt(a/k); double mb = -1e9, ma = -1e9;
        for(int n = fit2p::kW0; n <= fit2p::kW1; n++){ mb = std::max(mb, yB(c,n)); ma = std::max(ma, yA(c,n)); } camBA[c] = mb; camA[c] = ma; }
      // each primary after the other primaries' crosstalk (applyMultiSIAB.C:395-397): (y - quadrant part) - own-SIAB part, 230-250; stored /24.1 there
      std::map<int,double> peAfter, afterADC;
      for(const SIABFit& S : r.siabs) for(int p : S.prim){ double best = -1e9;
        for(int n = fit2p::kW0; n <= fit2p::kW1; n++) best = std::max(best, yB(p, n) - (P[p].xQ.empty() ? 0.0 : P[p].xQ[n]) - (P[p].xOwn.empty() ? 0.0 : P[p].xOwn[n]));
        peAfter[p] = best/kADCperPE; afterADC[p] = best; }
      auto mean = [&](const std::vector<int>& sel, const std::vector<double>& v, bool noise = false){ double s = 0; int m = 0; for(int c : sel) if(P[c].ok && (P[c].nOwn + P[c].nQ)){ s += noise ? P[c].rms : v[c]; m++; } return m ? s/m : NAN; };
      auto ownA = [&](const std::vector<int>& sel, double& med, int& nneg, double& cmax){ std::vector<double> v; nneg = 0; cmax = 0;
        for(int c : sel){ if(!std::isfinite(P[c].A) || P[c].primary) continue; v.push_back(P[c].A); if(P[c].A < 0) nneg++; if(std::isfinite(P[c].corrKA)) cmax = std::max(cmax, fabs(P[c].corrKA)); }
        std::sort(v.begin(), v.end()); med = v.empty() ? NAN : (v.size() % 2 ? v[v.size()/2] : 0.5*(v[v.size()/2 - 1] + v[v.size()/2])); return (int)v.size(); };

      // ---- files ----
      const TString dir = TString::Format("%s/event_%s", outdir, label.Data()); gSystem->mkdir(dir, kTRUE);
      { FILE* o = fopen(dir + "/summary.txt", "w");
        fprintf(o, "# applyAllSignal.C %s. %s %s entry %lld. Model CrosstalkRemoval.h, %s\n", day.Data(), night, file, entry, set.Text().c_str());
        fprintf(o, "# trigger: %d ROI values, cell %d -> SIAB %d, fallback %d (cell MUSIC best %.1f ADC); brightest P%d. %d primaries (%d saturated) in %zu SIABs, %zu quadrants. Flags %s. %.2f s\n",
                r.nroi, r.trigCell, r.trigSIAB, r.trigFallback, r.cellBest, r.brightest, r.nPrim, r.nSat, r.siabs.size(), r.quads.size(), r.Flags().c_str(), secs);
        for(const QuadFit& Q : r.quads){ std::vector<int> v; for(int c = 0; c < NPIX; c++) if(P[c].quad == Q.q && P[c].role == kQuad) v.push_back(c);
          fprintf(o, "# QUADRANT Q%d: K_Q %.4f +- %.4f delta_Q %+.1f (%s%s, %d receivers, %d free), rounds %d %s; rms of its SIABs without primaries %.3f -> %.3f ADC (noise %.3f)\n", Q.q, Q.K.K, Q.K.Kerr, Q.K.d,
                  Q.applied ? "applied" : "not applied", Q.fallback ? ", from the source SIABs" : "", Q.K.nRecv, Q.K.nFree, Q.rounds, StopText(Q.converged, Q.cycled), mean(v, rmsB), mean(v, rmsA), mean(v, rmsB, true));
          for(int k : Q.fits){ const SIABFit& S = r.siabs[k]; double med; int nneg; double cmax; const int na = ownA(S.mates, med, nneg, cmax);
            fprintf(o, "# SIAB S%d (Q%d, #%d%s): %zu primaries, brightest P%d raw %.2f ADC; fit x %.4f delayed %+.1f, K_S %.4f +- %.4f delta_S %+.1f (%s, %d receivers, %d free), %d stages, %d rounds %s; "
                       "chi2/ndf %.3f; K first round %.4f, after the quadrant step (logged) %.4f %+.1f; own A of %d non-primaries: median %.2f ADC, %d negative, largest |corr(K,A)| %.3f; flags %s; SIAB rms %.3f -> %.3f ADC (noise %.3f)\n",
                    S.siab, S.quad, S.order + 1, S.trigger ? ", trigger" : "", S.prim.size(), S.prim[0], S.primADC[0], S.F.xscale, S.F.xshift, S.K.K, S.K.Kerr, S.K.d, S.applyK ? "applied" : "N = 1, x 1",
                    S.K.nRecv, S.K.nFree, S.stages, S.rounds, StopText(S.converged, S.cycled), S.K.ndf ? S.K.chi2/S.K.ndf : NAN, S.Kfirst, S.KafterQ, S.dAfterQ, na, med, nneg, cmax,
                    S.F.Flags().c_str(), mean(S.mates, rmsB), mean(S.mates, rmsA), mean(S.mates, rmsB, true)); } }
        fprintf(o, "# role pixel saturated raw_ADC ADC_after_others_crosstalk A_joint_ADC t0_or_thalf_ns A_single_ADC floor_run case_mates rms_before_ADC rms_after_ADC\n");
        for(const QuadFit& Q : r.quads) for(int k : Q.fits){ const SIABFit& S = r.siabs[k]; for(size_t i = 0; i < S.F.s.size(); i++){ const fitN::Src& s = S.F.s[i];
            fprintf(o, "%s %d %d %.2f %.2f %.3f %.3f %.3f %d %s %.3f %.3f\n", i == 0 ? "primary" : "secondary", s.pix, (int)s.sat, S.primADC[i], peAfter[s.pix]*kADCperPE, s.sat ? NAN : s.A, s.sat ? s.thalf : s.t,
                    s.sat ? NAN : s.A1, s.nFloor, s.caseM >= 0 ? xtalk::CaseName(s.caseM) : "none", rmsB[s.pix], rmsA[s.pix]); } }
        fprintf(o, "# per pixel: pixel class corrected scale rms_before_ADC rms_after_ADC peak_before_ADC peak_after_ADC noise_ADC (scale = own SIAB's factor; a SIAB without primaries: K_Q)\n");
        for(const QuadFit& Q : r.quads){ std::vector<int> rows; for(int k : Q.fits) for(int p : r.siabs[k].prim) rows.push_back(p);
          for(int c = 0; c < NPIX; c++) if(P[c].quad == Q.q && P[c].role == kMate) rows.push_back(c);
          for(int c = 0; c < NPIX; c++) if(P[c].quad == Q.q && P[c].role == kQuad) rows.push_back(c);
          for(int c : rows) fprintf(o, "%d %s %d %.4f %.3f %.3f %.3f %.3f %.3f\n", c, RoleName(P[c].role), P[c].nOwn + P[c].nQ, P[c].role == kQuad ? P[c].scaleQ : P[c].scaleOwn, rmsB[c], rmsA[c], camBA[c], camA[c], P[c].rms); }
        fclose(o); }
      { FILE* o = fopen(dir + "/camera_pe.txt", "w"); fprintf(o, "# pixel class readable peak_before_ADC peak_after_ADC (largest signal in samples 230-250)\n");
        for(int c = 0; c < NPIX; c++) fprintf(o, "%d %s %d %.3f %.3f\n", c, RoleName(P[c].role), (int)P[c].ok, camBA[c], camA[c]); fclose(o); }
      { FILE* o = fopen(dir + "/pixels.txt", "w");
        fprintf(o, "# pixel siab quadrant role primary_order readable not_flat saturated pedestal_ADC noise_ADC raw_amplitude_ADC A_ADC A_err_ADC t_ns corr_K_A fit_step scale_own delay_own scale_Q delay_Q "
                   "n_own_terms n_quadrant_terms floor_kept peak_before_ADC peak_after_ADC rms_before_ADC rms_after_ADC\n"
                   "# A, t = the pixel's own signal: fit_step 1 = the primaries' joint fit (saturated: A nan, t = t_half), 2 = the SIAB joint fit, 3 = the quadrant joint fit, 0 = none; t in ns of the trace (10 ns x sample)\n");
        for(int c = 0; c < NPIX; c++){ const Pixel& q = P[c];
          fprintf(o, "%d %d %d %s %d %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.4f %d %.4f %.1f %.4f %.1f %d %d %d %.3f %.3f %.3f %.3f\n", c, q.siab, q.quad, RoleName(q.role), q.order, (int)q.ok, (int)q.use, (int)q.sat,
                  q.ped, q.rms, q.yRaw, q.A, q.Aerr, q.t, q.corrKA, q.fitStep, q.scaleOwn, q.delayOwn, q.scaleQ, q.delayQ, q.nOwn, q.nQ, q.floorKept, camBA[c], camA[c], rmsB[c], rmsA[c]); }
        fclose(o); }
      { FILE* o = fopen(dir + "/rounds.txt", "w"); fprintf(o, "# applyAllSignal.C %s: every stage / round of the SIAB fits, then the quadrant step\n", label.Data());
        for(const SIABFit& S : r.siabs) for(auto& h : S.hist) fprintf(o, "%s\n", h.c_str());
        for(const QuadFit& Q : r.quads) for(auto& h : Q.hist) fprintf(o, "%s\n", h.c_str()); fclose(o); }
      // tables
      { std::string order; for(const QuadFit& Q : r.quads){ order += (order.empty() ? "" : " ") + std::string(Form("Q%d:", Q.q)); for(size_t j = 0; j < Q.fits.size(); j++) order += Form("%sS%d(%zu)", j ? ">" : "", r.siabs[Q.fits[j]].siab, r.siabs[Q.fits[j]].prim.size()); }
        int nNotConv = 0; for(const SIABFit& S : r.siabs) nNotConv += !S.converged && !S.cycled; for(const QuadFit& Q : r.quads) nNotConv += !Q.converged && !Q.cycled;   // a 2-cycle stop (AS_CYCLESTOP) is not counted
        sumLines.push_back(Form("%s %s %s %lld %d %d %d %d %d %.2f %zu %zu %d %d %d %.2f %s %s", label.Data(), night, file, entry, r.nroi, r.trigCell, r.trigSIAB, r.trigFallback, r.brightest, r.brightest >= 0 ? P[r.brightest].yRaw : NAN,
                                r.siabs.size(), r.quads.size(), r.nPrim, r.nSat, nNotConv, secs, order.empty() ? "-" : order.c_str(), r.Flags().c_str())); }
      for(const SIABFit& S : r.siabs){ double med; int nneg; double cmax; const int na = ownA(S.mates, med, nneg, cmax); int ns = 0; for(int c : S.prim) ns += P[c].sat;
        std::string sk; for(size_t j = 0; j < S.stageK.size(); j++) sk += Form("%s%.4f", j ? "," : "", S.stageK[j]);
        siabLines.push_back(Form("%s %d %d %d %d %zu %d %d %.2f %.4f %.1f %.4f %.4f %.1f %d %.3f %d %d %d %d %d %d %.4f %.4f %.1f %d %.3f %d %.3f %.3f %.3f %.3f %s %s", label.Data(), S.quad, S.siab, S.order + 1, (int)S.trigger,
                                 S.prim.size(), ns, S.prim[0], S.primADC[0], S.F.xscale, S.F.xshift, S.K.K, S.K.Kerr, S.K.d, (int)S.K.dEdge, S.K.ndf ? S.K.chi2/S.K.ndf : NAN, S.K.nRecv, S.K.nFree, (int)S.applyK,
                                 S.stages, S.rounds, (int)S.converged, S.Kfirst, S.KafterQ, S.dAfterQ, na, med, nneg, cmax, mean(S.mates, rmsB), mean(S.mates, rmsA), mean(S.mates, rmsB, true), sk.empty() ? "-" : sk.c_str(), S.F.Flags().c_str())); }
      for(const QuadFit& Q : r.quads){ std::vector<int> v; for(int c = 0; c < NPIX; c++) if(P[c].quad == Q.q && P[c].role == kQuad) v.push_back(c); double med; int nneg; double cmax;
        std::vector<int> all; for(int c = 0; c < NPIX; c++) if(P[c].quad == Q.q && P[c].fitStep == 3) all.push_back(c); const int na = ownA(all, med, nneg, cmax);
        quadLines.push_back(Form("%s %d %zu %d %.4f %.4f %.1f %d %.3f %d %d %d %d %d %d %d %.3f %d %.3f %.3f %.3f %.3f", label.Data(), Q.q, Q.fits.size(), Q.nSrc, Q.K.K, Q.K.Kerr, Q.K.d, (int)Q.K.dEdge, Q.K.ndf ? Q.K.chi2/Q.K.ndf : NAN,
                                 Q.K.nRecv, Q.K.nFree, (int)Q.applied, (int)Q.fallback, Q.rounds, (int)Q.converged, na, med, nneg, cmax, mean(v, rmsB), mean(v, rmsA), mean(v, rmsB, true))); }
      if(PAGES){ TStopwatch sp; asp::Ev e; e.r = &r; e.raw = raw; e.pedc = pedc; e.camBA = camBA; e.camA = camA; e.rmsB = rmsB; e.rmsA = rmsA; e.after = afterADC;
        e.label = label; e.night = night; e.entry = entry; e.dir = dir; e.lib = &model.Lib(); e.set = set; e.pdfs = PDFS; e.verbose = VERBOSE;
        for(const QuadFit& Q : r.quads){ e.orderTxt += TString::Format("%sQ%d:", e.orderTxt.Length() ? " " : "", Q.q); for(size_t j = 0; j < Q.fits.size(); j++) e.orderTxt += TString::Format("%sS%d(%zu)", j ? ">" : "", r.siabs[Q.fits[j]].siab, r.siabs[Q.fits[j]].prim.size()); }
        if(!e.orderTxt.Length()) e.orderTxt = "-";
        asp::AllPages(e); if(VERBOSE) printf("  pages: %.1f s\n", sp.RealTime()); }
      nDone++; printf("wrote %s/ (%.2f s)\n", dir.Data(), secs);
    }
  }
  auto Append = [&](const char* name, const char* head, const std::vector<std::string>& lines){ const TString fn = TString::Format("%s/%s%s.txt", outdir, name, tag);
    FILE* o = fopen(fn, "a"); fseek(o, 0, SEEK_END); if(ftell(o) == 0) fprintf(o, "%s\n", head); for(auto& s : lines) fprintf(o, "%s\n", s.c_str()); fclose(o); printf("appended %zu lines to %s\n", lines.size(), fn.Data()); };
  Append("applied_summary", "# label night file entry n_roi trig_cell trig_SIAB trig_fallback brightest brightest_ADC n_source_SIABs n_quadrants n_primaries n_saturated n_not_converged seconds order flags", sumLines);
  Append("siabs", "# label quadrant siab order trigger n_primaries n_sat brightest_primary its_raw_ADC fit_scale fit_xshift K_S K_S_err delta_S delta_at_grid_end chi2ndf n_receivers n_free K_applied stages rounds converged "
                  "K_first K_S_after_quadrant_step delta_S_after n_nonprimary_A median_nonprimary_A_ADC n_negative_A max_abs_corr_KA siab_rms_before_ADC siab_rms_after_ADC siab_noise_ADC K_per_stage flags", siabLines);
  Append("quadrants", "# label quadrant n_source_SIABs n_primaries K_Q K_Q_err delta_Q delta_at_grid_end chi2ndf n_receivers n_free applied KQ_from_source_SIABs rounds converged n_A median_A_ADC n_negative_A max_abs_corr_KA "
                      "rms_before_ADC rms_after_ADC noise_ADC (rms of the SIABs without primaries)", quadLines);
  printf("applyAllSignal: %d of %zu events written\n", nDone, want.size());
}
