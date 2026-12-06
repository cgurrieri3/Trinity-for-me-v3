// plotFlat.C (allsignal/flatcheck, 2026-11-17; v2 = event-plots look) - pages for events with pixels the crosstalk model leaves out:
// per event  page 1  camera map of the rms of samples 0-99 (the flat check)
//            page 2  camera map of the pedestal = mean of samples 0-99 (the old 3000-4100 ADC range check)
//            page 3+ one page per flagged pixel: its whole raw trace (512 samples) and, for comparison, the quietest normal pixel of its
//                    SIAB; samples 0-99 (the pedestal window) shaded, the 3000 / 4100 ADC limits and the flagged pixel's pedestal drawn.
// Camera maps: the MakeCamera look (event-plots skill, PrettyCamera.h copied here: 1000 x 900, COLZ kBird, sky up = both axes flipped
// from the raw layout, the night's horizon line, red SIAB boundaries). Flagged pixels are outlined (black + white so the box shows on
// any colour; solid = flat, dashed = pedestal outside 3000-4100 ADC) and listed in the label above the camera - nothing written on pixels.
// Units ADC (crosstalk work). v1 (own camera drawing) kept as build/plotFlat.C.v1_20261117, v2 as build/plotFlat.C.v2_20261117.
// PF_SAMPLE=1 (v3, 2026-11-20, Writeup/FlatPixelSamples): page 2 is the camera map of the raw amplitude = pedestal - lowest sample of
// 230-250 (the litCheck.C amplitude, ADC) instead of the pedestal map, so the event's light can be seen next to the flat pixels;
// cout AMP line per event: camera median amplitude, pixels > 300 ADC, brightest pixel (litCheck.C's numbers, for the captions).
// v3 also writes <outdir>/pages.txt (page -> event, page kind, pixel) and <outdir>/events.txt (per-event numbers, one line each) so
// Writeup/make_samples.sh does not have to parse the log (ROOT's Info lines on stderr interleave with cout there).
// Every page is saved as its own PNG and one-page PDF (<outdir>/page_NNN.png/.pdf); run_plotFlat.sh joins the PDFs.
// Input: a list "night file entry [label]" (file = basename of the merged file in MergedData/Output/<night>/).
// CHECK (cout): the pedestal / rms of every flagged pixel (compare with the scan's pixels.txt).
// PF_CHECK=1: for the first event also writes <outdir>/check/ (the rms map as a raw-layout TH2F in check_rms.root, drawn by PrettyCamera
// with z title "PE" and no overlays -> check_new.png) so make_event_plots.sh (MakeCamera) can draw the same histogram for ComparePng.C.
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "PrettyCamera.h"
#include "TFile.h"
#include "TTree.h"
#include "TCanvas.h"
#include "TH2F.h"
#include "TH1F.h"
#include "TGraph.h"
#include "TBox.h"
#include "TLine.h"
#include "TLatex.h"
#include "TPad.h"
#include "TStyle.h"
#include "TColor.h"
#include "TSystem.h"
#include "IEvent.h"
#include <fstream>
#include <sstream>
#include <algorithm>

