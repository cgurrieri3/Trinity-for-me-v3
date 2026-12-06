// =====================================================================================
//  packtemplates.C  (crosstalkremoval Phase 4, new 2026-11-04)
//
//  Packs the text templates of every library/PrimaryPixel<NNN>/data/ (buildtemplates.C -> response_unsat/,
//  buildtemplates_sat.C -> response_sat/) into ONE ROOT file for fast access (plan Step 7; read with CrosstalkTemplates.h,
//  documented in library/ACCESS.md). Nothing is recomputed; values are stored as float (the text files carry 6 digits).
//    provenance (TNamed)  grid, polarity, units, pedestal, split, floor-run definition, time origins, settings, packed folders
//    pairs (TTree)        one row per source x case x receiver: source case receiver row events calibrated low_statistics
//                         not_checked peak peak_u noise prediction_error (from proportionality.txt; flags only, information)
//    sources (TTree)      one row per source: events (build / held-out, per case and floor run), flagged / skipped counts,
//                         held-out rms before / after, the step at the 1500 ADC split
//    P<NNN>/primary       TH1F, T_jj (peak 1 at u = 0)
//    P<NNN>/mates_low, mates_high, quadrant   TH2F, x = u (2120 bins of 2.5 ns from -2500 ns), y = receiver rows labelled "P<r>"
//    P<NNN>/sat_run1..4   TH2F, 15 mates then 48 quadrant pixels; absent when the floor run has no build event
//  Usage (rootandexact.sif): root -l -b -q 'packtemplates.C+("library","library/CrosstalkTemplates_v1.root","all")'
//         the third argument: "all" or a comma list of pixels (e.g. "181" for the fresh-pixel test)
// =====================================================================================
#include <TFile.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TTree.h>
#include <TNamed.h>
#include <TSystem.h>
#include <TDatime.h>
#include <TMD5.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <cstdio>

namespace {
  const int NB = 2120; const double UMIN = -2500, UMAX = 2800;
  struct Tab { std::vector<int> px; std::map<int, std::vector<double>> v; bool ok = false; };
  Tab ReadTab(const std::string& fn){
    Tab T; std::ifstream in(fn); std::string l; if(!in) return T;
    while(std::getline(in, l)){
      if(l.rfind("# u_ns", 0) == 0){ std::istringstream is(l.substr(2)); std::string w; is >> w; while(is >> w) if(w[0] == 'P') T.px.push_back(atoi(w.c_str()+1)); continue; }
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); double u; is >> u; for(int p : T.px){ double a, e; is >> a >> e; T.v[p].push_back(a); } }
    T.ok = !T.px.empty() && (int)T.v[T.px[0]].size() == NB; return T; }
  std::vector<std::string> Tok(const std::string& l){ std::istringstream is(l); std::vector<std::string> t; std::string w; while(is >> w) t.push_back(w); return t; }
  TH2F* Hist(const char* name, const std::vector<std::pair<int, const std::vector<double>*>>& rows){
    TH2F* h = new TH2F(name, name, NB, UMIN, UMAX, rows.size(), 0, rows.size());
    for(size_t r = 0; r < rows.size(); r++){ h->GetYaxis()->SetBinLabel(r+1, Form("P%d", rows[r].first)); for(int b = 0; b < NB; b++) h->SetBinContent(b+1, r+1, (*rows[r].second)[b]); }
    return h; }
}

