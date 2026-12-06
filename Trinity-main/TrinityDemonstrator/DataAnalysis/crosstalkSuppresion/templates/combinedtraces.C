// =====================================================================================
//  combinedtraces.C  (crosstalkremoval, new 2026-11-03)
//
//  Your request: "combine all the crosstalk traces and normalize to one", then "don't average them, have them be
//  separate". So: every event's trace of every chosen crosstalk pixel is kept as its own line, each normalised on its own,
//  and they are all drawn together on one plot.
//
//  For every chosen image of the source pixel j the raw event is read, EVERY channel pedestal-subtracted first (mean of
//  samples PEDFIRST..PEDLAST, 150-219), signal = pedestal - trace, aligned on the primary's peak sample.
//  Normalisation of each trace, two versions:
//    normpeak  divided by its OWN peak (largest signal in -2..+5 samples of the primary's peak, shifted later by (d - 2)
//              for a pixel whose mean response peaks at d > 2 samples; same window as pixeloverlays.C NORM 2). Traces whose
//              own peak is below kMinOwnADC (2 PE) are left out and counted, since dividing noise by noise means nothing.
//    normA     divided by the primary's amplitude A of the same event (the analysis note's normalisation).
//  Plots:
//    combined_P<a>_P<b>_<norm>.png     two pixels together (default P156, a SIAB mate, and P201, another SIAB of the
//                                      quadrant), coloured by pixel
//    combined_quadrant<j>_<norm>.png   every responding pixel: the source's 15 SIAB mates and the 48 pixels of the 3 other
//                                      SIABs of its quadrant, coloured by class
//  Drawn as the overlays: the signal goes down, the labels read the normalised signal. Lines are semi-transparent (35%
//  opaque for the pair, 4% for the quadrant's ~17,000), so the colour builds up where many traces agree.
//  Usage (rootandexact.sif): root -l -b -q 'combinedtraces.C+(157,"images157/index.txt","overlays157")'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "rawpath.h"
#include <TFile.h>
#include <TTree.h>
#include <TCanvas.h>
#include <TGraph.h>
#include <TH1F.h>
#include <TLine.h>
#include <TLatex.h>
#include <TLegend.h>
#include <TGaxis.h>
#include <TStyle.h>
#include <TColor.h>
#include <TSystem.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
  const int kPixels = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const int kFirst = -30, kLast = 80;                    // samples kept around the primary's peak (-300..+800 ns)
  const int kN = kLast - kFirst + 1;
  const int kOwnFirst = -2, kOwnLast = 5, kReadLast = 10; // own-peak window (shifted by d - 2), as pixeloverlays.C
  const double kMinOwnADC = 48;                          // 2 PE
  const double kShowFirstNs = -150, kShowLastNs = 700;

  double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }
  struct Ev { double A; std::map<int, std::vector<float>> z; };   // z[pixel][i] = signal at sample k0 + kFirst + i

  void Frame(const char* name, double lo, double hi, const char* ytitle){
    TH1F* f = new TH1F(name, "", 10, kShowFirstNs, kShowLastNs); f->SetBit(kCanDelete);
    f->SetMinimum(-hi); f->SetMaximum(-lo);
    f->GetXaxis()->SetTitle("time after the primary's peak [ns]"); f->GetYaxis()->SetTitle(ytitle);
    f->GetXaxis()->SetTitleSize(0.04); f->GetXaxis()->SetLabelSize(0.035); f->GetYaxis()->SetTitleSize(0.04); f->GetYaxis()->SetTitleOffset(1.0);
    f->GetYaxis()->SetLabelOffset(999); f->GetYaxis()->SetTickLength(0); f->Draw("AXIS");
    TGaxis* ax = new TGaxis(kShowFirstNs, -lo, kShowFirstNs, -hi, lo, hi, 510, "-");
    ax->SetLabelFont(42); ax->SetLabelSize(0.035); ax->SetLabelOffset(0.012); ax->SetBit(kCanDelete); ax->Draw();
  }
  void Lines(double lo, double hi){
    TLine* z = new TLine(kShowFirstNs, 0, kShowLastNs, 0); z->SetLineColor(kGray+2); z->SetLineStyle(2); z->SetBit(kCanDelete); z->Draw();
    TLine* t0 = new TLine(0, -hi, 0, -lo); t0->SetLineColor(kRed+1); t0->SetLineStyle(2); t0->SetBit(kCanDelete); t0->Draw();
  }
  void Trace(const std::vector<float>& z, double scale, Color_t c, float alpha){
    std::vector<double> x, y;
    for(int i = 0; i < kN; i++){ const double t = 10.0*(i + kFirst); if(t < kShowFirstNs || t > kShowLastNs) continue; x.push_back(t); y.push_back(-z[i]/scale); }
    TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColorAlpha(c, alpha); g->SetLineWidth(1); g->SetBit(kCanDelete); g->Draw("L");
  }
  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw();
  }
  double Quantile(std::vector<float> v, double q){ if(v.empty()) return 0; std::sort(v.begin(), v.end()); return v[(size_t)(q*(v.size()-1))]; }
}

