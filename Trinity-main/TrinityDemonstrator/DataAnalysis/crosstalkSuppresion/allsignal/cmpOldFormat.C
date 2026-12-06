// =====================================================================================
//  cmpOldFormat.C  (2026-11-16, one-off check of the CorrectedData format change; run with ExACT, see logs/R10_cmp.txt)
//  OLD = Merged_fc_cr_ file (traces 0.001 PE, signal positive, CrosstalkFit trees; scripts/backup_20261116_PEformat/)
//  NEW = Merged_cr_ file (traces = crosstalk-corrected raw ADC) + its CrosstalkFit/<name>.txt
//  Same model, same input -> must agree:
//    1 every EVENT / SIAB / QUAD / PIXEL value of the text == the old CrosstalkFit tree (float precision; PIXEL rows = old role 0-2 pixels;
//      peak_before/after: old PE x f x g vs new ADC, after within the rounding of the stored trace)
//    2 every sample: new stored ADC == old trace turned back to ADC, x = pedestal_after_ADC(old) - old/1000 x f x g, within 0.5 ADC + the
//      old 0.0005 PE rounding (x f x g)
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include <TFile.h>
#include <TTree.h>
#include <fstream>
#include <sstream>
#include <map>

namespace co {
  struct Rows { std::map<std::string, std::map<std::string, int>> col; std::map<std::string, std::vector<std::vector<std::string>>> byKey; };
  std::vector<std::string> W(const std::string& l){ std::istringstream s(l); std::vector<std::string> w; std::string x; while(s >> x) w.push_back(x); return w; }
  bool Close(double a, double b, double rel = 3e-6, double abs_ = 1e-6){ if(std::isnan(a) || std::isnan(b)) return std::isnan(a) && std::isnan(b); return fabs(a - b) <= abs_ + rel*std::max(fabs(a), fabs(b)); }
}

