// =====================================================================================
//  decision_flat_traces.C  (crosstalkremoval Phase 4, Step 1 decision pages, new 2026-11-04)
//  Your questions "what is a flat channel?" / "show me traces of flat channels": the raw traces themselves.
//  Two saturated P157 events three nights apart: image 0049 (2025-04-30 E18, in the "20 flat channels" state) and image 0048
//  (2025-04-27 E35, normal). Every trace is drawn minus its own median, so all channels share one y axis.
//    top left    flat-state event: the 20 channels (P6 P9 P38 ... P244), whole record
//    top right   normal event: the same 20 channels
//    bottom left flat-state event: the 20 channels, samples 0-30 (the first sample sits ~40 ADC off; the rest is flat)
//    bottom right flat-state event: 6 OTHER channels (P7 = P6's neighbour, P156 and P201 = crosstalk receivers of P157,
//                P0, P100, P250): they are normal, so the state is the 20 channels, not the whole camera
//  Output decisionplots/flat_noise/flat_traces.png.  Usage: root -l -b -q 'decisionplots/decision_flat_traces.C+'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include "decision_common.h"
#include <TCanvas.h>
#include <TPad.h>
#include <TH1F.h>
#include <TGraph.h>
#include <TStyle.h>
#include <algorithm>
using namespace dc;
namespace {
  double Median(const std::vector<Int_t>& t){ std::vector<Int_t> v(t); std::nth_element(v.begin(), v.begin() + v.size()/2, v.end()); return v[v.size()/2]; }
  void Panel(const RawEvent& R, const std::vector<int>& px, int n0, int n1, double lo, double hi, const char* title, const char* name){
    TH1F* fr = new TH1F(name, "", 10, n0, n1); fr->SetMinimum(lo); fr->SetMaximum(hi);
    fr->GetXaxis()->SetTitle("sample (10 ns each)"); fr->GetYaxis()->SetTitle("raw - its median [ADC]");
    fr->GetXaxis()->SetTitleSize(0.045); fr->GetYaxis()->SetTitleSize(0.045); fr->Draw("AXIS");
    for(size_t i = 0; i < px.size(); i++){ const auto& tr = R.tr[px[i]]; const double m = Median(tr); std::vector<double> x, y;
      for(int n = n0; n <= n1; n++){ x.push_back(n); y.push_back(tr[n] - m); }
      TGraph* g = new TGraph(x.size(), x.data(), y.data()); g->SetLineColor(TColor::GetColorPalette(i*254/std::max<size_t>(1, px.size()-1))); g->SetLineWidth(2); g->Draw("L"); }
    Text(0.10, 0.93, title, 0.042); }
}

void decision_flat_traces()
{
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird);
  RawReader rr;
  RawEvent F = rr.get("Merged_CoBo0_AsAd0_2025-04-30T06:43:06.379_0000.root", "20250430", 18);
  RawEvent N = rr.get("Merged_CoBo0_AsAd0_2025-04-27T10:31:15.635_0000.root", "20250427", 35);
  if(!F.ok || !N.ok){ printf("raw event not readable\n"); return; }
  std::vector<int> flat(kFlat, kFlat + 20), other = {7, 156, 201, 0, 100, 250};
  auto rmsOf = [](const RawEvent& R, const std::vector<int>& px, int a, int b){ double s = 0; for(int p : px) s += Rms(R.tr[p], a, b, Mean(R.tr[p], a, b)); return s/px.size(); };
  TCanvas c("c", "", 2000, 1300); c.Divide(2, 2);
  c.cd(1); gPad->SetMargin(0.09, 0.03, 0.10, 0.10);
  Panel(F, flat, 0, 511, -150, 150, Form("FLAT-STATE event (P157 image 0049, 2025-04-30 E18): the 20 channels. Mean rms, samples 1-511: %.1f ADC", rmsOf(F, flat, 1, 511)), "p1");
  c.cd(2); gPad->SetMargin(0.09, 0.03, 0.10, 0.10);
  Panel(N, flat, 0, 511, -150, 150, Form("NORMAL event (P157 image 0048, 2025-04-27 E35): the same 20 channels. Mean rms: %.1f ADC", rmsOf(N, flat, 1, 511)), "p2");
  c.cd(3); gPad->SetMargin(0.09, 0.03, 0.10, 0.10);
  Panel(F, flat, 0, 30, -60, 20, "FLAT-STATE event, the 20 channels, samples 0-30: only the first sample is off (~ -40 ADC)", "p3");
  c.cd(4); gPad->SetMargin(0.09, 0.03, 0.10, 0.10);
  Panel(F, other, 0, 511, -400, 250, Form("FLAT-STATE event: 6 OTHER channels (P7, P156, P201, P0, P100, P250) are normal. Mean rms: %.1f ADC", rmsOf(F, other, 1, 511)), "p4");
  c.SaveAs("decisionplots/flat_noise/flat_traces.png");
}
