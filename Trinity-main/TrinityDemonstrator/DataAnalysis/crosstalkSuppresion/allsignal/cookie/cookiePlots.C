// cookiePlots.C (allsignal/cookie, 2026-11-20) - camera pages of a sample of "cookie" events (DECISIONS 108) to check the cookie rule by eye.
// Input: candidates.txt (make_candidates.sh: night file entry, shuffled, nights round-robin). Every candidate is read and MEASURED again here;
// it is taken when >= 15 of the 20 cookie channels have rms < 3 ADC in samples 150-219 (the rule), into one of two groups until each is full:
//   flash     camera median raw amplitude > 300 ADC (litCheck.C's flash-like) - the cookie shows as dark chips in a lit camera
//   no flash  everything else (cosmic / empty triggers)              - no light, so only the rms map shows the 20 flat channels
// Per event two pages in the MakeCamera look (PrettyCamera.h, sky up, horizon, SIAB lines), the 20 cookie channels outlined on both:
//   amp  raw amplitude = pedestal (mean of samples 0-99) - min of samples 230-250 (ADC)
//   rms  rms of samples 150-219 (ADC) - the detection quantity; < 3 ADC = flat. Colour scale capped at kRmsCap (20 ADC) so a flat channel is
//        always dark against normal ones, even when one noisy SIAB reaches ~1000 ADC (20250417 E9)
// Writes <outdir>/page_NNN.png/.pdf, pages.txt (page -> event, kind), events.txt (per event: group, n20, chips, other, median, ...).
// cout: CHECK line per event (n20, chips, other dark pixels, median), and every candidate that fails the rule on re-measuring (should be none).
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "PrettyCamera.h"
#include "TFile.h"
#include "TTree.h"
#include "TCanvas.h"
#include "TH2F.h"
#include "TBox.h"
#include "TLatex.h"
#include "TStyle.h"
#include "TSystem.h"
#include "IEvent.h"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace cp {
  const int    kPixels = 256, kSamples = 512;
  const int    kCh20[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};   // scanAllSignal.C:100
  const double kFlatADC = 3, kFlashMed = 300, kChipFrac = 0.2;
  const int    kStateMin = 15;
  const double kRmsCap = 20;   // rms page colour scale top (ADC)
  const char*  kData = "/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output";
  double Rms(const std::vector<Int_t>& t, int a, int b){ double m = 0, q = 0; for(int n = a; n <= b; n++) m += t[n]; m /= (b - a + 1);
    for(int n = a; n <= b; n++) q += (t[n]-m)*(t[n]-m); return sqrt(q/(b - a + 1)); }
  TLatex* Text(double x, double y, const char* s, double size){ TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextAlign(12); t->SetTextFont(42); t->Draw(); return t; }
  TH2F* RawCamera(const char* name, const std::vector<double>& v, const std::vector<char>& present){   // raw layout (FindBin + 1), as plotFlat.C
    TH2F* h = PrettyCamera::NewCamera(name);
    for(int q = 0; q < kPixels; q++){ if(!present[q]) continue; int x, y; IPlotTools::FindBin(q, &x, &y); h->SetBinContent(x + 1, y + 1, v[q]); }
    return h; }
  void SkyUpXY(int q, double& cx, double& cy){ int x, y; IPlotTools::FindBin(q, &x, &y); cx = 15 - x; cy = 15 - y; }
}

