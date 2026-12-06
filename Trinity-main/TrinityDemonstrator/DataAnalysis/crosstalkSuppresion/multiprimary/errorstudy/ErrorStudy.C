// =====================================================================================
//  errorstudy/ErrorStudy.C  (Opus, 2026-11-10 00:0x; plan ~/.claude/plans/shimmying-beaming-squirrel.md step 5, error study)
//
//  What does KEEPING a crosstalk-only secondary as a source cost?  Your rule (2026-11-09, DECISIONS 54): every source FindSources
//  finds is kept (pages_v4 = THE result). The comparison run dropped them (MP_ITERDROP=1, pages_v3_iter; never a result). Both
//  were re-run with errorstudy/dumpNsource.C (= the step-4 code + a dump of every receiver's corrected trace), whose result files
//  equal pages_v4 / pages_v3_iter (run_dump.sh + check_dump.sh). Events = those where the dropping run removed >= 1 secondary.
//  Per event, all in ADC (kept = rerun_v4, dropped = rerun_iter; Delta = kept - dropped):
//    primary: Delta A (unsaturated; A = joint-fit amplitude), Delta t (t0, or t_half if saturated), Delta of its corrected peak
//      (largest corrected signal in samples 230-250 = peak_after_ADC of summary.txt), max|Delta y| and rms Delta y of its corrected
//      trace over -50..+700 ns after t_ref of the kept run;
//    the same for every secondary kept in both runs, and for the removed secondaries (a source in the kept run, a SIAB pixel without
//      a source in the dropped one);
//    Delta K (SIAB), Delta K_Q (quadrant), Delta rho: mean rms after over -50..+700 ns of the SIAB pixels that are without a source
//      in BOTH runs, and of the 48 quadrant pixels (the same set in both).
//  Each is compared with sigma_p = the pixel's noise-profile rms (noise/noise_table.txt col 4; for a mean over pixels, the mean
//  sigma_p of those pixels). Your criterion (2026-11-09): corrected peaks kept vs dropped differ < 10 %; reported for 3 pixel sets.
//  Inputs: errorstudy/rerun_v4/, errorstudy/rerun_iter/ (summary.txt + dump_*.root), noise/noise_table.txt.
//  Outputs (errorstudy/): error_events.txt, error_pixels.txt, error_summary.txt, ErrorStudy.pdf, numbers_error.tex.
//  Run: errorstudy/run_errorstudy.sh
// =====================================================================================
#include <TFile.h>
#include <TTree.h>
#include <TChain.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TGraph.h>
#include <TLine.h>
#include <TLatex.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TString.h>
#include <TAxis.h>
#include <TBox.h>
#include <TDatime.h>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <set>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace es {
  const int kDump0 = 200, kDumpN = 200;                                 // dumpNsource.C
  const double kResFirst = -50, kResLast = 700, kSecADC = 20*24.1;      // applytemplatesNsource.C kResFirst/kResLast; 482 ADC raw rule
  std::vector<std::string> Split(const std::string& l){ std::istringstream ss(l); std::vector<std::string> w; std::string x; while(ss >> x) w.push_back(x); return w; }
  double D(const std::string& s){ return (s == "nan" || s == "-nan") ? NAN : atof(s.c_str()); }
  struct Src { std::string role; int pix = -1, sat = 0; double raw = NAN, after = NAN, A = NAN, t = NAN; };
  struct Pix { std::string cls; int corr = 0; double scale = NAN, rmsB = NAN, rmsA = NAN, pkB = NAN, pkA = NAN, noise = NAN; };
  struct Ev { int N = 0, dS = 0, dQ = 0, conv = 0; double K = NAN, KQ = NAN, tref = NAN, sB = NAN, sA = NAN, qB = NAN, qA = NAN; std::vector<Src> src; std::map<int, Pix> pix; bool ok = false; };
  bool ReadSummary(const std::string& f, Ev& e){ std::ifstream in(f); if(!in) return false; std::string l; bool perPix = false;
    while(std::getline(in, l)){
      if(l.rfind("# applytemplatesNsource.C", 0) == 0){ const size_t p = l.find(". N "); if(p != std::string::npos) e.N = atoi(l.c_str() + p + 4);
        const size_t k = l.find(", K "); if(k != std::string::npos) e.K = D(Split(l.substr(k + 4))[0]); e.conv = l.find("NOT converged") == std::string::npos; continue; }
      if(l.rfind("# rms -50..+700 ns after", 0) == 0){ double tr, a, b, c, d, g, h; if(sscanf(l.c_str(), "# rms -50..+700 ns after %lf ns: non-source SIAB %lf -> %lf ADC (noise %lf); quadrant %lf -> %lf ADC (noise %lf)", &tr, &a, &b, &c, &d, &g, &h) == 7){ e.tref = tr; e.sB = a; e.sA = b; e.qB = d; e.qA = g; } continue; }
      if(l.rfind("# APPLIED (MP_QUADK 1): quadrant K", 0) == 0 || l.rfind("# DIAGNOSTIC, not applied: quadrant K", 0) == 0){ e.KQ = D(Split(l)[6]); continue; }   // M = 1: K_Q only logged   // "# APPLIED (MP_QUADK 1): quadrant K <value>": word 6
      if(l.rfind("# SHIFT/K_Q", 0) == 0){ size_t p = l.find("delta_S "); if(p != std::string::npos) e.dS = atoi(l.c_str() + p + 8); p = l.find("delta_Q "); if(p != std::string::npos) e.dQ = atoi(l.c_str() + p + 8); continue; }
      if(l.rfind("# per pixel:", 0) == 0){ perPix = true; continue; }
      if(l.empty() || l[0] == '#') continue;
      std::vector<std::string> w = Split(l);
      if(!perPix && (w[0] == "primary" || w[0] == "secondary")){ Src s; s.role = w[0]; s.pix = atoi(w[1].c_str()); s.sat = atoi(w[2].c_str()); s.raw = D(w[3]); s.after = D(w[4]); s.A = D(w[5]); s.t = D(w[6]); e.src.push_back(s); continue; }
      if(perPix && w.size() >= 9){ Pix p; p.cls = w[1]; p.corr = atoi(w[2].c_str()); p.scale = D(w[3]); p.rmsB = D(w[4]); p.rmsA = D(w[5]); p.pkB = D(w[6]); p.pkA = D(w[7]); p.noise = D(w[8]); e.pix[atoi(w[0].c_str())] = p; } }
    e.ok = e.N > 0 && !e.src.empty(); return e.ok; }
  // all events of a run: label -> summary (folder primaryM/event_<label>)
  std::map<std::string, Ev> ReadRun(const std::string& dir){ std::map<std::string, Ev> m;
    for(int M = 1; M <= 6; M++){ void* d = gSystem->OpenDirectory(Form("%s/primary%d", dir.c_str(), M)); if(!d) continue; const char* e;
      while((e = gSystem->GetDirEntry(d))){ std::string n = e; if(n.rfind("event_", 0) != 0) continue; Ev v; if(ReadSummary(Form("%s/primary%d/%s/summary.txt", dir.c_str(), M, n.c_str()), v)) m[n.substr(6)] = v; }
      gSystem->FreeDirectory(d); }
    return m; }
  double Median(std::vector<double> v){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end()); if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const size_t n = v.size(); return n % 2 ? v[n/2] : 0.5*(v[n/2-1] + v[n/2]); }
  double Quant(std::vector<double> v, double q){ v.erase(std::remove_if(v.begin(), v.end(), [](double x){ return !std::isfinite(x); }), v.end()); if(v.empty()) return NAN; std::sort(v.begin(), v.end()); const double pos = q*(v.size() - 1); const size_t i = (size_t)pos; const double f = pos - i; return i + 1 < v.size() ? v[i]*(1 - f) + v[i+1]*f : v[i]; }
  double Max(const std::vector<double>& v){ double m = -1e300; for(double x : v) if(std::isfinite(x)) m = std::max(m, x); return m; }
  std::string Esc(std::string s){ std::string o; for(char c : s){ if(c == '_') o += "\\_"; else o += c; } return o; }
  void Txt(double x, double y, const char* s, double size = 0.035, int col = kBlack, int align = 11){ TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(col); t->SetTextFont(42); t->SetTextAlign(align); t->SetBit(kCanDelete); t->Draw(); }
}

