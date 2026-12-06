// plotEdge.C (2026-11-23): the template edge artefact, 3 pages, one plot per page, legends outside the data.
//   p1 raw traces: mean (pedestal(0-99) - raw(n)) over pixels, quiet SIABs vs next to a bright mate  (startDip_20241023_0432.txt part 1)
//   p2 library template P164 -> P165, case 1 (per ADC of A), u = -2500..600 ns; band = where a receiver's sample 0 lands (u = -t0, t0 = 2300-2500 ns)
//   p3 corrected file: mean (stored - raw)(n) over changed non-primary pixels, by primaries in the entry (startDip part 2)
#include <TCanvas.h>
#include <TGraph.h>
#include <TLegend.h>
#include <TBox.h>
#include <TH1F.h>
#include <TLine.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
void plotEdge(const char* dip = "startDip_20241023_0432.txt", const char* tmpl = "template_P164_P165.txt", const char* out = "EdgeArtefact.pdf"){
  std::ifstream f(dip); std::string l; int part = 0; std::vector<double> n1, q, b, n3, g0, g1, g2;
  while(std::getline(f, l)){ if(l.rfind("# (1)", 0) == 0) part = 1; if(l.rfind("# (2)", 0) == 0) part = 2; if(l.empty() || l[0] == '#' || l[0] == '(') continue;
    std::istringstream s(l); std::string w; s >> w; if(w == "ped") continue; double n = std::stod(w);
    if(part == 1){ double x, y; s >> x >> y; n1.push_back(n); q.push_back(x); b.push_back(y); }
    if(part == 2){ double x, y, z; s >> x >> y >> z; n3.push_back(n); g0.push_back(x); g1.push_back(y); g2.push_back(z); } }
  std::ifstream ft(tmpl); std::vector<double> u, t; double a, c, e; while(ft >> a >> c >> e){ u.push_back(a); t.push_back(c); }
  TCanvas cv("cv", "", 1100, 700); cv.SetRightMargin(0.27); cv.SetLeftMargin(0.11); cv.SetGrid(); cv.Print(TString(out) + "[");
  auto Leg = [](){ TLegend* L = new TLegend(0.74, 0.55, 0.99, 0.90); L->SetBorderSize(0); L->SetFillStyle(0); L->SetTextSize(0.027); return L; };
  // p1
  TH1F f1("f1", "Raw traces, 20241023 04:32:12 file: the first sample sits below the pedestal;sample n (10 ns);pedestal(0-99) #minus raw(n)  [ADC]", 1, -0.5, 29.5);
  f1.SetMinimum(-5); f1.SetMaximum(50); f1.SetStats(0); f1.Draw();
  TGraph G1(n1.size(), n1.data(), q.data()), G2(n1.size(), n1.data(), b.data());
  G1.SetMarkerStyle(20); G1.SetMarkerColor(kBlue+1); G1.SetLineColor(kBlue+1); G2.SetMarkerStyle(24); G2.SetMarkerColor(kRed+1); G2.SetLineColor(kRed+1);
  G1.Draw("LP same"); G2.Draw("LP same");
  TLegend* L1 = Leg(); L1->SetHeader("mean over pixel traces"); L1->AddEntry(&G1, "quiet SIAB (all < 100 ADC)", "lp"); L1->AddEntry(&G2, "mate > 500 ADC", "lp"); L1->Draw();
  cv.Print(out);
  // p2
  TH1F f2("f2", "Library template P164 #rightarrow P165, case 1 (A < 1500 ADC);u = t #minus t_{0} of the source  [ns];template  [per ADC of A]", 1, -2500, 600);
  f2.SetMinimum(-0.08); f2.SetMaximum(0.17); f2.SetStats(0); f2.Draw();
  TBox band(-2500, -0.08, -2300, 0.17); band.SetFillColorAlpha(kOrange, 0.35); band.Draw();
  TGraph G3(u.size(), u.data(), t.data()); G3.SetLineColor(kBlack); G3.SetLineWidth(2); G3.Draw("L same");
  TLine z(-2500, 0, 600, 0); z.SetLineStyle(2); z.Draw(); f2.Draw("axis same");
  TLegend* L2 = Leg(); L2->AddEntry(&G3, "template T(u)", "l"); L2->AddEntry(&band, "receiver sample 0", "f"); L2->AddEntry((TObject*)0, "(u = #minust_{0}, 2300-2500 ns)", ""); L2->Draw();
  cv.Print(out);
  // p3
  TH1F f3("f3", "Corrected file (TestDay_cleanprim) #minus raw, changed non-primary pixels;sample n (10 ns);stored #minus raw  [ADC]", 1, -0.5, 29.5);
  f3.SetMinimum(-1); f3.SetMaximum(23); f3.SetStats(0); f3.Draw();
  TGraph H0(n3.size(), n3.data(), g0.data()), H1(n3.size(), n3.data(), g1.data()), H2(n3.size(), n3.data(), g2.data());
  int col[3] = {kGreen+2, kBlue+1, kMagenta+1}; TGraph* H[3] = {&H0, &H1, &H2};
  for(int k = 0; k < 3; k++){ H[k]->SetMarkerStyle(20 + k); H[k]->SetMarkerColor(col[k]); H[k]->SetLineColor(col[k]); H[k]->Draw("LP same"); }
  TLegend* L3 = Leg(); L3->SetHeader("primaries in the entry"); L3->AddEntry(&H0, "1-4  (276 entries)", "lp"); L3->AddEntry(&H1, "5-19  (30 entries)", "lp"); L3->AddEntry(&H2, "20-63  (5 entries)", "lp"); L3->Draw();
  cv.Print(out); cv.Print(TString(out) + "]");
}