// one camera page: MakeCamera look + the 20 cookie channels outlined (black + white, shows on any colour) + two label lines
void CookiePage(TCanvas* c, int night, const std::string& line1, const std::string& line2, const char* ztitle,
                const std::vector<double>& v, double zmin, const std::vector<char>& present, double zoff, double zmax = -1){
  using namespace cp; c->Clear(); c->cd();
  TH2F* raw = RawCamera(Form("raw_%p_%d", (void*)&v, rand()), v, present);
  TH2F* h = PrettyCamera::SkyUp(raw, Form("su_%p_%d", (void*)&v, rand())); delete raw;
  PrettyCamera::Style(h, ztitle, zmin);
  h->GetZaxis()->SetTitleOffset(zoff); if(zoff != 1.4) h->GetZaxis()->SetLabelSize(0.027);
  if(zmax > zmin) h->SetMaximum(zmax);   // capped scale: pixels above it get the top colour
  PrettyCamera::Draw(h, PrettyCamera::DataHorizonY(night));
  for(int q : kCh20){ double cx, cy; SkyUpXY(q, cx, cy);
    TBox* b1 = new TBox(cx - 0.42, cy - 0.42, cx + 0.42, cy + 0.42); b1->SetFillStyle(0); b1->SetLineColor(kBlack); b1->SetLineWidth(6); b1->Draw();
    TBox* b2 = new TBox(cx - 0.42, cy - 0.42, cx + 0.42, cy + 0.42); b2->SetFillStyle(0); b2->SetLineColor(kWhite); b2->SetLineWidth(2); b2->Draw(); }
  gPad->Update(); c->cd();
  Text(0.10, 0.965, line1.c_str(), 0.026); Text(0.10, 0.925, line2.c_str(), line2.size() > 95 ? 0.021 : 0.026);
}

