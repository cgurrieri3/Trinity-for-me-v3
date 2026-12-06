// CameraLayout.C (allsignal/Writeup, 2026-11-17) - the camera map of the note (Section 1.1, Fig. "camera"): where the pixels,
// SIABs and quadrants are, and which pixels receive the crosstalk of one source pixel.
// Pixel positions and quadrants come from the model itself (xtr::CamBin, xtr::QuadOf in ../CrosstalkRemoval.h = the sky-up camera
// bin of the camera pages), so the map is what the code uses, not a drawing.
//   figures/CameraLayout_siabs.pdf/.png      (a) the 16 SIABs (number + pixel range) inside the 4 quadrants
//   figures/CameraLayout_receivers.pdf/.png  (b) one source pixel (default P157), its SIAB mates, the rest of its quadrant, the others
//   build/camera_layout.txt                  the checks below + counts (read by make_numbers.sh)
// Checks (each printed; any failure -> exit code 1 and no figures): every camera cell holds exactly one pixel; every SIAB is a 4 x 4
// square inside one quadrant; every quadrant is an 8 x 8 corner holding 4 SIABs; receivers of the source = 15 mates + 48 quadrant pixels.
// Run (ROOT container, ExACT loaded): see make_writeup.sh step 3b.
#include "../CrosstalkRemoval.h"
#include "TCanvas.h"
#include "TBox.h"
#include "TLine.h"
#include "TLatex.h"
#include "TStyle.h"
#include "TColor.h"
#include "TSystem.h"
#include <cstdio>
#include <set>

namespace camlay {
  // quadrant tints: palette slots 1-4 (blue, orange, aqua, yellow) mixed with 78 % white, so text on them stays readable
  const char* kQuadHex[4]  = {"#2a78d6", "#eb6834", "#1baf7a", "#eda100"};
  // one source's receivers: one blue ramp, dark = strong (source, mates, rest of quadrant, none)
  const char* kRoleHex[4]  = {"#0d366b", "#3987e5", "#b7d3f6", "#ffffff"};
  int Tint(const char* hex, double w){ int c = TColor::GetColor(hex); TColor* k = gROOT->GetColor(c);
    return TColor::GetColor((float)(k->GetRed()*(1-w) + w), (float)(k->GetGreen()*(1-w) + w), (float)(k->GetBlue()*(1-w) + w)); }
  void Grid(int pix[16][16]){ for(int y = 0; y < 16; y++) for(int x = 0; x < 16; x++) pix[y][x] = -1;
    for(int p = 0; p < xtr::NPIX; p++){ int x, y; xtr::CamBin(p, x, y); pix[y][x] = (pix[y][x] < 0) ? p : -2; } }
  void Line(double x1, double y1, double x2, double y2, int w, int col = kBlack, int st = 1){
    TLine* l = new TLine(x1, y1, x2, y2); l->SetLineWidth(w); l->SetLineColor(col); l->SetLineStyle(st); l->Draw(); }
  TLatex* Text(double x, double y, const char* s, double size, int align = 22, int col = kBlack, int font = 42){
    TLatex* t = new TLatex(x, y, s); t->SetTextSize(size); t->SetTextAlign(align); t->SetTextColor(col); t->SetTextFont(font); t->Draw(); return t; }
  // the borders: pixels (thin grey), SIABs (black), quadrants (thick black); column / row numbers outside the grid
  // ts = text size of the column / row numbers (NDC of the canvas height), titles 1.2 x that
  void Borders(bool pixels, double ts){
    if(pixels) for(int i = 1; i < 16; i++){ if(i % 4 == 0) continue; Line(i, 0, i, 16, 1, kGray+1); Line(0, i, 16, i, 1, kGray+1); }
    for(int i = 0; i <= 16; i += 4){ int w = (i % 8 == 0) ? 5 : 2; Line(i, 0, i, 16, w); Line(0, i, 16, i, w); }
    for(int i = 0; i < 16; i++){ Text(i + 0.5, -0.5, Form("%d", i), ts, 22, kGray+2); Text(-0.55, i + 0.5, Form("%d", i), ts, 22, kGray+2); }
    Text(8, -1.3, "camera column x", 1.2*ts); TLatex* t = Text(-1.45, 8, "camera row y", 1.2*ts); t->SetTextAngle(90); }
}

