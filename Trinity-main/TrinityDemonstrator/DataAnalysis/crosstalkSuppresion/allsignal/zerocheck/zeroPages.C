// zeroPages.C (allsignal/zerocheck, 2026-11-17): camera pages for fits where K had NO pixel to be measured on (batch R7 = model 1201fe87,
// read from the event's pixels.txt - no model run). MakeCamera look (PrettyCamera.h, event-plots skill): raw amplitude per pixel (pedestal
// mean 0-99 minus the lowest sample of 230-250, ADC; pixels.txt column 11), sky up, night horizon, red SIAB lines.
// Marks: every primary = small solid box (black + white); mode "siab S": SIAB S outlined thick; mode "prov Q Sin": the SIAB already
// fitted (Sin) outlined thick solid, the quadrant's other SIABs with primaries (still waiting for their own fit) thick dashed.
// Input rows: "<event dir> <mode> <args...>"; pages -> <outdir>/page_NNN.png/.pdf.
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "PrettyCamera.h"
#include "TBox.h"
#include "TLatex.h"
#include "TStyle.h"
#include "TSystem.h"
#include <fstream>
#include <sstream>
#include <set>
namespace zp {
  void Cell(int q, double& cx, double& cy){ int x, y; IPlotTools::FindBin(q, &x, &y); cx = 15 - x; cy = 15 - y; }   // sky-up centre
  void Outline(double x0, double y0, double x1, double y1, int style, int w){ TBox* a = new TBox(x0, y0, x1, y1); a->SetFillStyle(0); a->SetLineColor(kBlack); a->SetLineWidth(w + 4); a->SetLineStyle(style); a->Draw();
    TBox* b = new TBox(x0, y0, x1, y1); b->SetFillStyle(0); b->SetLineColor(kWhite); b->SetLineWidth(w); b->SetLineStyle(style); b->Draw(); }
  void SiabBox(int s, int style){ double x0 = 99, x1 = -99, y0 = 99, y1 = -99; for(int q = 16*s; q < 16*s + 16; q++){ double cx, cy; Cell(q, cx, cy);
    x0 = std::min(x0, cx); x1 = std::max(x1, cx); y0 = std::min(y0, cy); y1 = std::max(y1, cy); }
    if(style == 1){ Outline(x0 - 0.5, y0 - 0.5, x1 + 0.5, y1 + 0.5, 1, 3); return; }
    // waiting SIAB: one black long-dash line, inset so it does not sit on the solid box of a neighbour (dashes vanish under a 2-colour line)
    TBox* d = new TBox(x0 - 0.38, y0 - 0.38, x1 + 0.38, y1 + 0.38); d->SetFillStyle(0); d->SetLineColor(kBlack); d->SetLineWidth(5); d->SetLineStyle(9); d->Draw(); }
}
void zeroPages(const char* list, const char* outdir){
  using namespace zp; gStyle->SetOptStat(0); gSystem->mkdir(outdir, kTRUE);
  TCanvas* c = PrettyCamera::Canvas("c"); int nPages = 0;
  std::ifstream in(list); std::string l;
  while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string dir, mode; ss >> dir >> mode; int a1 = -1, a2 = -1; ss >> a1 >> a2;
    std::ifstream px((dir + "/pixels.txt").c_str()); if(!px){ printf("no %s/pixels.txt\n", dir.c_str()); continue; }
    std::vector<double> amp(256, 0); std::vector<int> role(256, -1), sat(256, 0); std::set<int> srcSiabs; std::string pl; double zmin = 0;
    while(std::getline(px, pl)){ if(pl.empty() || pl[0] == '#') continue; std::istringstream ps(pl); int p, s, q, ord, rd, nf, st; std::string r; double ped, noise, raw;
      ps >> p >> s >> q >> r >> ord >> rd >> nf >> st >> ped >> noise >> raw; amp[p] = raw; sat[p] = st; role[p] = (r == "source") ? 0 : 1; if(r == "source") srcSiabs.insert(s); zmin = std::min(zmin, raw); }
    TH2F* raw = PrettyCamera::NewCamera(Form("raw%d", nPages)); for(int q = 0; q < 256; q++){ int x, y; IPlotTools::FindBin(q, &x, &y); raw->SetBinContent(x + 1, y + 1, amp[q]); }
    const std::string label = gSystem->BaseName(dir.c_str()); const std::string ev = label.substr(6);   // event_<night>_<hhmmss>_<file>_E<n>
    c->Clear(); c->cd(); TH2F* h = PrettyCamera::SkyUp(raw, Form("su%d", nPages)); PrettyCamera::Style(h, "raw amplitude, samples 230-250 (ADC)", 10*floor(zmin/10));
    PrettyCamera::Draw(h, PrettyCamera::DataHorizonY(atoi(ev.substr(0, 8).c_str())));
    for(int q = 0; q < 256; q++) if(role[q] == 0){ double cx, cy; Cell(q, cx, cy); Outline(cx - 0.4, cy - 0.4, cx + 0.4, cy + 0.4, 1, 2); }
    std::string l1, l2;
    if(mode == "siab"){ SiabBox(a1, 1); int prim = -1; for(int q = 16*a1; q < 16*a1 + 16; q++) if(role[q] == 0) prim = q;
      l1 = Form("%s  -  SIAB %d: K_S had no pixel to be measured on", ev.c_str(), a1);
      l2 = Form("thick box = SIAB %d, its only primary P%d is saturated (%.0f ADC); small boxes = all primaries", a1, prim, amp[prim]); }
    else { SiabBox(a2, 1); std::string waiting; for(int s : srcSiabs){ if(s == a2) continue; int qx = 0; double cx, cy; Cell(16*s, cx, cy); (void)qx;
        // same quadrant as a2?
        double ax, ay; Cell(16*a2, ax, ay); if((int)(cx/8) == (int)(ax/8) && (int)(cy/8) == (int)(ay/8)){ SiabBox(s, 2); waiting += (waiting.empty() ? "" : ", ") + std::to_string(s); } }
      l1 = Form("%s  -  quadrant %d: provisional K_Q had no pixel to be measured on", ev.c_str(), a1);
      l2 = Form("black-white box = S%d, fitted first; plain black = S%s, with primaries, waiting (left out); small boxes = primaries", a2, waiting.c_str()); }
    gPad->Update(); c->cd(); TLatex tx; tx.SetNDC(); tx.SetTextFont(42); tx.SetTextSize(0.026); tx.DrawLatex(0.03, 0.965, l1.c_str()); tx.DrawLatex(0.03, 0.925, l2.c_str());
    nPages++; c->SaveAs(Form("%s/page_%03d.png", outdir, nPages)); c->SaveAs(Form("%s/page_%03d.pdf", outdir, nPages)); printf("page %d: %s | %s\n", nPages, l1.c_str(), l2.c_str()); }
}