// one source pixel kept in both runs (or a removed secondary): the numbers of the comparison
struct PRow { std::string label, role; int pix, sat, removed, mD; double pkK, pkD, A_K, A_D, t_K, t_D, sig, tmax, trms, rawK, afterK; };

void ErrorStudy(const char* kept = "errorstudy/rerun_v4", const char* dropped = "errorstudy/rerun_iter", const char* noiseTable = "noise/noise_table.txt", const char* out = "errorstudy")
{
  using namespace es;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPaperSize(28.0, 18.5);   // default LineScalePS: 0.6 drew some histogram steps as thin black lines in the PDF (seen 2026-11-10; the PNG was right)
    // ROOT draws the canvas from one corner on a page a little smaller than the paper; 28 x 18.5 cm holds it (as ~/trypeakprediction/PlotPeakPrediction.C)
  // noise profiles: sigma_p per pixel
  std::vector<double> sigp(256, NAN); { std::ifstream in(noiseTable); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto w = Split(l); if(w.size() >= 4) sigp[atoi(w[0].c_str())] = D(w[3]); } }
  int nsp = 0; for(double s : sigp) nsp += std::isfinite(s); printf("noise table: sigma_p for %d pixels\n", nsp);
  std::map<std::string, Ev> EK = ReadRun(kept), ED = ReadRun(dropped);
  printf("summaries: kept %zu, dropped %zu\n", EK.size(), ED.size());
  std::set<std::string> changed; long nBoth = 0; for(auto& kv : EK){ auto it = ED.find(kv.first); if(it == ED.end()) continue; nBoth++; if(it->second.N != kv.second.N) changed.insert(kv.first); }
  printf("events in both %ld, with >= 1 secondary removed %zu\n", nBoth, changed.size());

  // corrected traces from the dumps (all events: the unchanged ones must agree exactly)
  std::map<std::string, std::map<int, std::vector<float>>> YK, YD; long nSameUnch = 0, nDiffUnch = 0; double maxDiffUnch = 0;
  for(int run = 0; run < 2; run++){ TChain ch("tr"); ch.Add(Form("%s/dump__chunk_*.root", run ? dropped : kept));
    char lab[64]; Int_t pix; Float_t yA[kDumpN]; ch.SetBranchAddress("label", lab); ch.SetBranchAddress("pix", &pix); ch.SetBranchAddress("yA", yA);
    auto& Y = run ? YD : YK; const Long64_t n = ch.GetEntries(); printf("dump %s: %lld entries\n", run ? "dropped" : "kept", n);
    for(Long64_t k = 0; k < n; k++){ ch.GetEntry(k); Y[lab][pix] = std::vector<float>(yA, yA + kDumpN); } }
  for(auto& kv : YK){ if(changed.count(kv.first)) continue; auto it = YD.find(kv.first); if(it == YD.end()) continue;
    for(auto& pv : kv.second){ auto jt = it->second.find(pv.first); if(jt == it->second.end()) continue; double m = 0; for(int j = 0; j < kDumpN; j++) m = std::max(m, (double)fabs(pv.second[j] - jt->second[j]));
      if(m == 0) nSameUnch++; else { nDiffUnch++; maxDiffUnch = std::max(maxDiffUnch, m); } } }
  printf("unchanged events: %ld pixel traces identical, %ld differ (max %.3g ADC)\n", nSameUnch, nDiffUnch, maxDiffUnch);

  auto trDelta = [&](const std::string& lab, int p, double tref, double& mx, double& rm){ mx = rm = NAN; auto a = YK.find(lab), b = YD.find(lab); if(a == YK.end() || b == YD.end()) return;
    auto x = a->second.find(p), y = b->second.find(p); if(x == a->second.end() || y == b->second.end()) return; double s = 0, m = 0; int k = 0;
    for(int j = 0; j < kDumpN; j++){ const double u = 10.0*(kDump0 + j) - tref; if(u < kResFirst || u > kResLast) continue; const double d = x->second[j] - y->second[j]; s += d*d; m = std::max(m, fabs(d)); k++; }
    if(k){ mx = m; rm = sqrt(s/k); } };

  // ---- per event and per pixel ----
  std::vector<PRow> rows; FILE* fe = fopen(Form("%s/error_events.txt", out), "w");
  fprintf(fe, "# ErrorStudy.C %s: events where the dropping run (%s) removed >= 1 secondary; kept = %s (pages_v4). Delta = kept - dropped. ADC.\n", TDatime().AsSQLString(), dropped, kept);
  fprintf(fe, "# label M_kept M_dropped removed_pixels prim_pix prim_sat dA_prim dt_prim_ns dpeak_prim rel_dpeak_prim trace_max_prim trace_rms_prim sigma_p_prim K_kept K_dropped dK KQ_kept KQ_dropped dKQ dS_kept dS_dropped dQ_kept dQ_dropped rho_SIAB_common_kept rho_SIAB_common_dropped drho_SIAB sigma_p_SIAB n_SIAB_common rho_quad_kept rho_quad_dropped drho_quad sigma_p_quad n_quad n_xo_removed\n");
  std::vector<double> dK, dKQ, dRS, dRSn, dRQ, dRQn; int nKchange = 0, nDSchange = 0, nDQchange = 0, nRemTot = 0, nRemXO = 0; std::map<int, int> nRemHist; std::map<std::pair<int,int>, int> MM;
  for(const std::string& lab : changed){ const Ev& a = EK[lab]; const Ev& b = ED[lab];
    std::map<int, int> roleB; for(size_t i = 0; i < b.src.size(); i++) roleB[b.src[i].pix] = i;
    std::string rem; int nxo = 0; MM[{a.N, b.N}]++;
    for(size_t i = 0; i < a.src.size(); i++){ const Src& s = a.src[i]; const bool inB = roleB.count(s.pix); const Pix& pa = a.pix.at(s.pix);
      PRow r; r.label = lab; r.role = s.role; r.pix = s.pix; r.sat = s.sat; r.removed = !inB; r.mD = b.N; r.pkK = pa.pkA; r.sig = sigp[s.pix]; r.rawK = s.raw; r.afterK = s.after; r.A_K = s.A; r.t_K = s.t;
      auto pbIt = b.pix.find(s.pix); r.pkD = pbIt != b.pix.end() ? pbIt->second.pkA : NAN;
      if(inB){ const Src& t = b.src[roleB[s.pix]]; r.A_D = t.A; r.t_D = t.t; } else { r.A_D = NAN; r.t_D = NAN; rem += Form("%sP%d", rem.empty() ? "" : ",", s.pix); nRemTot++; if(s.after < kSecADC){ nxo++; nRemXO++; } }
      trDelta(lab, s.pix, a.tref, r.tmax, r.trms); rows.push_back(r); }
    nRemHist[a.N - b.N]++;
    // SIAB pixels without a source in both runs, quadrant pixels
    double sk = 0, sd = 0, ss = 0; int ns = 0; double qk = 0, qd = 0, qs = 0; int nq = 0;
    for(auto& pv : a.pix){ auto jt = b.pix.find(pv.first); if(jt == b.pix.end() || !pv.second.corr || !jt->second.corr || !std::isfinite(pv.second.rmsA)) continue;
      if(pv.second.cls == "SIAB" && jt->second.cls == "SIAB"){ sk += pv.second.rmsA; sd += jt->second.rmsA; ss += sigp[pv.first]; ns++; }
      if(pv.second.cls == "quadrant" && jt->second.cls == "quadrant"){ qk += pv.second.rmsA; qd += jt->second.rmsA; qs += sigp[pv.first]; nq++; } }
    const double rsk = ns ? sk/ns : NAN, rsd = ns ? sd/ns : NAN, rss = ns ? ss/ns : NAN, rqk = nq ? qk/nq : NAN, rqd = nq ? qd/nq : NAN, rqs = nq ? qs/nq : NAN;
    dK.push_back(a.K - b.K); dKQ.push_back(a.KQ - b.KQ); dRS.push_back(rsk - rsd); dRSn.push_back((rsk - rsd)/rss); dRQ.push_back(rqk - rqd); dRQn.push_back((rqk - rqd)/rqs);
    nKchange += fabs(a.K - b.K) > 0.001; nDSchange += a.dS != b.dS; nDQchange += a.dQ != b.dQ;
    const PRow& P = rows[rows.size() - a.src.size()];
    fprintf(fe, "%s %d %d %s %d %d %.3f %.3f %.3f %.5f %.3f %.3f %.3f %.4f %.4f %.4f %.4f %.4f %.4f %d %d %d %d %.3f %.3f %.3f %.3f %d %.3f %.3f %.3f %.3f %d %d\n", lab.c_str(), a.N, b.N, rem.c_str(), P.pix, P.sat,
            P.A_K - P.A_D, P.t_K - P.t_D, P.pkK - P.pkD, fabs(P.pkK - P.pkD)/P.pkD, P.tmax, P.trms, P.sig, a.K, b.K, a.K - b.K, a.KQ, b.KQ, a.KQ - b.KQ, a.dS, b.dS, a.dQ, b.dQ,
            rsk, rsd, rsk - rsd, rss, ns, rqk, rqd, rqk - rqd, rqs, nq, nxo); }
  fclose(fe);
  FILE* fp = fopen(Form("%s/error_pixels.txt", out), "w");
  fprintf(fp, "# ErrorStudy.C: one row per source pixel of the kept run (pages_v4) in the %zu events with >= 1 secondary removed. removed = 1: a SIAB pixel without a source in the dropped run. ADC.\n", changed.size());
  fprintf(fp, "# label role pixel saturated removed raw_ADC after_others_crosstalk_ADC peak_kept peak_dropped dpeak rel_dpeak A_kept A_dropped t_kept t_dropped trace_max_dy trace_rms_dy sigma_p\n");
  for(auto& r : rows) fprintf(fp, "%s %s %d %d %d %.2f %.2f %.3f %.3f %.3f %.5f %.3f %.3f %.3f %.3f %.3f %.3f %.3f\n", r.label.c_str(), r.role.c_str(), r.pix, r.sat, r.removed, r.rawK, r.afterK, r.pkK, r.pkD, r.pkK - r.pkD, fabs(r.pkK - r.pkD)/r.pkD, r.A_K, r.A_D, r.t_K, r.t_D, r.tmax, r.trms, r.sig);
  fclose(fp);

  // ---- groups and the 10 % criterion ----
  struct G { std::string name, tex; std::vector<const PRow*> r; };
  std::vector<G> g = {{"primary, unsaturated", "primary, unsaturated", {}}, {"primary, saturated", "primary, saturated", {}}, {"primary, all", "primaries (all)", {}},
                      {"kept secondary, all", "kept secondaries, all", {}}, {"kept secondary, peak_dropped >= 482", "kept secondaries, peak $\\ge 482\\ADC$", {}},
                      {"kept secondary, peak_dropped >= 1000", "kept secondaries, peak $\\ge 1000\\ADC$", {}}, {"kept secondary, peak_dropped >= 2000", "kept secondaries, peak $\\ge 2000\\ADC$", {}},
                      {"all kept sources", "all kept sources", {}}, {"all kept sources, peak_dropped >= 482", "all kept sources, peak $\\ge 482\\ADC$", {}},
                      {"removed secondary (source vs SIAB pixel)", "removed secondaries", {}},
                      {"primary, dropping run ends at M = 1", "primaries, dropped to $M = 1$", {}}, {"primary, dropping run ends at M >= 2", "primaries, dropped to $M \\ge 2$", {}}};
  for(auto& r : rows){ if(r.removed){ g[9].r.push_back(&r); continue; }
    if(r.role == "primary"){ g[r.sat ? 1 : 0].r.push_back(&r); g[2].r.push_back(&r); g[r.mD == 1 ? 10 : 11].r.push_back(&r); }
    else { if(r.sat) continue; g[3].r.push_back(&r); if(r.pkD >= 482) g[4].r.push_back(&r); if(r.pkD >= 1000) g[5].r.push_back(&r); if(r.pkD >= 2000) g[6].r.push_back(&r); }
    g[7].r.push_back(&r); if(r.pkD >= 482) g[8].r.push_back(&r); }
  long nSecSat = 0; for(auto& r : rows) if(!r.removed && r.role == "secondary" && r.sat) nSecSat++;
  FILE* fs = fopen(Form("%s/error_summary.txt", out), "w"); FILE* ft = fopen(Form("%s/numbers_error.tex", out), "w"); FILE* fT = fopen(Form("%s/tab_error.tex", out), "w");
  fprintf(fs, "# ErrorStudy.C %s. kept = %s (pages_v4, no dropping = the result), dropped = %s (MP_ITERDROP=1, error-study comparison only).\n", TDatime().AsSQLString(), kept, dropped);
  fprintf(fs, "# events in both runs %ld; with >= 1 secondary removed %zu; removed secondaries %d (crosstalk-only by the 482 ADC rule in the kept run: %d); saturated kept secondaries (no peak comparison) %ld\n", nBoth, changed.size(), nRemTot, nRemXO, nSecSat);
  fprintf(fs, "# check: unchanged events, corrected traces of every receiver pixel: %ld identical, %ld differ (max %.3g ADC)\n", nSameUnch, nDiffUnch, maxDiffUnch);
  fprintf(fs, "# rel = |peak_kept - peak_dropped| / peak_dropped (corrected peak, samples 230-250). |d|/sigma_p = |peak_kept - peak_dropped| / the pixel's noise-profile rms.\n");
  fprintf(fs, "# group | n | rel median 95%% max | n rel > 5%% | n rel > 10%% | |dpeak| ADC median max | |dpeak|/sigma_p median max | n > 1 sigma_p | n > 3 sigma_p | trace max|dy|/sigma_p median max | trace rms dy/sigma_p median max\n");
  fprintf(ft, "%% Written by errorstudy/ErrorStudy.C -- do not edit.\n");
  fprintf(fT, "%% Written by errorstudy/ErrorStudy.C -- do not edit. From errorstudy/error_pixels.txt.\n\\begin{tabular}{l r r r r r r r}\n\\toprule\n");
  fprintf(fT, "pixels & $n$ & \\multicolumn{3}{c}{relative peak difference} & \\multicolumn{2}{c}{$|\\Delta|/\\sigma_p$} & trace $\\max|\\Delta y|/\\sigma_p$ \\\\\n & & median & max & $>10\\%%$ & median & $>3$ & median (max) \\\\\n\\midrule\n");
  const char* W[12] = {"PrimU", "PrimS", "Prim", "Sec", "SecF", "SecK", "SecT", "All", "AllF", "Rem", "PrimOne", "PrimTwo"};
  for(size_t k = 0; k < g.size(); k++){ std::vector<double> rel, ad, adn, tm, trm; long o5 = 0, o10 = 0, s1 = 0, s3 = 0;
    for(auto* r : g[k].r){ const double re = fabs(r->pkK - r->pkD)/fabs(r->pkD), d = fabs(r->pkK - r->pkD); rel.push_back(re); ad.push_back(d); adn.push_back(d/r->sig); tm.push_back(r->tmax/r->sig); trm.push_back(r->trms/r->sig);
      o5 += re > 0.05; o10 += re > 0.10; s1 += d/r->sig > 1; s3 += d/r->sig > 3; }
    const long n = g[k].r.size();
    fprintf(fs, "%-44s | %4ld | %.4f %.4f %.4f | %ld | %ld | %.1f %.1f | %.2f %.2f | %ld | %ld | %.2f %.2f | %.2f %.2f\n", g[k].name.c_str(), n, Median(rel), Quant(rel, 0.95), Max(rel), o5, o10, Median(ad), Max(ad), Median(adn), Max(adn), s1, s3, Median(tm), Max(tm), Median(trm), Max(trm));
    const std::string w = W[k];
    fprintf(ft, "\\def\\Er%sN{%ld}\\def\\Er%sRelMed{%.1f}\\def\\Er%sRelMax{%.1f}\\def\\Er%sOverTen{%ld}\\def\\Er%sOverFive{%ld}\\def\\Er%sAbsMax{%.0f}\\def\\Er%sSigMed{%.2f}\\def\\Er%sSigMax{%.1f}\\def\\Er%sOverThreeSig{%ld}\\def\\Er%sOverOneSig{%ld}\\def\\Er%sTrMed{%.2f}\\def\\Er%sTrMax{%.1f}\n",
            w.c_str(), n, w.c_str(), 100*Median(rel), w.c_str(), 100*Max(rel), w.c_str(), o10, w.c_str(), o5, w.c_str(), Max(ad), w.c_str(), Median(adn), w.c_str(), Max(adn), w.c_str(), s3, w.c_str(), s1, w.c_str(), Median(tm), w.c_str(), Max(tm));
    if(k == 2 || k >= 9) continue;   // "primaries (all)" = the two rows above; the removed ones change role, no criterion
    fprintf(fT, "%s & %ld & %.2f\\%% & %.1f\\%% & %ld & %.2f & %ld & %.2f (%.1f) \\\\\n", g[k].tex.c_str(), n, 100*Median(rel), 100*Max(rel), o10, Median(adn), s3, Median(tm), Max(tm));
    if(k == 1 || k == 6) fprintf(fT, "\\midrule\n"); }
  fprintf(fT, "\\bottomrule\n\\end{tabular}\n"); fclose(fT);
  // primaries: Delta A / A (unsaturated)
  { std::vector<double> rA; for(auto* r : g[0].r) rA.push_back(fabs(r->A_K - r->A_D)/r->A_D); fprintf(fs, "primary unsaturated |dA|/A: median %.5f, 95%% %.5f, max %.5f\n", Median(rA), Quant(rA, 0.95), Max(rA));
    fprintf(ft, "\\def\\ErPrimDAMed{%.2f}\\def\\ErPrimDAMax{%.1f}\n", 100*Median(rA), 100*Max(rA));
    std::vector<double> dt; for(auto* r : g[2].r) dt.push_back(fabs(r->t_K - r->t_D)); fprintf(fs, "primary |dt| (t0 or t_half) ns: median %.3f, max %.3f\n", Median(dt), Max(dt)); fprintf(ft, "\\def\\ErPrimDtMed{%.2f}\\def\\ErPrimDtMax{%.1f}\n", Median(dt), Max(dt)); }
  auto stat = [&](const char* nm, const char* tw, const std::vector<double>& v, int p){ std::vector<double> a; for(double x : v) a.push_back(fabs(x)); fprintf(fs, "%s: median %.*f, |.| median %.*f, 95%% %.*f, max %.*f\n", nm, p, Median(v), p, Median(a), p, Quant(a, 0.95), p, Max(a));
    fprintf(ft, "\\def\\Er%sMed{%.*f}\\def\\Er%sAbsMed{%.*f}\\def\\Er%sAbsNF{%.*f}\\def\\Er%sAbsMax{%.*f}\n", tw, p, Median(v), tw, p, Median(a), tw, p, Quant(a, 0.95), tw, p, Max(a)); };
  stat("dK (SIAB, kept - dropped)", "DK", dK, 4); stat("dK_Q (quadrant)", "DKQ", dKQ, 4); stat("drho SIAB common pixels ADC", "DRS", dRS, 2); stat("drho SIAB / sigma_p", "DRSn", dRSn, 3);
  stat("drho quadrant ADC", "DRQ", dRQ, 2); stat("drho quadrant / sigma_p", "DRQn", dRQn, 3);
  { long nRSpos = 0, nRQpos = 0; for(double x : dRS) nRSpos += x > 0; for(double x : dRQ) nRQpos += x > 0; fprintf(fs, "events with rho_SIAB kept > dropped: %ld of %zu; quadrant: %ld\n", nRSpos, dRS.size(), nRQpos);
    fprintf(ft, "\\def\\ErRSpos{%ld}\\def\\ErRQpos{%ld}\n", nRSpos, nRQpos); }
  fprintf(fs, "events with |dK| > 0.001: %d; delta_S differs: %d; delta_Q differs: %d\n", nKchange, nDSchange, nDQchange);
  fprintf(fs, "removed per event:"); for(auto& kv : nRemHist) fprintf(fs, " %d: %d", kv.first, kv.second); fprintf(fs, "\nM kept -> M dropped:"); for(auto& kv : MM) fprintf(fs, " %d->%d %d", kv.first.first, kv.first.second, kv.second); fprintf(fs, "\n");
  fprintf(ft, "\\def\\ErEvBoth{%ld}\\def\\ErEvChanged{%zu}\\def\\ErRemTot{%d}\\def\\ErRemXO{%d}\\def\\ErSecSat{%ld}\\def\\ErUnchSame{%ld}\\def\\ErUnchDiff{%ld}\\def\\ErKchange{%d}\\def\\ErDSchange{%d}\\def\\ErDQchange{%d}\n",
          nBoth, changed.size(), nRemTot, nRemXO, nSecSat, nSameUnch, nDiffUnch, nKchange, nDSchange, nDQchange);
  // the worst cases
  auto worst = [&](int k, int n){ std::vector<const PRow*> v = g[k].r; std::sort(v.begin(), v.end(), [](const PRow* a, const PRow* b){ return fabs(a->pkK - a->pkD)/fabs(a->pkD) > fabs(b->pkK - b->pkD)/fabs(b->pkD); }); if((int)v.size() > n) v.resize(n); return v; };
  fprintf(fs, "# largest rel per group (rel, peak_kept, peak_dropped, |d|/sigma_p, label_pixel):\n");
  for(int k : {0, 1, 4, 3}) for(auto* r : worst(k, 3)) fprintf(fs, "  %-36s %.4f %.1f %.1f %.2f %s_%d\n", g[k].name.c_str(), fabs(r->pkK - r->pkD)/r->pkD, r->pkK, r->pkD, fabs(r->pkK - r->pkD)/r->sig, r->label.c_str(), r->pix);
  { auto w = worst(2, 1); if(!w.empty()) fprintf(ft, "\\def\\ErPrimWorst{%s}\\def\\ErPrimWorstPix{%d}\\def\\ErPrimWorstKept{%.0f}\\def\\ErPrimWorstDropped{%.0f}\n", Esc(w[0]->label).c_str(), w[0]->pix, w[0]->pkK, w[0]->pkD);
    auto s = worst(4, 1); if(!s.empty()) fprintf(ft, "\\def\\ErSecWorst{%s}\\def\\ErSecWorstPix{%d}\\def\\ErSecWorstKept{%.0f}\\def\\ErSecWorstDropped{%.0f}\n", Esc(s[0]->label).c_str(), s[0]->pix, s[0]->pkK, s[0]->pkD); }
  fclose(fs); fclose(ft);

  // ---- pages ----
  const TString pdf = Form("%s/ErrorStudy.pdf", out);
  const int cPU = kAzure+2, cPS = kBlue+3, cS = kOrange+7, cSF = kRed+1, cR = kGray+2;
  TCanvas c("c", "", 1600, 1000); c.Print(pdf + "[");
  auto header = [&](const char* t1, const char* t2){ c.cd(); TPad* h = new TPad("h", "", 0, 0.90, 1, 1); h->SetBit(kCanDelete); h->Draw(); h->cd(); Txt(0.01, 0.55, t1, 0.30); Txt(0.01, 0.12, t2, 0.21, kGray+3); c.cd(); };
  auto body = [&](double x0 = 0, double x1 = 1){ c.cd(); TPad* p = new TPad(Form("b%.2f", x0), "", x0, 0, x1, 0.90); p->SetBit(kCanDelete); p->SetMargin(0.10, 0.03, 0.12, 0.04); p->Draw(); p->cd(); return p; };
  // page 1: relative peak difference
  { c.Clear(); header("#bf{1. Corrected peaks: secondaries kept (pages_v4 = the result) vs removed (MP_ITERDROP=1 = comparison only)}",
           Form("%zu events with #geq 1 secondary removed. rel = |peak_{kept} #minus peak_{dropped}| / peak_{dropped}; peak = largest corrected signal in samples 230-250. Dashed: 5 %%, 10 %% (your criterion).", changed.size()));
    TPad* p = body(0, 0.80); p->SetLogx(); p->SetLogy(); const int nb = 60; double lo = 1e-6, hi = 2; std::vector<double> e(nb + 1); for(int i = 0; i <= nb; i++) e[i] = lo*pow(hi/lo, double(i)/nb);
    std::vector<int> ks = {0, 1, 3, 4}; std::vector<int> col = {cPU, cPS, cS, cSF}; std::vector<TH1F*> hs; double top = 1;
    for(size_t q = 0; q < ks.size(); q++){ TH1F* h = new TH1F(Form("h1_%zu", q), "", nb, e.data()); h->SetDirectory(0); for(auto* r : g[ks[q]].r) h->Fill(std::max(lo*1.0001, fabs(r->pkK - r->pkD)/fabs(r->pkD))); h->SetLineColor(col[q]); h->SetLineWidth(3); hs.push_back(h); top = std::max(top, h->GetMaximum()); }
    TH1F* f = new TH1F("f1", "", 10, lo, hi); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(0.5); f->SetMaximum(3*top); f->GetXaxis()->SetTitle("rel = |#Delta peak| / peak_{dropped}  (first bin: 0 and below 10^{-6})"); f->GetYaxis()->SetTitle("pixels"); f->GetXaxis()->SetTitleOffset(1.3); f->Draw("AXIS");
    for(auto* h : hs){ h->SetBit(kCanDelete); h->Draw("HIST SAME"); }
    for(double x : {0.05, 0.10}){ TLine* l = new TLine(x, 0.5, x, 3*top); l->SetLineStyle(2); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw(); }
    c.cd(); TPad* lg = new TPad("lg1", "", 0.80, 0, 1, 0.90); lg->SetBit(kCanDelete); lg->Draw(); lg->cd();
    for(size_t q = 0; q < ks.size(); q++){ long o10 = 0; double mx = 0; for(auto* r : g[ks[q]].r){ const double re = fabs(r->pkK - r->pkD)/fabs(r->pkD); o10 += re > 0.1; mx = std::max(mx, re); }
      const char* sl[4] = {"primaries, unsaturated", "primaries, saturated", "kept secondaries, all", "kept sec., peak #geq 482 ADC"}; Txt(0.04, 0.88 - 0.17*q, Form("#bf{%s}", sl[q]), 0.060, col[q]); Txt(0.04, 0.84 - 0.17*q, Form("n %zu, > 10 %%: %ld, max %.1f %%", g[ks[q]].r.size(), o10, 100*mx), 0.055, col[q]); }
    Txt(0.04, 0.17, "kept secondaries: unsaturated only", 0.050, kGray+3); Txt(0.04, 0.12, Form("(%ld saturated ones left out)", nSecSat), 0.050, kGray+3);
    c.Print(pdf); }
  // page 2: |dpeak| against peak, with 10 % and sigma_p lines
  { c.Clear(); header("#bf{2. |#Delta peak| against the corrected peak of the dropping run}", "one point per source pixel kept in both runs; grey line: 10 % of the peak (your criterion); dashed: 1 and 3 #times the median noise #sigma_{p} of these pixels");
    TPad* p = body(0, 0.80); p->SetLogx(); p->SetLogy();
    TH1F* f = new TH1F("f2", "", 10, 20, 2e4); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(1e-4); f->SetMaximum(3e3); f->GetXaxis()->SetTitle("peak_{dropped} [ADC]"); f->GetYaxis()->SetTitle("|peak_{kept} #minus peak_{dropped}| [ADC]  (0 drawn at 10^{-4})"); f->GetXaxis()->SetTitleOffset(1.3); f->Draw("AXIS");
    TLine* l10 = new TLine(20, 2, 2e4, 2e3); l10->SetLineColor(kGray+1); l10->SetLineWidth(3); l10->SetBit(kCanDelete); l10->Draw();
    std::vector<double> sg; for(auto& r : rows) sg.push_back(r.sig); const double ms = Median(sg);
    for(double m : {1.0, 3.0}){ TLine* l = new TLine(20, m*ms, 2e4, m*ms); l->SetLineStyle(2); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw(); }
    std::vector<int> ks = {0, 1, 3}; std::vector<int> col = {cPU, cPS, cS};
    for(size_t q = 0; q < ks.size(); q++){ std::vector<double> x, y; for(auto* r : g[ks[q]].r){ x.push_back(r->pkD); y.push_back(std::max(1e-4, fabs(r->pkK - r->pkD))); }
      TGraph* gr = new TGraph(x.size(), x.data(), y.data()); gr->SetMarkerStyle(20); gr->SetMarkerSize(0.6); gr->SetMarkerColor(col[q]); gr->SetBit(kCanDelete); gr->Draw("P"); }
    c.cd(); TPad* lg = new TPad("lg2", "", 0.80, 0, 1, 0.90); lg->SetBit(kCanDelete); lg->Draw(); lg->cd();
    const char* sl2[3] = {"primaries, unsat.", "primaries, sat.", "kept secondaries"}; for(size_t q = 0; q < ks.size(); q++) Txt(0.04, 0.88 - 0.08*q, Form("#bf{%s} (%zu)", sl2[q], g[ks[q]].r.size()), 0.060, col[q]);
    Txt(0.04, 0.58, "grey: 10 % of peak_{dropped}", 0.055, kGray+1); Txt(0.04, 0.52, Form("dashed: %.0f and %.0f ADC", ms, 3*ms), 0.055); Txt(0.04, 0.47, "(1 and 3 #times median #sigma_{p})", 0.050);
    c.Print(pdf); }
  // page 3: in units of the noise: peak and trace of the primary and the kept secondaries
  { c.Clear(); header("#bf{3. The differences in units of the pixel's noise #sigma_{p}}", "left: |#Delta peak|; middle: max |y_{kept} #minus y_{dropped}| over #minus50..+700 ns; right: rms of y_{kept} #minus y_{dropped} there; all / #sigma_{p}");
    const char* tt[3] = {"|#Delta peak| / #sigma_{p}", "max |#Delta y| / #sigma_{p}", "rms #Delta y / #sigma_{p}"};
    std::vector<int> ks = {0, 1, 3, 9}; std::vector<int> col = {cPU, cPS, cS, cR};
    for(int panel = 0; panel < 3; panel++){ c.cd(); TPad* p = new TPad(Form("p3%d", panel), "", panel*0.27, 0, (panel + 1)*0.27, 0.90); p->SetBit(kCanDelete); p->SetMargin(0.14, 0.03, 0.12, 0.04); p->SetLogy(); p->Draw(); p->cd();
      const double hi = panel == 2 ? 3 : 15; std::vector<TH1F*> hs; double top = 1;
      for(size_t q = 0; q < ks.size(); q++){ TH1F* h = new TH1F(Form("h3_%d_%zu", panel, q), "", 60, 0, hi); h->SetDirectory(0);
        for(auto* r : g[ks[q]].r){ const double v = panel == 0 ? fabs(r->pkK - r->pkD)/r->sig : panel == 1 ? r->tmax/r->sig : r->trms/r->sig; if(std::isfinite(v)) h->Fill(std::min(v, hi*0.999)); }
        h->SetLineColor(col[q]); h->SetLineWidth(3); hs.push_back(h); top = std::max(top, h->GetMaximum()); }
      TH1F* f = new TH1F(Form("f3%d", panel), "", 10, 0, hi); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(0.5); f->SetMaximum(3*top); f->GetXaxis()->SetTitle(Form("%s  (last bin: overflow)", tt[panel])); f->GetYaxis()->SetTitle("pixels"); f->Draw("AXIS");
      for(auto* h : hs){ h->SetBit(kCanDelete); h->Draw("HIST SAME"); } }
    c.cd(); TPad* lg = new TPad("lg3", "", 0.81, 0, 1, 0.90); lg->SetBit(kCanDelete); lg->Draw(); lg->cd();
    const char* sl3[4] = {"primaries, unsat.", "primaries, sat.", "kept secondaries", "removed secondaries"}; for(size_t q = 0; q < ks.size(); q++) Txt(0.04, 0.88 - 0.08*q, Form("#bf{%s} (%zu)", sl3[q], g[ks[q]].r.size()), 0.060, col[q]);
    c.Print(pdf); }
  // page 4: K, K_Q, rho
  { c.Clear(); header("#bf{4. The SIAB and the quadrant: #DeltaK, #DeltaK_{Q}, #Delta#rho (kept #minus dropped)}", "#rho = mean rms after the correction, #minus50..+700 ns; SIAB: pixels without a source in BOTH runs; quadrant: its 48 pixels; #Delta#rho / mean #sigma_{p} of those pixels");
    struct P4 { const std::vector<double>* v; const char* t; double lo, hi; };
    std::vector<P4> pp = {{&dK, "#DeltaK (SIAB)", -0.3, 0.3}, {&dKQ, "#DeltaK_{Q} (quadrant)", -0.3, 0.3}, {&dRSn, "#Delta#rho_{SIAB} / #sigma_{p}", -1, 1}, {&dRQn, "#Delta#rho_{quadrant} / #sigma_{p}", -0.3, 0.3}};
    for(size_t q = 0; q < pp.size(); q++){ c.cd(); TPad* p = new TPad(Form("p4%zu", q), "", q*0.25, 0, (q + 1)*0.25, 0.90); p->SetBit(kCanDelete); p->SetMargin(0.15, 0.03, 0.12, 0.10); p->SetLogy(); p->Draw(); p->cd();
      TH1F* h = new TH1F(Form("h4%zu", q), "", 60, pp[q].lo, pp[q].hi); h->SetDirectory(0); h->SetBit(kCanDelete); for(double x : *pp[q].v) if(std::isfinite(x)) h->Fill(std::max(pp[q].lo*0.999, std::min(pp[q].hi*0.999, x)));
      TH1F* f = new TH1F(Form("f4%zu", q), "", 10, pp[q].lo, pp[q].hi); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(0.5); f->SetMaximum(3*std::max(1.0, h->GetMaximum())); f->GetXaxis()->SetTitle(Form("%s  (end bins: overflow)", pp[q].t)); f->GetYaxis()->SetTitle("events"); f->Draw("AXIS");
      h->SetLineColor(kBlack); h->SetLineWidth(3); h->Draw("HIST SAME"); std::vector<double> a; for(double x : *pp[q].v) a.push_back(fabs(x));
      Txt(0.17, 0.92, Form("median %+.3f, |.| 95 %% %.3f, max %.3f", Median(*pp[q].v), Quant(a, 0.95), Max(a)), 0.040); }
    c.Print(pdf); }
  // pages 5-: the worst cases, traces kept vs dropped
  { std::vector<std::pair<const PRow*, std::string>> ex; for(auto* r : worst(2, 2)) ex.push_back({r, "primary with the largest rel"}); for(auto* r : worst(4, 3)) ex.push_back({r, "kept secondary #geq 482 ADC with the largest rel"});
    for(auto* r : worst(3, 1)) ex.push_back({r, "kept secondary (any peak) with the largest rel"});
    for(auto& e : ex){ const PRow* r = e.first; const Ev& a = EK[r->label]; const Ev& b = ED[r->label]; c.Clear();
      std::string sa, sb; for(auto& s : a.src) sa += Form(" P%d", s.pix); for(auto& s : b.src) sb += Form(" P%d", s.pix);
      header(Form("#bf{%s: %s P%d} (%s)", e.second.c_str(), r->label.c_str(), r->pix, r->sat ? "saturated" : "unsaturated"),
             Form("kept run sources:%s (K %.3f, K_{Q} %.3f);  dropped run:%s (K %.3f, K_{Q} %.3f).  Corrected peak %.0f vs %.0f ADC (rel %.1f %%), #sigma_{p} %.0f ADC", sa.c_str(), a.K, a.KQ, sb.c_str(), b.K, b.KQ, r->pkK, r->pkD, 100*fabs(r->pkK - r->pkD)/r->pkD, r->sig));
      auto it = YK.find(r->label); auto jt = YD.find(r->label); if(it == YK.end() || jt == YD.end()) continue;
      const auto& yk = it->second[r->pix]; const auto& yd = jt->second[r->pix];
      std::vector<double> t, vk, vd, dv; double lo = 0, hi = 0, dlo = 0, dhi = 0;
      for(int j = 0; j < kDumpN; j++){ const double u = 10.0*(kDump0 + j) - a.tref; if(u < -150 || u > 800) continue; t.push_back(u); vk.push_back(yk[j]); vd.push_back(yd[j]); dv.push_back(yk[j] - yd[j]);
        lo = std::min({lo, (double)yk[j], (double)yd[j]}); hi = std::max({hi, (double)yk[j], (double)yd[j]}); dlo = std::min(dlo, dv.back()); dhi = std::max(dhi, dv.back()); }
      c.cd(); TPad* p1 = new TPad("p51", "", 0, 0.36, 0.82, 0.90); p1->SetBit(kCanDelete); p1->SetMargin(0.08, 0.02, 0.02, 0.04); p1->Draw(); p1->cd();
      TH1F* f = new TH1F("f51", "", 10, -150, 800); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(lo - 0.05*(hi - lo)); f->SetMaximum(hi + 0.05*(hi - lo)); f->GetXaxis()->SetLabelSize(0); f->GetYaxis()->SetTitle("corrected y [ADC]"); f->Draw("AXIS");
      TGraph* gk = new TGraph(t.size(), t.data(), vk.data()); gk->SetLineColor(kMagenta+1); gk->SetLineWidth(3); gk->SetBit(kCanDelete); gk->Draw("L");
      TGraph* gd = new TGraph(t.size(), t.data(), vd.data()); gd->SetLineColor(kGreen+2); gd->SetLineWidth(2); gd->SetLineStyle(2); gd->SetBit(kCanDelete); gd->Draw("L");
      c.cd(); TPad* p2 = new TPad("p52", "", 0, 0, 0.82, 0.36); p2->SetBit(kCanDelete); p2->SetMargin(0.08, 0.02, 0.18, 0.02); p2->Draw(); p2->cd();
      const double sp = std::max(dhi - dlo, 2*r->sig); TH1F* f2 = new TH1F("f52", "", 10, -150, 800); f2->SetDirectory(0); f2->SetBit(kCanDelete); f2->SetMinimum(std::min(dlo, -r->sig) - 0.1*sp); f2->SetMaximum(std::max(dhi, r->sig) + 0.1*sp);
      f2->GetXaxis()->SetTitle("ns after t_{ref} of the kept run"); f2->GetXaxis()->SetTitleSize(0.08); f2->GetXaxis()->SetLabelSize(0.07); f2->GetYaxis()->SetLabelSize(0.07); f2->GetYaxis()->SetTitle("kept #minus dropped"); f2->GetYaxis()->SetTitleSize(0.08); f2->GetYaxis()->SetTitleOffset(0.45); f2->Draw("AXIS");
      TBox* bx = new TBox(-150, -r->sig, 800, r->sig); bx->SetFillColorAlpha(kGray, 0.4); bx->SetLineWidth(0); bx->SetBit(kCanDelete); bx->Draw();
      TGraph* gdd = new TGraph(t.size(), t.data(), dv.data()); gdd->SetLineColor(kBlack); gdd->SetLineWidth(2); gdd->SetBit(kCanDelete); gdd->Draw("L");
      for(double x : {kResFirst, kResLast}){ TLine* l = new TLine(x, f2->GetMinimum(), x, f2->GetMaximum()); l->SetLineStyle(3); l->SetBit(kCanDelete); l->Draw(); }
      c.cd(); TPad* lg = new TPad("lg5", "", 0.82, 0, 1, 0.90); lg->SetBit(kCanDelete); lg->Draw(); lg->cd();
      Txt(0.04, 0.88, "#bf{magenta: secondaries kept}", 0.07, kMagenta+1); Txt(0.04, 0.83, "(pages_v4, the result)", 0.06, kMagenta+1); Txt(0.04, 0.75, "#bf{green dashed: removed}", 0.07, kGreen+2); Txt(0.04, 0.70, "(MP_ITERDROP=1, comparison)", 0.06, kGreen+2);
      Txt(0.04, 0.34, "#bf{lower: kept #minus dropped}", 0.07); Txt(0.04, 0.29, Form("grey band: #pm#sigma_{p} = #pm%.0f ADC", r->sig), 0.06); Txt(0.04, 0.24, "dotted: #minus50 and +700 ns", 0.06);
      Txt(0.04, 0.17, Form("max |#Delta y| %.0f, rms %.0f ADC", r->tmax, r->trms), 0.06);
      c.Print(pdf); } }
  c.Print(pdf + "]");
  printf("== ErrorStudy: wrote %s/error_events.txt, error_pixels.txt, error_summary.txt, numbers_error.tex, tab_error.tex, ErrorStudy.pdf\n", out);
}