void CameraLayout(int source = 157, const char* figdir = "figures", const char* txt = "build/camera_layout.txt"){
  using namespace camlay;
  gStyle->SetLineScalePS(0.6);
  FILE* fo = fopen(txt, "w"); if(!fo){ printf("CameraLayout: cannot write %s\n", txt); gSystem->Exit(1); }
  auto out = [&](const char* s){ printf("%s\n", s); fprintf(fo, "%s\n", s); };
  int pix[16][16]; Grid(pix); int nbad = 0;
  // ---- checks ----
  int nfilled = 0; for(int y = 0; y < 16; y++) for(int x = 0; x < 16; x++) if(pix[y][x] >= 0) nfilled++; else nbad++;
  out(Form("camera cells %d x %d, cells with exactly one pixel %d of %d", 16, 16, nfilled, 16*16));
  int nsq = 0;
  for(int s = 0; s < xtr::NSIAB; s++){ int x0 = 99, x1 = -1, y0 = 99, y1 = -1; std::set<int> q;
    for(int k = 0; k < xtr::PPS; k++){ int p = s*xtr::PPS + k, x, y; xtr::CamBin(p, x, y);
      x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); q.insert(xtr::QuadOf(p)); }
    bool ok = (x1 - x0 == 3 && y1 - y0 == 3 && q.size() == 1); nsq += ok; if(!ok) nbad++;
    out(Form("SIAB %2d pixels %3d-%3d columns %2d-%2d rows %2d-%2d quadrant %d %s", s, s*xtr::PPS, s*xtr::PPS + xtr::PPS - 1,
             x0, x1, y0, y1, *q.begin(), ok ? "4x4 ok" : "NOT a 4x4 square in one quadrant")); }
  out(Form("SIABs that are a 4x4 square inside one quadrant %d of %d", nsq, xtr::NSIAB));
  int nqok = 0;
  for(int Q = 0; Q < 4; Q++){ std::set<int> sib; int n = 0, x0 = 99, x1 = -1, y0 = 99, y1 = -1;
    for(int p = 0; p < xtr::NPIX; p++) if(xtr::QuadOf(p) == Q){ int x, y; xtr::CamBin(p, x, y); n++; sib.insert(p/xtr::PPS);
      x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    std::string l; for(int s : sib) l += Form(" %d", s);
    bool ok = (n == 64 && sib.size() == 4 && x1 - x0 == 7 && y1 - y0 == 7); nqok += ok; if(!ok) nbad++;
    out(Form("quadrant %d pixels %d columns %d-%d rows %d-%d SIABs%s %s", Q, n, x0, x1, y0, y1, l.c_str(), ok ? "ok" : "NOT ok")); }
  out(Form("quadrants that are an 8x8 corner with 4 SIABs %d of 4", nqok));
  // roles for the source (= the library's receivers, library/ACCESS.md "Pixels": mates = same pixel/16, quadrant = same x/8 and y/8)
  int role[256], nrole[4] = {0, 0, 0, 0};
  for(int p = 0; p < xtr::NPIX; p++){ role[p] = (p == source) ? 0 : (p/xtr::PPS == source/xtr::PPS) ? 1 : (xtr::QuadOf(p) == xtr::QuadOf(source)) ? 2 : 3; nrole[role[p]]++; }
  out(Form("source P%d SIAB %d quadrant %d: mates %d, rest of quadrant %d, other quadrants %d", source, source/xtr::PPS, xtr::QuadOf(source), nrole[1], nrole[2], nrole[3]));
  if(nrole[1] != 15 || nrole[2] != 48) nbad++;
  out(Form("checks failed %d", nbad)); fclose(fo);
  if(nbad){ printf("CameraLayout: %d checks failed - no figures written\n", nbad); gSystem->Exit(1); }

  // ---- (a) SIABs and quadrants ----
  TCanvas* ca = new TCanvas("ca", "", 900, 900); ca->Range(-2.1, -2.9, 16.4, 17.1);
  for(int Q = 0; Q < 4; Q++){ int qx = Q % 2, qy = Q / 2; TBox* b = new TBox(8*qx, 8*qy, 8*qx + 8, 8*qy + 8); b->SetFillColor(Tint(kQuadHex[Q], 0.78)); b->Draw(); }
  for(int s = 0; s < xtr::NSIAB; s++){ int x, y; xtr::CamBin(s*xtr::PPS, x, y); double cx = 4*(x/4) + 2, cy = 4*(y/4) + 2;
    Text(cx, cy + 0.6, Form("SIAB %d", s), 0.044, 22, kBlack, 62);
    Text(cx, cy - 0.65, Form("pixels %d-%d", s*xtr::PPS, s*xtr::PPS + xtr::PPS - 1), 0.032, 22, kGray+3); }
  Borders(false, 0.032);
  // quadrant names outside the grid, above (quadrants 2, 3) or below (0, 1) their corner - never on the data
  for(int Q = 0; Q < 4; Q++){ int qx = Q % 2, qy = Q / 2; Text(8*qx + 4, qy ? 16.55 : -2.35, Form("quadrant %d", Q), 0.044, 22, kBlack, 62); }
  ca->Print(Form("%s/CameraLayout_siabs.pdf", figdir)); ca->Print(Form("%s/CameraLayout_siabs.png", figdir));

  // ---- (b) one source and its receivers ----
  TCanvas* cb = new TCanvas("cb", "", 900, 1180); cb->Range(-2.1, -7.6, 16.4, 16.4);
  for(int y = 0; y < 16; y++) for(int x = 0; x < 16; x++){ int p = pix[y][x], r = role[p];
    TBox* b = new TBox(x, y, x + 1, y + 1); b->SetFillColor(TColor::GetColor(kRoleHex[r])); b->Draw();
    Text(x + 0.5, y + 0.5, Form("%d", p), 0.021, 22, r == 0 ? kWhite : (r == 3 ? kGray+1 : kBlack), r == 0 ? 62 : 42); }
  Borders(true, 0.026);
  // legend under the grid (outside the data), one row per role
  const std::string lab[4] = {Form("source pixel %d", source), Form("its %d SIAB mates (SIAB %d)", nrole[1], source/xtr::PPS),
                              Form("the other %d pixels of quadrant %d", nrole[2], xtr::QuadOf(source)), Form("the %d pixels of the other quadrants", nrole[3])};
  for(int r = 0; r < 4; r++){ const double x0 = 0.0, y0 = -3.0 - 1.15*r;
    TBox* b = new TBox(x0, y0, x0 + 0.9, y0 + 0.9); b->SetFillColor(TColor::GetColor(kRoleHex[r])); b->Draw();
    TBox* e = new TBox(x0, y0, x0 + 0.9, y0 + 0.9); e->SetFillStyle(0); e->SetLineColor(kBlack); e->SetLineWidth(1); e->Draw();
    Text(x0 + 1.3, y0 + 0.45, lab[r].c_str(), 0.030, 12); }
  cb->Print(Form("%s/CameraLayout_receivers.pdf", figdir)); cb->Print(Form("%s/CameraLayout_receivers.png", figdir));
}