void cmpOldFormat(const char* oldFile, const char* newFile, const char* textFile)
{
  using namespace co;
  Rows R; { std::ifstream in(textFile); std::string l;
    while(std::getline(in, l)){ if(l.rfind("# cols ", 0) == 0){ auto w = W(l.substr(7)); for(size_t i = 1; i < w.size(); i++) R.col[w[0]][w[i]] = i; continue; }
      if(l.empty() || l[0] == '#') continue; auto w = W(l); R.byKey[w[0] + " " + w[1] + " " + w[2]].push_back(w); } }
  auto V = [&](const std::string& type, const std::vector<std::string>& w, const std::string& c){ return atof(w[R.col[type][c]].c_str()); };
  TFile* fo = TFile::Open(oldFile); TFile* fn = TFile::Open(newFile);
  long nFail = 0;
  for(const char* tn : {"Test", "HLED", "BiFocal", "Forced"}){
    TTree* to = (TTree*)fo->Get(tn); TTree* tn_ = (TTree*)fn->Get(tn); TTree* tf = (TTree*)fo->Get(std::string(tn) == "Test" ? "CrosstalkFit" : (std::string("CrosstalkFit_") + tn).c_str());
    if(!to || !tn_ || !tf){ printf("FAIL %s: tree missing\n", tn); nFail++; continue; }
    if(tf->GetEntries() > 0 && !R.byKey.count(std::string("EVENT ") + tn + " 0")){ printf("SKIP %s: no rows in the text file (not corrected, CD_TREES)\n", tn); continue; }
    IEvent* eo = new IEvent(); IEvent* en = new IEvent(); to->SetBranchAddress("Events", &eo); tn_->SetBranchAddress("Events", &en);
    // old fit tree
    Int_t nPrim, nSat, nS, nQd, trigCell, trigSIAB, fb, brightest; Bool_t ok; Float_t bADC;
    Char_t role[256], order[256], fitStep[256]; Bool_t rd[256], nf[256], sat[256]; Short_t floorK[256], nOwn[256], nQ[256];
    Float_t A[256], Aerr[256], Aclip[256], t[256], cKA[256], sO[256], dO[256], sQ[256], dQ[256], pedR[256], pedA[256], noise[256], rawA[256], fl[256], gn[256], pkB[256], pkA[256];
    Int_t Ssiab[16], Squad[16], Sorder[16], SnP[16], Sbr[16], SnR[16], Sst[16], Sro[16]; Bool_t Strig[16], SKf[16], SKa[16], SdE[16], Sconv[16];
    Float_t SbADC[16], SK[16], SKe[16], Sd[16], Ssc[16], Ssh[16], Schi[16];
    Int_t Qq[4], QnS[4], QnR[4], Qro[4]; Bool_t Qap[4], Qfs[4], QdE[4], Qconv[4]; Float_t QK[4], QKe[4], Qd[4], Qsc[4], Qsh[4], Qchi[4];
    tf->SetBranchAddress("ok", &ok); tf->SetBranchAddress("n_primaries", &nPrim); tf->SetBranchAddress("n_saturated", &nSat); tf->SetBranchAddress("n_SIAB", &nS); tf->SetBranchAddress("n_quadrant", &nQd);
    tf->SetBranchAddress("trig_cell", &trigCell); tf->SetBranchAddress("trig_SIAB", &trigSIAB); tf->SetBranchAddress("trig_fallback", &fb); tf->SetBranchAddress("brightest", &brightest); tf->SetBranchAddress("brightest_ADC", &bADC);
    tf->SetBranchAddress("role", role); tf->SetBranchAddress("primary_order", order); tf->SetBranchAddress("fit_step", fitStep); tf->SetBranchAddress("readable", rd); tf->SetBranchAddress("not_flat", nf);
    tf->SetBranchAddress("saturated", sat); tf->SetBranchAddress("floor_kept", floorK); tf->SetBranchAddress("n_own_terms", nOwn); tf->SetBranchAddress("n_quadrant_terms", nQ);
    tf->SetBranchAddress("A_ADC", A); tf->SetBranchAddress("A_err_ADC", Aerr); tf->SetBranchAddress("A_clipped_ADC", Aclip); tf->SetBranchAddress("t_ns", t); tf->SetBranchAddress("corr_K_A", cKA);
    tf->SetBranchAddress("scale_own", sO); tf->SetBranchAddress("delay_own_ns", dO); tf->SetBranchAddress("scale_Q", sQ); tf->SetBranchAddress("delay_Q_ns", dQ);
    tf->SetBranchAddress("pedestal_raw_ADC", pedR); tf->SetBranchAddress("pedestal_after_ADC", pedA); tf->SetBranchAddress("noise_ADC", noise); tf->SetBranchAddress("raw_amplitude_ADC", rawA);
    tf->SetBranchAddress("flasher_factor", fl); tf->SetBranchAddress("gain_ADC_per_PE", gn); tf->SetBranchAddress("peak_before_PE", pkB); tf->SetBranchAddress("peak_after_PE", pkA);
    tf->SetBranchAddress("S_siab", Ssiab); tf->SetBranchAddress("S_quadrant", Squad); tf->SetBranchAddress("S_order", Sorder); tf->SetBranchAddress("S_n_primaries", SnP); tf->SetBranchAddress("S_brightest", Sbr);
    tf->SetBranchAddress("S_n_receivers", SnR); tf->SetBranchAddress("S_stages", Sst); tf->SetBranchAddress("S_rounds", Sro); tf->SetBranchAddress("S_trigger", Strig); tf->SetBranchAddress("S_K_fixed", SKf);
    tf->SetBranchAddress("S_K_applied", SKa); tf->SetBranchAddress("S_delta_at_grid_end", SdE); tf->SetBranchAddress("S_converged", Sconv); tf->SetBranchAddress("S_brightest_ADC", SbADC);
    tf->SetBranchAddress("S_K", SK); tf->SetBranchAddress("S_K_err", SKe); tf->SetBranchAddress("S_delta_ns", Sd); tf->SetBranchAddress("S_fit_scale", Ssc); tf->SetBranchAddress("S_fit_delay_ns", Ssh); tf->SetBranchAddress("S_chi2ndf", Schi);
    tf->SetBranchAddress("Q_quadrant", Qq); tf->SetBranchAddress("Q_n_SIAB", QnS); tf->SetBranchAddress("Q_n_receivers", QnR); tf->SetBranchAddress("Q_rounds", Qro); tf->SetBranchAddress("Q_applied", Qap);
    tf->SetBranchAddress("Q_KQ_from_source_SIABs", Qfs); tf->SetBranchAddress("Q_delta_at_grid_end", QdE); tf->SetBranchAddress("Q_converged", Qconv); tf->SetBranchAddress("Q_K", QK); tf->SetBranchAddress("Q_K_err", QKe);
    tf->SetBranchAddress("Q_delta_ns", Qd); tf->SetBranchAddress("Q_scale", Qsc); tf->SetBranchAddress("Q_delay_ns", Qsh); tf->SetBranchAddress("Q_chi2ndf", Qchi);
    long nEv = 0, badEv = 0, nPixRows = 0, badPix = 0, missingRows = 0, extraRows = 0, nS_ = 0, badS = 0, nQ_ = 0, badQ = 0, samples = 0, badSamples = 0; double maxDx = 0, maxPkA = 0; std::string first;
    auto bad = [&](long& counter, const std::string& what){ counter++; if(first.empty()) first = what; };
    for(Long64_t e = 0; e < tf->GetEntries(); e++){
      tf->GetEntry(e); to->GetEntry(e); tn_->GetEntry(e); nEv++;
      const std::string key = std::string(" ") + tn + " " + std::to_string(e);
      const auto& evs = R.byKey["EVENT" + key]; if(evs.size() != 1){ bad(badEv, Form("%s E%lld: %zu EVENT rows", tn, e, evs.size())); continue; }
      const auto& ev = evs[0];
      if(!(V("EVENT", ev, "ok") == ok && V("EVENT", ev, "n_primaries") == nPrim && V("EVENT", ev, "n_saturated") == nSat && V("EVENT", ev, "n_SIAB") == nS && V("EVENT", ev, "n_quadrant") == nQd
           && V("EVENT", ev, "trig_cell") == trigCell && V("EVENT", ev, "trig_SIAB") == trigSIAB && V("EVENT", ev, "trig_fallback") == fb && V("EVENT", ev, "brightest") == brightest && Close(V("EVENT", ev, "brightest_ADC"), bADC)))
        bad(badEv, Form("%s E%lld EVENT", tn, e));
      // SIAB / QUAD rows in order
      const auto& ss = R.byKey["SIAB" + key]; const auto& qs = R.byKey["QUAD" + key];
      if((int)ss.size() != nS) bad(badS, Form("%s E%lld: %zu SIAB rows, old %d", tn, e, ss.size(), nS));
      for(int k = 0; k < nS && k < (int)ss.size(); k++){ const auto& w = ss[k]; nS_++;
        const bool okS = V("SIAB", w, "siab") == Ssiab[k] && V("SIAB", w, "quadrant") == Squad[k] && V("SIAB", w, "order") == Sorder[k] && V("SIAB", w, "trigger") == Strig[k]
          && V("SIAB", w, "n_primaries") == SnP[k] && V("SIAB", w, "brightest") == Sbr[k] && Close(V("SIAB", w, "brightest_ADC"), SbADC[k]) && Close(V("SIAB", w, "K"), SK[k]) && Close(V("SIAB", w, "K_err"), SKe[k])
          && Close(V("SIAB", w, "delta_ns"), Sd[k]) && Close(V("SIAB", w, "fit_scale"), Ssc[k]) && Close(V("SIAB", w, "fit_delay_ns"), Ssh[k]) && Close(V("SIAB", w, "chi2ndf"), Schi[k])
          && V("SIAB", w, "n_receivers") == SnR[k] && V("SIAB", w, "K_fixed") == SKf[k] && V("SIAB", w, "K_applied") == SKa[k] && V("SIAB", w, "delta_at_grid_end") == SdE[k]
          && V("SIAB", w, "stages") == Sst[k] && V("SIAB", w, "rounds") == Sro[k] && V("SIAB", w, "converged") == Sconv[k];
        if(!okS) bad(badS, Form("%s E%lld SIAB %d", tn, e, Ssiab[k])); }
      if((int)qs.size() != nQd) bad(badQ, Form("%s E%lld: %zu QUAD rows, old %d", tn, e, qs.size(), nQd));
      for(int k = 0; k < nQd && k < (int)qs.size(); k++){ const auto& w = qs[k]; nQ_++;
        const bool okQ = V("QUAD", w, "quadrant") == Qq[k] && V("QUAD", w, "n_SIAB") == QnS[k] && Close(V("QUAD", w, "K"), QK[k]) && Close(V("QUAD", w, "K_err"), QKe[k]) && Close(V("QUAD", w, "delta_ns"), Qd[k])
          && Close(V("QUAD", w, "scale"), Qsc[k]) && Close(V("QUAD", w, "delay_ns"), Qsh[k]) && Close(V("QUAD", w, "chi2ndf"), Qchi[k]) && V("QUAD", w, "n_receivers") == QnR[k] && V("QUAD", w, "rounds") == Qro[k]
          && V("QUAD", w, "applied") == Qap[k] && V("QUAD", w, "KQ_from_source_SIABs") == Qfs[k] && V("QUAD", w, "delta_at_grid_end") == QdE[k] && V("QUAD", w, "converged") == Qconv[k];
        if(!okQ) bad(badQ, Form("%s E%lld QUAD %d", tn, e, Qq[k])); }
      // PIXEL rows: exactly the old role 0-2 pixels
      std::map<int, const std::vector<std::string>*> pix; for(const auto& w : R.byKey["PIXEL" + key]) pix[(int)V("PIXEL", w, "pixel")] = &w;
      const std::vector<std::vector<Int_t>> ro = eo->GetSignalValue(), rn = en->GetSignalValue();
      for(int c = 0; c < 256; c++){
        const bool inFit = role[c] >= 0 && role[c] <= 2; auto it = pix.find(c);
        if(inFit != (it != pix.end())){ if(inFit) bad(missingRows, Form("%s E%lld P%d no PIXEL row", tn, e, c)); else bad(extraRows, Form("%s E%lld P%d extra PIXEL row", tn, e, c)); }
        const double fg = (double)fl[c]*(double)gn[c];
        if(it != pix.end()){ const auto& w = *it->second; nPixRows++;
          const bool okP = V("PIXEL", w, "role") == role[c] && V("PIXEL", w, "primary_order") == order[c] && V("PIXEL", w, "fit_step") == fitStep[c] && V("PIXEL", w, "readable") == rd[c]
            && V("PIXEL", w, "not_flat") == nf[c] && V("PIXEL", w, "saturated") == sat[c] && V("PIXEL", w, "floor_kept") == floorK[c] && V("PIXEL", w, "n_own_terms") == nOwn[c] && V("PIXEL", w, "n_quadrant_terms") == nQ[c]
            && Close(V("PIXEL", w, "A_ADC"), A[c]) && Close(V("PIXEL", w, "A_err_ADC"), Aerr[c]) && Close(V("PIXEL", w, "A_clipped_ADC"), Aclip[c]) && Close(V("PIXEL", w, "t_ns"), t[c]) && Close(V("PIXEL", w, "corr_K_A"), cKA[c])
            && Close(V("PIXEL", w, "scale_own"), sO[c]) && Close(V("PIXEL", w, "delay_own_ns"), dO[c]) && Close(V("PIXEL", w, "scale_Q"), sQ[c]) && Close(V("PIXEL", w, "delay_Q_ns"), dQ[c])
            && Close(V("PIXEL", w, "pedestal_raw_ADC"), pedR[c]) && Close(V("PIXEL", w, "noise_ADC"), noise[c]) && Close(V("PIXEL", w, "raw_amplitude_ADC"), rawA[c])
            && Close(V("PIXEL", w, "flasher_factor"), fl[c]) && Close(V("PIXEL", w, "gain_ADC_per_PE"), gn[c]) && Close(V("PIXEL", w, "peak_before_ADC"), pkB[c]*fg, 1e-5, 1e-3)
            && fabs(V("PIXEL", w, "pedestal_after_ADC") - pedA[c]) <= 0.5 && fabs(V("PIXEL", w, "peak_after_ADC") - pkA[c]*fg) <= 1.0 + 0.0005*fg;
          if(std::isfinite(pkA[c])) maxPkA = std::max(maxPkA, fabs(V("PIXEL", w, "peak_after_ADC") - pkA[c]*fg));
          if(!okP) bad(badPix, Form("%s E%lld P%d PIXEL values", tn, e, c)); }
        // traces
        if(c < (int)ro.size() && c < (int)rn.size()) for(size_t n = 0; n < ro[c].size() && n < rn[c].size(); n++){ samples++;
          const double x = pedA[c] - ro[c][n]/1000.0*fg, d = fabs(rn[c][n] - x); maxDx = std::max(maxDx, d);
          if(d > 0.5 + 0.0005*fg + 1e-3){ bad(badSamples, Form("%s E%lld P%d n%zu: new %d, old -> ADC %.3f", tn, e, c, n, rn[c][n], x)); } } }
    }
    printf("%s %s: %ld entries; EVENT %ld differ; SIAB %ld (%ld differ); QUAD %ld (%ld differ); PIXEL rows %ld (%ld differ, %ld missing, %ld extra; max |peak_after| %.3f ADC); "
           "samples %ld, new vs old-turned-to-ADC max |diff| %.4f ADC, %ld above 0.5 + rounding%s\n",
           (badEv || badS || badQ || badPix || missingRows || extraRows || badSamples) ? "FAIL" : "PASS", tn, nEv, badEv, nS_, badS, nQ_, badQ, nPixRows, badPix, missingRows, extraRows, maxPkA,
           samples, maxDx, badSamples, first.empty() ? "" : (" (first: " + first + ")").c_str());
    nFail += badEv || badS || badQ || badPix || missingRows || extraRows || badSamples;
    to->ResetBranchAddresses(); tn_->ResetBranchAddresses(); tf->ResetBranchAddresses();
  }
  printf("RESULT: %s\n", nFail ? Form("%ld FAILED", nFail) : "ALL PASS");
}