void packtemplates(const char* root = "library", const char* outfile = "library/CrosstalkTemplates_v1.root", const char* pixels = "all")
{
  std::set<int> want; if(std::string(pixels) != "all"){ std::stringstream ss(pixels); std::string t; while(std::getline(ss, t, ',')) want.insert(atoi(t.c_str())); }
  TFile out(outfile, "RECREATE");
  TTree pairs("pairs", "one row per source x case x receiver (flags are information only)");
  int src, cs, rcv, row, ev, cal, low, nc; float pk, pu, nz, pe;
  pairs.Branch("source", &src); pairs.Branch("case", &cs); pairs.Branch("receiver", &rcv); pairs.Branch("row", &row); pairs.Branch("events", &ev);
  pairs.Branch("calibrated", &cal); pairs.Branch("low_statistics", &low); pairs.Branch("not_checked", &nc);
  pairs.Branch("peak", &pk); pairs.Branch("peak_u", &pu); pairs.Branch("noise", &nz); pairs.Branch("prediction_error", &pe);
  TTree sources("sources", "one row per source pixel");
  int sS, uBuild, uHeld, uLow, uHigh, uFlag, uFlat, sBuild, sHeld, sRun[4], sOver, sFlag, sFlat; float hUmB, hUmA, hUqB, hUqA, hSmB, hSmA, hSqB, hSqA, stepPE;
  sources.Branch("source", &sS); sources.Branch("unsat_build", &uBuild); sources.Branch("unsat_heldout", &uHeld); sources.Branch("unsat_build_below_split", &uLow);
  sources.Branch("unsat_build_above_split", &uHigh); sources.Branch("unsat_step7_flagged", &uFlag); sources.Branch("unsat_flat_skipped", &uFlat);
  sources.Branch("sat_build", &sBuild); sources.Branch("sat_heldout", &sHeld); sources.Branch("sat_build_per_run", sRun, "sat_build_per_run[4]/I");
  sources.Branch("sat_floorrun_over_4", &sOver); sources.Branch("sat_step7_flagged", &sFlag); sources.Branch("sat_flat_skipped", &sFlat);
  sources.Branch("heldout_unsat_mates_before_PE", &hUmB); sources.Branch("heldout_unsat_mates_after_PE", &hUmA); sources.Branch("heldout_unsat_quad_before_PE", &hUqB); sources.Branch("heldout_unsat_quad_after_PE", &hUqA);
  sources.Branch("heldout_sat_mates_before_PE", &hSmB); sources.Branch("heldout_sat_mates_after_PE", &hSmA); sources.Branch("heldout_sat_quad_before_PE", &hSqB); sources.Branch("heldout_sat_quad_after_PE", &hSqA);
  sources.Branch("step_at_split_PE", &stepPE);
  std::string packed; int nSrc = 0;
  for(int p = 0; p < 256; p++){
    if(!want.empty() && !want.count(p)) continue;
    const std::string D = Form("%s/PrimaryPixel%03d/data", root, p), RU = D + "/response_unsat", RS = D + "/response_sat";
    Tab lo = ReadTab(RU + "/templates_mates_low_linear.txt"), hi = ReadTab(RU + "/templates_mates_high_constant.txt"), qu = ReadTab(RU + "/templates_quadrant_linear.txt");
    if(!lo.ok || !hi.ok || !qu.ok){ if(!want.empty()) printf("P%d: no unsaturated templates in %s, skipped\n", p, RU.c_str()); continue; }
    TDirectory* d = out.mkdir(Form("P%03d", p)); d->cd();
    // primary
    { std::ifstream in(RU + "/primary_template.txt"); std::string l; TH1F h("primary", "primary template T_jj, peak 1 at u = 0", NB, UMIN, UMAX); int b = 0;
      while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); double u, t; if(is >> u >> t){ h.SetBinContent(++b, t); } } h.Write(); }
    auto rowsOf = [](const Tab& T){ std::vector<std::pair<int, const std::vector<double>*>> r; for(int q : T.px) r.push_back({q, &T.v.at(q)}); return r; };
    TH2F* h0 = Hist("mates_low", rowsOf(lo)); h0->SetTitle("SIAB mates, A < 1500 ADC: z = A T, T per ADC of A"); h0->Write(); delete h0;
    TH2F* h1 = Hist("mates_high", rowsOf(hi)); h1->SetTitle("SIAB mates, A >= 1500 ADC: z = C, ADC"); h1->Write(); delete h1;
    TH2F* h2 = Hist("quadrant", rowsOf(qu)); h2->SetTitle("quadrant pixels outside the SIAB: z = A T, T per ADC of A"); h2->Write(); delete h2;
    std::map<int, std::vector<std::pair<int, const std::vector<double>*>>> satRows; std::vector<Tab> keep(8);
    for(int r = 1; r <= 4; r++){ keep[2*r-2] = ReadTab(Form("%s/templates_run%d_mates_constant.txt", RS.c_str(), r)); keep[2*r-1] = ReadTab(Form("%s/templates_run%d_quadrant_constant.txt", RS.c_str(), r));
      if(!keep[2*r-2].ok || !keep[2*r-1].ok) continue;
      auto rows = rowsOf(keep[2*r-2]); for(auto& x : rowsOf(keep[2*r-1])) rows.push_back(x);
      TH2F* hs = Hist(Form("sat_run%d", r), rows); hs->SetTitle(Form("saturated source, floor run %d: z = C, ADC; 15 mates then 48 quadrant pixels", r)); hs->Write(); delete hs; satRows[r] = rows; }
    out.cd();
    // pairs: unsaturated proportionality.txt (pixel SIAB x y class case peak_low err u_low peak_high err u_high peak_all err u_all min u_min low_x_1500 case3_Amin case3_used dropped dropped peak_unsel events_ok noise pred_err calibrate...)
    std::map<int, std::vector<std::string>> propU; { std::ifstream in(RU + "/proportionality.txt"); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto t = Tok(l); if(t.size() >= 27) propU[atoi(t[0].c_str())] = t; } }
    // build events per side of the split (events.txt), flags
    uBuild = uHeld = uLow = uHigh = uFlag = 0;
    { std::ifstream in(RU + "/events.txt"); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto t = Tok(l); if(t.size() < 13) continue;
        if(t[4] == "build"){ uBuild++; (atof(t[5].c_str()) < 1500 ? uLow : uHigh)++; if(t[12] != "-") uFlag++; } else uHeld++; } }
    uFlat = 0; { std::ifstream in(RU + "/flat_state_events.txt"); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') uFlat++; }
    src = p;
    auto addPair = [&](int c, int r, int rw, int events, const std::vector<std::string>& t, int iPeak, int iU, bool lowSt, bool notCh){
      cs = c; rcv = r; row = rw; ev = events; cal = t[26] == "yes"; low = lowSt; nc = notCh;
      pk = atof(t[iPeak].c_str()); pu = atof(t[iU].c_str()); nz = atof(t[24].c_str()); pe = atof(t[25].c_str()); pairs.Fill(); };
    for(size_t i = 0; i < lo.px.size(); i++){ const int r = lo.px[i]; if(!propU.count(r)) continue; addPair(0, r, i, uLow, propU[r], 6, 8, false, false); addPair(1, r, i, uHigh, propU[r], 9, 11, false, false); }
    for(size_t i = 0; i < qu.px.size(); i++){ const int r = qu.px[i]; if(!propU.count(r)) continue; addPair(2, r, i, atoi(propU[r][19].c_str()), propU[r], 12, 14, false, false); }
    // pairs: saturated proportionality.txt (run pixel SIAB x y class peak err u events noise pred_err calibrated flag...)
    { std::ifstream in(RS + "/proportionality.txt"); std::string l;
      while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto t = Tok(l); if(t.size() < 13) continue;
        const int r = atoi(t[0].c_str()), q = atoi(t[1].c_str()); if(t[5] != "SIAB_mate" && t[5] != "quadrant") continue; if(!satRows.count(r)) continue;
        int rw = -1; for(size_t i = 0; i < satRows[r].size(); i++) if(satRows[r][i].first == q) rw = i; if(rw < 0) continue;
        cs = 2 + r; rcv = q; row = rw; ev = atoi(t[9].c_str()); cal = t[12] == "yes"; low = l.find("low_statistics") != std::string::npos; nc = l.find("not_checked") != std::string::npos;
        pk = atof(t[6].c_str()); pu = atof(t[8].c_str()); nz = atof(t[10].c_str()); pe = atof(t[11].c_str()); pairs.Fill(); } }
    // sources row
    sBuild = sHeld = sOver = sFlag = sFlat = 0; for(int& x : sRun) x = 0;
    { std::ifstream in(RS + "/events.txt"); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto t = Tok(l); if(t.size() < 25) continue;
        if(t.back() == "flat_state"){ sFlat++; continue; } if(t.back() != "-") continue;
        const int run = atoi(t[5].c_str());
        if(t[4] == "build"){ sBuild++; if(run >= 1 && run <= 4) sRun[run-1]++; if(t[13] != "-") sFlag++; } else sHeld++; } }
    { std::ifstream in(RS + "/floorrun_over_max.txt"); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') sOver++; }
    auto heldMeans = [](const std::string& fn, float& mb, float& ma, float& qb, float& qa){ mb = ma = qb = qa = 0; std::ifstream in(fn); std::string l; int n = 0;
      while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; auto t = Tok(l); if(t.size() < 11) continue; mb += atof(t[5].c_str()); ma += atof(t[6].c_str()); qb += atof(t[8].c_str()); qa += atof(t[9].c_str()); n++; }
      if(n){ mb /= n; ma /= n; qb /= n; qa /= n; } };
    heldMeans(D + "/applied_unsat/heldout_summary.txt", hUmB, hUmA, hUqB, hUqA); heldMeans(D + "/applied_sat/heldout_summary.txt", hSmB, hSmA, hSqB, hSqA);
    { double s = 0; int n = 0; for(int r : lo.px) if(propU.count(r)){ s += atof(propU[r][9].c_str()) - atof(propU[r][17].c_str()); n++; } stepPE = n ? s/n/24.1 : 0; }   // case-2 peak - case 1 x 1500, mean over mates
    sS = p; sources.Fill();
    packed += Form(" P%d", p); nSrc++;
  }
  TNamed prov("provenance", Form(
    "Crosstalk template library v1, packtemplates.C %s, from %s/PrimaryPixel<NNN>/data/ (buildtemplates.C, buildtemplates_sat.C; see library/README.md and SOURCE.md). "
    "Grid: u from -2500 to +2800 ns, 2120 bins of 2.5 ns, values at bin centres, linear interpolation. Polarity: z in signal units (y = pedestal - raw); correction raw' = raw + z. "
    "Pedestal: mean of samples 0-99 of each channel. Time origin: unsaturated u = t - t0 (fitted primary peak, FitPrimary with P<NNN>/primary); saturated u = t - t_half "
    "(half-height crossing of the source's rising edge, half of pedestal - lowest raw). Cases: mates_low z = A T (A < 1500 ADC, T per ADC of A), mates_high z = C (A >= 1500 ADC, ADC), "
    "quadrant z = A T (per ADC of A), sat_run<n> z = C (ADC), n = source samples at raw <= 1 ADC in samples 200-299; floor runs of 5+ samples have no template. "
    "Settings: nights 20241001-20251231, every 10th night held out, flat-state events left out, step 7 flag only, no saturated noise cut, glitch burst-night veto, no hand vetoes. "
    "Pair flags (calibrated = the note's rule, low_statistics < 10 build events, not_checked = 1 event) are information only. Sources packed (%d):%s",
    TDatime().AsSQLString(), root, nSrc, packed.c_str()));
  prov.Write(); pairs.Write(); sources.Write(); out.Close();
  printf("packtemplates: %d sources into %s (%lld pairs)\n", nSrc, outfile, pairs.GetEntries());
}