void combinedtraces(int SOURCE = 157, const char* indexfile = "images157/index.txt", const char* outdir = "overlays157",
                    int PEDFIRST = 150, int PEDLAST = 219, int PIXA = 156, int PIXB = 201, int W0 = 230, int W1 = 250,
                    const char* archive = rawpath::kArchive)
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0);
  gSystem->mkdir(outdir, kTRUE);
  // ---- the source's quadrant: its SIAB mates and the 3 other SIABs of the same camera quadrant ----
  int sx, sy; CameraBin(SOURCE, &sx, &sy);
  std::vector<int> mates, quad;
  for(int p = 0; p < kPixels; p++){
    if(p == SOURCE) continue;
    int x, y; CameraBin(p, &x, &y);
    if(p/kPixelsPerSIAB == SOURCE/kPixelsPerSIAB) mates.push_back(p); else if(x/8 == sx/8 && y/8 == sy/8) quad.push_back(p);
  }
  std::set<int> keep(mates.begin(), mates.end()); keep.insert(quad.begin(), quad.end()); keep.insert(PIXA); keep.insert(PIXB);
  printf("P%d: %zu SIAB mates, %zu other pixels of its quadrant; pair plot P%d + P%d\n", SOURCE, mates.size(), quad.size(), PIXA, PIXB);

  // ---- read: per event, the primary's A and every kept pixel's pedestal-subtracted signal around the primary's peak ----
  struct Row { std::string file; long ev; TString night; };
  std::vector<Row> rows;
  { std::ifstream in(indexfile); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); Row r; int num, ch, imin, nother; double b, amp; std::string tree, src;
      if(!(is >> num >> r.file >> tree >> r.ev >> ch >> b >> amp >> imin >> nother) || ch != SOURCE) continue;
      if(is >> src) r.night = rawpath::nightOf(src.c_str());
      rows.push_back(r);
    } }
  std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b){ return a.file != b.file ? a.file < b.file : a.ev < b.ev; });
  std::vector<Ev> events; int missing = 0;
  std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr;
  for(auto& r : rows){
    if(r.file != openFile){
      if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = "";
      f = TFile::Open(rawpath::resolve(r.file.c_str(), r.night, archive)); if(!f || f->IsZombie()){ f = nullptr; missing++; continue; }
      t = (TTree*)f->Get("Test"); if(!t){ f->Close(); delete f; f = nullptr; missing++; continue; }
      ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = r.file;
    }
    if(!t) continue;
    t->GetEntry(r.ev);
    std::vector<Int_t> trj = ev->GetSignalValue(SOURCE); if((int)trj.size() < kSamples){ missing++; continue; }
    const double pedj = Mean(trj, PEDFIRST, PEDLAST);
    const int k0 = std::min_element(trj.begin()+W0, trj.begin()+W1+1) - trj.begin();
    Ev e; e.A = pedj - trj[k0];
    for(int p : keep){
      std::vector<Int_t> tr = ev->GetSignalValue(p); if((int)tr.size() < kSamples) continue;
      const double ped = Mean(tr, PEDFIRST, PEDLAST); if(ped < 3000 || ped > 4100) continue;
      std::vector<float> z(kN); for(int i = 0; i < kN; i++) z[i] = ped - tr[k0 + kFirst + i];
      e.z[p] = z;
    }
    events.push_back(e);
  }
  if(ev) delete ev; if(f){ f->Close(); delete f; }
  printf("events read: %zu, not readable %d\n", events.size(), missing);

  // ---- each pixel's mean-response delay, for its own-peak window ----
  std::map<int, int> shift;
  for(int p : keep){
    std::vector<double> num(kReadLast+1, 0);
    for(auto& e : events){ auto it = e.z.find(p); if(it == e.z.end()) continue; for(int d = 0; d <= kReadLast; d++) num[d] += e.A*it->second[d - kFirst]; }
    int dm = 0; for(int d = 0; d <= kReadLast; d++) if(fabs(num[d]) > fabs(num[dm])) dm = d;
    shift[p] = std::max(0, dm - 2);
  }
  auto ownPeak = [&](int p, const std::vector<float>& z){ double pk = 0; for(int d = kOwnFirst + shift[p]; d <= kOwnLast + shift[p]; d++) pk = std::max(pk, (double)z[d - kFirst]); return pk; };

  // ---- draw: one plot per (set, normalisation) ----
  struct Set { TString name, title; std::vector<int> pix; std::map<int, Color_t> colour; std::vector<std::pair<TString, Color_t>> legend; };
  std::vector<Set> sets(2);
  sets[0].name = Form("P%d_P%d", PIXA, PIXB); sets[0].pix = {PIXB, PIXA};          // the mate drawn last, on top
  sets[0].colour[PIXA] = kRed+1; sets[0].colour[PIXB] = kAzure+1;
  sets[0].title = Form("P%d (SIAB mate) and P%d (other SIAB of the quadrant): every event a separate line", PIXA, PIXB);
  sets[1].name = Form("quadrant%d", SOURCE); sets[1].pix = quad; sets[1].pix.insert(sets[1].pix.end(), mates.begin(), mates.end());
  for(int p : quad) sets[1].colour[p] = kGreen+2; for(int p : mates) sets[1].colour[p] = kAzure+1;
  sets[1].title = Form("All %zu responding pixels: %zu SIAB mates (blue) and %zu other quadrant pixels (green), every event a separate line", mates.size() + quad.size(), mates.size(), quad.size());
  for(int norm = 0; norm < 2; norm++){                  // 0 = own peak, 1 = primary amplitude A
    for(auto& S : sets){
      // scales, counts and a robust y range
      std::map<int, int> used, dropped; std::map<int, std::vector<float>> vals;   // values per colour group, for the y range
      std::vector<std::tuple<int, const std::vector<float>*, double>> lines;
      for(int p : S.pix) for(auto& e : events){
        auto it = e.z.find(p); if(it == e.z.end()) continue;
        const double sc = norm == 0 ? ownPeak(p, it->second) : e.A;
        if(norm == 0 && sc < kMinOwnADC){ dropped[p]++; continue; }
        used[p]++; lines.push_back(std::make_tuple(p, &it->second, sc));
        for(int i = 0; i < kN; i++){ const double tt = 10.0*(i + kFirst); if(tt >= kShowFirstNs && tt <= kShowLastNs) vals[S.colour[p]].push_back(it->second[i]/sc); }
      }
      int nUsed = 0, nDropped = 0; for(auto& kv : used) nUsed += kv.second; for(auto& kv : dropped) nDropped += kv.second;
      double lo = 0, hi = 0;                                    // envelope of each colour group's 0.5-99.5% range: a few noisy traces must
      for(auto& kv : vals){ lo = std::min(lo, (double)Quantile(kv.second, 0.005)); hi = std::max(hi, (double)Quantile(kv.second, 0.995)); }   // not set it, and every group fits
      const double span = hi - lo;
      TCanvas c("c", "combined", 1600, 1000); c.SetMargin(0.11, 0.02, 0.09, 0.11);
      const float alpha = S.name.BeginsWith("P") ? 0.35 : 0.04;   // semi-transparent lines: where many agree the colour builds up
      const TString frName = TString::Format("fr_%s_%d", S.name.Data(), norm);
      const TString yTitle = norm == 0 ? TString("signal / its own peak") : TString::Format("signal / P%d's amplitude A", SOURCE);
      Frame(frName.Data(), lo - 0.04*span, hi + 0.04*span, yTitle.Data());
      for(auto& L : lines) Trace(*std::get<1>(L), std::get<2>(L), S.colour[std::get<0>(L)], alpha);
      Lines(lo - 0.04*span, hi + 0.04*span);
      Text(0.11, 0.955, S.title.Data(), 0.026);
      if(norm == 0)
        Text(0.11, 0.915, Form("NORMALISED: each trace / its own peak (= 1). %d traces drawn, %d with own peak < %.0f ADC (2 PE) left out. %zu events of P%d; pedestal (samples %d-%d) subtracted first; aligned on P%d's peak",
                               nUsed, nDropped, kMinOwnADC, events.size(), SOURCE, PEDFIRST, PEDLAST, SOURCE), 0.021, kBlue+2);
      else
        Text(0.11, 0.915, Form("NORMALISED: each trace / P%d's amplitude A of its event (P%d's peak = 1). %d traces drawn. %zu events; pedestal (samples %d-%d) subtracted first; aligned on P%d's peak",
                               SOURCE, SOURCE, nUsed, events.size(), PEDFIRST, PEDLAST, SOURCE), 0.021, kBlue+2);
      TLegend* L = new TLegend(0.66, 0.13, 0.975, 0.25); L->SetBorderSize(1); L->SetFillColor(kWhite); L->SetFillStyle(1001); L->SetTextSize(0.026); L->SetBit(kCanDelete);
      if(S.name.BeginsWith("P")){
        for(int p : {PIXA, PIXB}){ TLine* l = new TLine(); l->SetLineColor(S.colour[p]); l->SetLineWidth(3); l->SetBit(kCanDelete);
          const TString extra = norm == 0 ? TString::Format(" (%d left out)", dropped[p]) : TString("");
          L->AddEntry(l, TString::Format("P%d: %d traces%s", p, used[p], extra.Data()), "l"); }
      } else {
        int um = 0, uq = 0; for(int p : mates) um += used[p]; for(int p : quad) uq += used[p];
        TLine* a = new TLine(); a->SetLineColor(kAzure+1); a->SetLineWidth(3); a->SetBit(kCanDelete); L->AddEntry(a, TString::Format("15 SIAB mates: %d traces", um), "l");
        TLine* b = new TLine(); b->SetLineColor(kGreen+2); b->SetLineWidth(3); b->SetBit(kCanDelete); L->AddEntry(b, TString::Format("%zu other quadrant pixels: %d traces", quad.size(), uq), "l");
      }
      L->Draw();
      const TString out = TString::Format("%s/combined_%s_%s.png", outdir, S.name.Data(), norm == 0 ? "normpeak" : "normA");
      c.SaveAs(out);
      printf("wrote %s: %d traces, %d left out\n", out.Data(), nUsed, nDropped);
    }
  }
}