void cookiePlots(const char* list, const char* outdir, int nFlashWant = 50, int nOtherWant = 50){
  using namespace cp; gStyle->SetOptStat(0); gStyle->SetLineScalePS(0.6); srand(1);
  gSystem->mkdir(outdir, kTRUE);
  std::ifstream in(list); std::string l; std::vector<std::vector<std::string>> rows;
  while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::vector<std::string> w; std::string s; while(ss >> s) w.push_back(s); if(w.size() >= 3) rows.push_back(w); }
  std::ofstream idx(Form("%s/pages.txt", outdir)), evf(Form("%s/events.txt", outdir));
  idx << "# page event night file entry kind   (kind amp / rms150) - cookiePlots.C\n";
  evf << "# event group night file entry n20 n20ped chips other camera_median_amp other_dark_pixels(<0.2 x median, not in the 20; flashes) rms20_lo rms20_med rms20_hi others_rms_lo others_flat"
         "   (rms20 = the 20 channels' rms in samples 150-219, ADC; others = the other 236 pixels: lowest rms there, and how many < 3 ADC) - cookiePlots.C\n";
  TCanvas* cc = PrettyCamera::Canvas("cc");
  int nFlash = 0, nOther = 0, nPages = 0, nEvent = 0, nRead = 0, nFail = 0;
  for(auto& w : rows){
    if(nFlash >= nFlashWant && nOther >= nOtherWant) break;
    const std::string night = w[0], file = w[1]; const Long64_t entry = atoll(w[2].c_str());
    TFile* f = TFile::Open(Form("%s/%s/%s", kData, night.c_str(), file.c_str())); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
    if(!t || entry >= t->GetEntries()){ printf("cookiePlots: cannot read %s %s E%lld\n", night.c_str(), file.c_str(), entry); if(f) f->Close(); continue; }
    IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(entry); nRead++;
    std::vector<std::vector<Int_t>> tr(kPixels); std::vector<double> amp(kPixels, 0), rms150(kPixels, 0), rms0(kPixels, 0), a; std::vector<char> present(kPixels, 0);
    for(int q = 0; q < kPixels; q++){ tr[q] = ev->GetSignalValue(q); if((int)tr[q].size() < kSamples) continue; present[q] = 1;
      double p = 0; for(int n = 0; n < 100; n++) p += tr[q][n]; p /= 100;
      amp[q] = p - *std::min_element(tr[q].begin() + 230, tr[q].begin() + 251); a.push_back(amp[q]); rms150[q] = Rms(tr[q], 150, 219); rms0[q] = Rms(tr[q], 0, 99); }
    std::sort(a.begin(), a.end()); const double med = a.empty() ? 0 : a[a.size()/2];
    int n20 = 0, n20ped = 0; std::vector<double> r20; for(int q : kCh20) if(present[q]){ if(rms150[q] < kFlatADC) n20++; if(rms0[q] < kFlatADC) n20ped++; r20.push_back(rms150[q]); }
    std::sort(r20.begin(), r20.end());   // the 20 channels' rms in 150-219: lowest, median, highest
    double rOtherLo = 1e9; int nOtherFlat = 0;   // the other 236 pixels: lowest rms in 150-219, and how many are flat there
    for(int q = 0; q < kPixels; q++) if(present[q] && std::find(kCh20, kCh20 + 20, q) == kCh20 + 20){ rOtherLo = std::min(rOtherLo, rms150[q]); if(rms150[q] < kFlatADC) nOtherFlat++; }
    const double r20lo = r20.empty() ? -1 : r20.front(), r20med = r20.empty() ? -1 : r20[r20.size()/2], r20hi = r20.empty() ? -1 : r20.back();
    const bool flash = med > kFlashMed;
    int chips = -1, other = -1; std::string otherList = "-";
    if(flash){ chips = 0; other = 0; otherList = ""; for(int q = 0; q < kPixels; q++){ if(!present[q] || amp[q] >= kChipFrac*med) continue;
        if(std::find(kCh20, kCh20 + 20, q) != kCh20 + 20) chips++; else { other++; otherList += (otherList.empty() ? "" : ",") + std::to_string(q); } }
      if(otherList.empty()) otherList = "-"; }
    if(n20 < kStateMin){ nFail++; printf("  FAIL %s %s E%lld: n20 %d < 15 on re-measuring (flat scan said >= 15)\n", night.c_str(), file.c_str(), entry, n20); delete ev; f->Close(); delete f; continue; }
    if((flash && nFlash >= nFlashWant) || (!flash && nOther >= nOtherWant)){ delete ev; f->Close(); delete f; continue; }
    (flash ? nFlash : nOther)++; nEvent++;
    const std::string stem = file.substr(0, file.size() - 5), shortTag = night + "  " + stem.substr(stem.find('T') + 1, 8) + "  E" + std::to_string(entry);
    const std::string grp = flash ? "flash" : "noflash";
    printf("  CHECK event %d %s %s %s E%lld n20 %d n20ped %d chips %d other %d median %.0f other_dark %s rms20_150 %.2f %.2f %.2f others_lo %.2f others_flat %d\n", nEvent, grp.c_str(), night.c_str(), file.c_str(), entry, n20, n20ped, chips, other, med, otherList.c_str(), r20lo, r20med, r20hi, rOtherLo, nOtherFlat);
    evf << nEvent << " " << grp << " " << night << " " << file << " " << entry << " " << n20 << " " << n20ped << " " << chips << " " << other << " " << Form("%.0f", med) << " " << otherList
        << Form(" %.2f %.2f %.2f %.2f %d", r20lo, r20med, r20hi, rOtherLo, nOtherFlat) << "\n";
    const std::string l2a = flash ? Form("boxes = the 20 cookie channels: %d of them below 0.2 x median; other pixels below: %d", chips, other)
                                  : Form("boxes = the 20 cookie channels; not a flash (camera median %.0f ADC)", med);
    const std::string l2b = Form("boxes = the 20 cookie channels: %d of them flat (rms < 3 ADC) here", n20);
    double amin = a.empty() ? 0 : a.front();
    CookiePage(cc, atoi(night.c_str()), "raw amplitude = pedestal - min of 230-250 (ADC)  -  " + shortTag, l2a, "raw amplitude (ADC)", amp, 10*floor((amin - 10)/10), present, 1.55);
    nPages++; cc->SaveAs(Form("%s/page_%03d.png", outdir, nPages)); cc->SaveAs(Form("%s/page_%03d.pdf", outdir, nPages));
    idx << nPages << " " << nEvent << " " << night << " " << file << " " << entry << " amp\n";
    CookiePage(cc, atoi(night.c_str()), "rms of samples 150-219 (ADC, colour scale capped at 20)  -  " + shortTag, l2b, "rms of samples 150-219 (ADC)", rms150, -0.5, present, 1.4, kRmsCap);
    nPages++; cc->SaveAs(Form("%s/page_%03d.png", outdir, nPages)); cc->SaveAs(Form("%s/page_%03d.pdf", outdir, nPages));
    idx << nPages << " " << nEvent << " " << night << " " << file << " " << entry << " rms150\n";
    delete ev; f->Close(); delete f;
  }
  printf("cookiePlots: %d candidates read, %d failed the rule on re-measuring; %d flash + %d no-flash events, %d pages -> %s\n", nRead, nFail, nFlash, nOther, nPages, outdir);
}