namespace pf {
  const int    kPixels = 256, kSamples = 512;
  const double kPedLo = 3000, kPedHi = 4100, kFlatADC = 3;   // = ../CrosstalkRemoval.h:83 = flatScan.C
  const char*  kData = "/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output";
  const char*  kFlagHex = "#eb6834";   // the flagged pixel's trace (orange, palette slot 2)
  const char*  kRefHex  = "#2a78d6";   // the normal comparison pixel (blue, palette slot 1)
  struct Stat { double mean = 0, rms = 0; };
  Stat MeanRms(const std::vector<Int_t>& t, int a, int b){ Stat s; for(int n = a; n <= b; n++) s.mean += t[n]; s.mean /= (b - a + 1);
    for(int n = a; n <= b; n++) s.rms += (t[n] - s.mean)*(t[n] - s.mean); s.rms = sqrt(s.rms/(b - a + 1)); return s; }
  TLatex* Text(double x, double y, const char* s, double size, int align = 12, int col = kBlack){ TLatex* t = new TLatex(x, y, s);
    t->SetNDC(); t->SetTextSize(size); t->SetTextAlign(align); t->SetTextColor(col); t->SetTextFont(42); t->Draw(); return t; }
  // pixel list for the label; more than 4 -> the first 4 + the count (v3: was 8, the line ran off the canvas with 15 pixels)
  std::string List(const std::vector<int>& v){ if(v.empty()) return "none"; std::string s; for(size_t i = 0; i < v.size() && i < 4; i++) s += (i ? ", " : "") + std::to_string(v[i]);
    if(v.size() > 4) s += Form(", ... (%zu in all)", v.size()); return s; }
  // the raw camera layout (bin FindBin + 1, sky at the bottom, as the stored stills); PrettyCamera::SkyUp flips it for the plot
  TH2F* RawCamera(const char* name, const std::vector<double>& v, const std::vector<char>& present){
    TH2F* h = PrettyCamera::NewCamera(name);
    for(int q = 0; q < kPixels; q++){ if(!present[q]) continue; int x, y; IPlotTools::FindBin(q, &x, &y); h->SetBinContent(x + 1, y + 1, v[q]); }
    return h; }
  // a pixel's centre on the sky-up picture (= SkyUp's flip of the raw bin)
  void SkyUpXY(int q, double& cx, double& cy){ int x, y; IPlotTools::FindBin(q, &x, &y); cx = 15 - x; cy = 15 - y; }
}

// one camera page in the MakeCamera look + outlines of the flagged pixels + two label lines above the camera
void CameraPage(TCanvas* c, int night, const std::string& tag, const char* what, const char* ztitle, const std::vector<double>& v, double zmin,
                const std::vector<int>& flat, const std::vector<int>& out, const std::vector<char>& present, double zoff = 1.4){
  using namespace pf; c->Clear(); c->cd();
  TH2F* raw = RawCamera(Form("raw_%p", (void*)&v), v, present);
  TH2F* h = PrettyCamera::SkyUp(raw, Form("su_%p", (void*)&v)); delete raw;
  PrettyCamera::Style(h, ztitle, zmin);
  h->GetZaxis()->SetTitleOffset(zoff);   // 1.4 = MakeCamera; the pedestal map's 4-digit labels need more room
  if(zoff != 1.4) h->GetZaxis()->SetLabelSize(0.027);   // and smaller numbers, so title and numbers both stay on the canvas
  PrettyCamera::Draw(h, PrettyCamera::DataHorizonY(night));
  auto box = [&](int q, int style){ double cx, cy; SkyUpXY(q, cx, cy);
    TBox* b1 = new TBox(cx - 0.42, cy - 0.42, cx + 0.42, cy + 0.42); b1->SetFillStyle(0); b1->SetLineColor(kBlack); b1->SetLineWidth(6); b1->SetLineStyle(style); b1->Draw();
    TBox* b2 = new TBox(cx - 0.42, cy - 0.42, cx + 0.42, cy + 0.42); b2->SetFillStyle(0); b2->SetLineColor(kWhite); b2->SetLineWidth(2); b2->SetLineStyle(style); b2->Draw(); };
  for(int q : out) if(std::find(flat.begin(), flat.end(), q) == flat.end()) box(q, 2);
  for(int q : flat) box(q, 1);
  gPad->Update();
  c->cd();
  Text(0.10, 0.965, Form("%s  -  %s", what, tag.c_str()), 0.026);
  // v3: a long second line (many flagged pixels) gets smaller text so it stays on the canvas
  const std::string l2 = Form("solid box = flat: %s;   dashed = pedestal outside 3000-4100 ADC: %s", List(flat).c_str(), List(out).c_str());
  Text(0.10, 0.925, l2.c_str(), l2.size() > 95 ? 0.021 : 0.026);
}

void plotFlat(const char* list, const char* outdir){
  using namespace pf; gStyle->SetOptStat(0); gStyle->SetLineScalePS(0.6);
  gSystem->mkdir(outdir, kTRUE);
  const bool doCheck = gSystem->Getenv("PF_CHECK") && atoi(gSystem->Getenv("PF_CHECK")) == 1;
  const bool doSample = gSystem->Getenv("PF_SAMPLE") && atoi(gSystem->Getenv("PF_SAMPLE")) == 1;   // amplitude page instead of pedestal page
  std::ifstream in(list); std::string l; std::vector<std::vector<std::string>> rows;
  while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::vector<std::string> w; std::string s; while(ss >> s) w.push_back(s); if(w.size() >= 3) rows.push_back(w); }
  TCanvas* cc = PrettyCamera::Canvas("cc");                     // camera pages, 1000 x 900
  TCanvas* ct = new TCanvas("ct", "", 1200, 820);               // trace pages
  int nPages = 0;
  std::ofstream idx(Form("%s/pages.txt", outdir)), evf(Form("%s/events.txt", outdir));
  idx << "# page event night file entry kind pixel flat out   (kind rms / amp / ped / trace; pixel -1 on camera pages) - plotFlat.C v3\n";
  evf << "# event night file entry label n_flat flat_pixels n_out out_pixels camera_median_amp pixels_gt300 brightest_pixel brightest_amp"
         " flat_amps(pixel:ADC) flat_peds(pixel:ADC) flat_rms(pixel:ADC)   (amp = pedestal - min of samples 230-250, ADC) - plotFlat.C v3\n";
  int nEvent = 0; std::string curEv;   // curEv = "event night file entry" for pages.txt
  auto save = [&](TCanvas* c, const char* kind, int pix = -1, int isFlat = 0, int isOut = 0){ nPages++; c->SaveAs(Form("%s/page_%03d.png", outdir, nPages)); c->SaveAs(Form("%s/page_%03d.pdf", outdir, nPages));
    idx << nPages << " " << curEv << " " << kind << " " << pix << " " << isFlat << " " << isOut << "\n"; };
  auto csv = [](const std::vector<int>& v){ if(v.empty()) return std::string("-"); std::string s; for(size_t i = 0; i < v.size(); i++) s += (i ? "," : "") + std::to_string(v[i]); return s; };
  for(size_t ir = 0; ir < rows.size(); ir++){ auto& w = rows[ir];
    const std::string night = w[0], file = w[1]; const Long64_t entry = atoll(w[2].c_str());
    TFile* f = TFile::Open(Form("%s/%s/%s", kData, night.c_str(), file.c_str())); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
    if(!t || entry >= t->GetEntries()){ printf("plotFlat: cannot read %s %s E%lld\n", night.c_str(), file.c_str(), entry); if(f) f->Close(); continue; }
    IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(entry);
    std::vector<std::vector<Int_t>> tr(kPixels); std::vector<double> ped(kPixels, 0), rms(kPixels, 0); std::vector<char> present(kPixels, 0); std::vector<int> flat, out;
    for(int q = 0; q < kPixels; q++){ tr[q] = ev->GetSignalValue(q); if((int)tr[q].size() < kSamples) continue; present[q] = 1;
      Stat s = MeanRms(tr[q], 0, 99); ped[q] = s.mean; rms[q] = s.rms;
      if(s.rms < kFlatADC) flat.push_back(q); if(s.mean < kPedLo || s.mean > kPedHi) out.push_back(q); }
    const int nightI = atoi(night.c_str());
    std::string tag = night + "  " + file.substr(0, file.size() - 5) + "  Test entry " + std::to_string(entry);
    const std::string stem = file.substr(0, file.size() - 5), shortTag = night + "  " + stem.substr(stem.find('T') + 1) + "  E" + std::to_string(entry);   // file time stamp + entry
    printf("event %s: flat %zu, out %zu%s%s\n", tag.c_str(), flat.size(), out.size(), w.size() > 3 ? "  label " : "", w.size() > 3 ? w[3].c_str() : "");
    // raw amplitude = pedestal - lowest sample of 230-250 (litCheck.C:20); flash-like = camera median > 300 ADC
    std::vector<double> amp(kPixels, 0), have;
    for(int q = 0; q < kPixels; q++) if(present[q]){ amp[q] = ped[q] - *std::min_element(tr[q].begin() + 230, tr[q].begin() + 251); have.push_back(amp[q]); }
    std::sort(have.begin(), have.end());
    const double ampMed = have.empty() ? 0 : have[have.size()/2];
    int nLit = 0, brightest = -1; for(int q = 0; q < kPixels; q++) if(present[q]){ if(amp[q] > 300) nLit++; if(brightest < 0 || amp[q] > amp[brightest]) brightest = q; }
    if(doSample) printf("  AMP %s %s %lld camera_median %.0f pixels_gt300 %d brightest_pixel %d amp %.0f flat_amps", night.c_str(), file.c_str(), entry, ampMed, nLit, brightest, brightest >= 0 ? amp[brightest] : 0.);
    if(doSample){ for(int q : flat) printf(" %d:%.0f", q, amp[q]); printf("\n"); }
    nEvent++; curEv = std::to_string(nEvent) + " " + night + " " + file + " " + std::to_string(entry);
    evf << curEv << " " << (w.size() > 3 ? w[3] : "-") << " " << flat.size() << " " << csv(flat) << " " << out.size() << " " << csv(out) << " "
        << Form("%.0f %d %d %.0f", ampMed, nLit, brightest, brightest >= 0 ? amp[brightest] : 0.);
    for(const char* what : {"amp", "ped", "rms"}){ std::string s; for(int q : flat){ const double v = !strcmp(what, "amp") ? amp[q] : !strcmp(what, "ped") ? ped[q] : rms[q];
        s += (s.empty() ? "" : ",") + std::to_string(q) + ":" + Form(!strcmp(what, "rms") ? "%.2f" : "%.0f", v); } evf << " " << (s.empty() ? "-" : s); }
    evf << "\n";
    std::vector<int> all = flat; for(int q : out) if(std::find(flat.begin(), flat.end(), q) == flat.end()) all.push_back(q); std::sort(all.begin(), all.end());
    for(int q : all) printf("  CHECK %s %s %lld pixel %d ped %.2f rms0_99 %.3f\n", night.c_str(), file.c_str(), entry, q, ped[q], rms[q]);
    if(doCheck && ir == 0){   // the same histogram for MakeCamera (raw layout, as a stored still) and PrettyCamera, no overlays, z "PE"
      gSystem->mkdir(Form("%s/check", outdir), kTRUE);
      const std::string hn = "PreN" + night + "-E" + std::to_string(entry) + "TH2F";
      TH2F* raw = RawCamera(hn.c_str(), rms, present);
      PrettyCamera::Style(raw, "PE", -1); TFile fo(Form("%s/check/check_rms.root", outdir), "RECREATE"); raw->Write(); fo.Close();
      TCanvas* ck = PrettyCamera::Canvas("ck"); TH2F* hs = PrettyCamera::SkyUp(raw, "ck_su"); PrettyCamera::Style(hs, "PE", -1);
      PrettyCamera::Draw(hs, PrettyCamera::DataHorizonY(nightI));
      ck->SaveAs(Form("%s/check/check_new.png", outdir)); printf("PF_CHECK: wrote check/check_rms.root hist %s and check_new.png\n", hn.c_str()); delete ck; }
    double pmin = 1e9; for(int q = 0; q < kPixels; q++) if(present[q]) pmin = std::min(pmin, ped[q]);
    const double rmax = *std::max_element(rms.begin(), rms.end());   // v3: 4-digit z labels need the pedestal page's offset
    // v3: a pixel at exactly 0 ADC rms (a channel reading 0) would be left white by COLZ with the axis starting at 0 -> start at -0.5 then
    bool zeroRms = false; for(int q = 0; q < kPixels; q++) if(present[q] && rms[q] == 0) zeroRms = true;
    CameraPage(cc, nightI, shortTag, "rms of samples 0-99 (ADC)", "rms of samples 0-99 (ADC)", rms, zeroRms ? -0.5 : 0, flat, out, present, rmax >= 1000 ? 1.55 : 1.4); save(cc, "rms");
    if(doSample){   // the event's light; zmin below the lowest pixel so every pixel (flat ones ~0) is drawn
      const double amin = have.empty() ? 0 : have.front();
      CameraPage(cc, nightI, shortTag, "raw amplitude = pedestal - min of 230-250 (ADC)", "raw amplitude (ADC)", amp, 10*floor((amin - 10)/10), flat, out, present, 1.55); save(cc, "amp"); }
    else { CameraPage(cc, nightI, shortTag, "pedestal = mean of samples 0-99 (ADC)", "pedestal (ADC)", ped, 50*floor((pmin - 50)/50), flat, out, present, 1.55); save(cc, "ped"); }
    for(int q : all){
      // comparison: the normal pixel of the same SIAB (rms >= 3, pedestal in range) with the smallest whole-trace range
      int ref = -1; double best = 1e9;
      for(int m = (q/16)*16; m < (q/16)*16 + 16; m++){ if(m == q || !present[m] || rms[m] < kFlatADC || ped[m] < kPedLo || ped[m] > kPedHi) continue;
        const double r = *std::max_element(tr[m].begin(), tr[m].end()) - *std::min_element(tr[m].begin(), tr[m].end()); if(r < best){ best = r; ref = m; } }
      ct->Clear(); ct->cd(); TPad* p = new TPad("pt", "", 0, 0.16, 1, 0.92); p->SetLeftMargin(0.11); p->SetRightMargin(0.04); p->Draw(); p->cd();
      double lo = 1e9, hi = -1e9; for(int n = 0; n < kSamples; n++){ lo = std::min(lo, (double)tr[q][n]); hi = std::max(hi, (double)tr[q][n]);
        if(ref >= 0){ lo = std::min(lo, (double)tr[ref][n]); hi = std::max(hi, (double)tr[ref][n]); } }
      lo = std::min(lo, kPedLo); hi = std::max(hi, kPedHi); const double pad = 0.06*(hi - lo); lo -= pad; hi += pad;
      TH1F* fr = p->DrawFrame(0, lo, kSamples, hi); fr->GetXaxis()->SetTitle("sample (10 ns)"); fr->GetYaxis()->SetTitle("raw ADC"); fr->GetYaxis()->SetTitleOffset(1.4);
      TBox* win = new TBox(0, lo, 99, hi); win->SetFillColorAlpha(kGray, 0.35); win->Draw();
      for(double lim : {kPedLo, kPedHi}){ TLine* ln = new TLine(0, lim, kSamples, lim); ln->SetLineStyle(2); ln->SetLineColor(kGray+2); ln->SetLineWidth(2); ln->Draw(); }
      auto graph = [&](int pix, const char* hex, int width){ TGraph* g = new TGraph(kSamples); for(int n = 0; n < kSamples; n++) g->SetPoint(n, n, tr[pix][n]);
        g->SetLineColor(TColor::GetColor(hex)); g->SetLineWidth(width); g->Draw("L"); return g; };
      if(ref >= 0) graph(ref, kRefHex, 2);
      graph(q, kFlagHex, 3);
      TLine* pl = new TLine(0, ped[q], 99, ped[q]); pl->SetLineColor(kBlack); pl->SetLineWidth(3); pl->Draw();
      p->RedrawAxis();
      ct->cd();
      const bool isFlat = rms[q] < kFlatADC, isOut = ped[q] < kPedLo || ped[q] > kPedHi;
      // v3: short tag (file time + entry) in the title; the full file name ran off the canvas
      Text(0.04, 0.96, Form("%s: pixel %d (SIAB %d) - %s", shortTag.c_str(), q, q/16, isFlat && isOut ? "flat AND pedestal out of 3000-4100 ADC" : isFlat ? "flat" : "pedestal out of 3000-4100 ADC"), 0.028);
      Text(0.04, 0.12, Form("#color[%d]{#bf{---}} pixel %d: pedestal %.0f ADC, rms of samples 0-99 %.1f ADC, whole trace %d to %d ADC",
           TColor::GetColor(kFlagHex), q, ped[q], rms[q], *std::min_element(tr[q].begin(), tr[q].end()), *std::max_element(tr[q].begin(), tr[q].end())), 0.024);
      if(ref >= 0) Text(0.04, 0.08, Form("#color[%d]{#bf{---}} pixel %d, a normal pixel of the same SIAB (quietest): pedestal %.0f ADC, rms %.1f ADC", TColor::GetColor(kRefHex), ref, ped[ref], rms[ref]), 0.024);
      else Text(0.04, 0.08, "no normal pixel in this SIAB to compare with", 0.024);
      Text(0.04, 0.04, "grey band = samples 0-99 (pedestal window); black bar = the flagged pixel's pedestal; dashed = 3000 and 4100 ADC", 0.024);
      save(ct, "trace", q, isFlat, isOut);
    }
    delete ev; f->Close(); delete f;
  }
  printf("plotFlat: %zu events, %d pages -> %s/page_*.png/.pdf\n", rows.size(), nPages, outdir);
}
