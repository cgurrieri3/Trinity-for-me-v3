// noiseprofile.C (2026-11-09, step 2 of plan ~/.claude/plans/shimmying-beaming-squirrel.md, noise/START_noise.md):
// a pure-noise profile per pixel, in ADC, from the events of Figure 2 (fig:rms) = every row of ../pages/primary2..5/index.txt.
// Pedestal exactly as applytemplatesNsource.C:155-156: ped = mean of raw samples 0-99, readable = 3000 <= ped <= 4100,
// sigma_i = rms of samples 0-99 about ped (ADC, per pixel and event).
// Per event and pixel: one random sample n in 0-99 (TRandom3, fixed seed, written to the log, the table and the ROOT file),
// drawn for EVERY pixel (readable or not, so the random sequence does not depend on which pixels are readable), then for a
// readable pixel fill y = ped - raw[n] (ADC; positive = the pulse direction, as yB in applytemplatesNsource.C:157).
// Events are taken in the order of the event list (sorted night, file, entry), so the same list + seed gives the same profiles.
// sigma_p = rms of all filled y of the pixel about their mean, from exact sums (not the binned histogram; y outside the
// histogram range is counted in n_outside and still enters sigma_p). Expected: sigma_p ~ sqrt(mean sigma_i^2) >= mean sigma_i.
// Outputs in outDir: NoiseProfiles.root (256 TH1F noise_pNNN + TNamed info), noise_table.txt, NoiseProfiles.pdf
// (camera map of sigma_p; 16 x 16 grid of all histograms at their camera place, log y; one page per SIAB with a Gaussian of the
// same mean and rms; sigma_p vs mean sigma_i).
// VERBOSE = 1: one line per event (label, readable pixels, flat pixels, mean sigma_i); 0: progress every 500 events.
// MAXEV > 0: only the first MAXEV events of the list (test runs).
R__ADD_INCLUDE_PATH(/exact/dict/include)
#include "IPlotTools.h"
#include "../../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include <TFile.h>
#include <TTree.h>
#include <TH1F.h>
#include <TH2F.h>
#include <TF1.h>
#include <TGraph.h>
#include <TCanvas.h>
#include <TPad.h>
#include <TLine.h>
#include <TLatex.h>
#include <TNamed.h>
#include <TRandom3.h>
#include <TStyle.h>
#include <TSystem.h>
#include <TMath.h>
#include <TDatime.h>
#include <TPaletteAxis.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace np {
  const int    NPIX = 256, NS = 512, PPS = 16;              // as fitNsource.h (fit2p::kPixels, kSamples, kPixelsPerSIAB)
  const double ADCPE = 24.1;                                // fit2primary.h:43, only to quote PE in the page headers
  const int    kPedFirst = 0, kPedLast = 99;                // applytemplatesNsource.C:155
  const double kPedLo = 3000, kPedHi = 4100;                // applytemplatesNsource.C:156 (readable)
  const double kFlatADC = 3;                                // applytemplatesNsource.C:82 (flat channel), only counted here
  const int    kBins = 200; const double kLo = -500, kHi = 500;   // 5 ADC bins, +-500 ADC (~ +-20 PE)
  const double kShowSIAB = 350;                             // x range shown on the SIAB pages (all fills still counted); 2026-11-09 your "just +-350" (was 300)

  struct Ev { std::string night, file; long entry; };

  void Text(double x, double y, const char* s, double size, Color_t c = kBlack, int align = 11){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextColor(c); t->SetTextFont(42); t->SetTextAlign(align); t->SetBit(kCanDelete); t->Draw(); }

  // event label as applytemplatesNsource.C: night_hhmmss_part_E<entry> from the merged file name
  TString Label(const Ev& e){ TString base = e.file.c_str(); const Ssiz_t tp = base.Index("T");
    TString hms = tp > 0 ? TString(base(tp + 1, 8)).ReplaceAll(":", "") : TString("x");
    const Ssiz_t dot = base.Last('.'); TString part = dot > 4 ? TString(base(dot - 4, 4)) : TString("0");
    return TString::Format("%s_%s_%s_E%ld", e.night.c_str(), hms.Data(), part.Data(), e.entry); }
}

void noiseprofile(const char* eventList = "events.txt", const char* scanDir = "../scan_all", const char* outDir = ".",
                  UInt_t seed = 20261109, int VERBOSE = 0, int MAXEV = 0)
{
  using namespace np;
  gStyle->SetOptStat(0); gStyle->SetOptTitle(0); gStyle->SetPalette(kBird); gStyle->SetLineScalePS(0.6);   // 0.6 as applytemplatesNsource.C
  gStyle->SetPaperSize(28, 18.5);   // PDF sheet = the 1600 x 1060 canvas shape (the default portrait sheet left most of the page empty)
  gSystem->mkdir(outDir, kTRUE);
  const TDatime t0;

  // ---- events, in list order ----
  std::vector<Ev> evs;
  { std::ifstream in(eventList); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); Ev e; if(ss >> e.night >> e.file >> e.entry) evs.push_back(e); } }
  if(MAXEV > 0 && (int)evs.size() > MAXEV) evs.resize(MAXEV);
  printf("noiseprofile: %zu events from %s, scan %s, out %s, TRandom3 seed %u, samples %d-%d, readable %.0f <= ped <= %.0f\n",
         evs.size(), eventList, scanDir, outDir, seed, kPedFirst, kPedLast, kPedLo, kPedHi);
  if(evs.empty()){ printf("noiseprofile: no events - stop\n"); return; }
  TRandom3 rng(seed);

  // ---- per-pixel sums ----
  std::vector<TH1F*> h(NPIX);
  for(int c = 0; c < NPIX; c++){ h[c] = new TH1F(Form("noise_p%03d", c), Form("pixel %d: y = ped - raw[n], one random n in %d-%d per event;y (ADC);events", c, kPedFirst, kPedLast), kBins, kLo, kHi); h[c]->SetDirectory(0); }
  std::vector<long> nEnt(NPIX, 0), nFlat(NPIX, 0), nOut(NPIX, 0);
  std::vector<double> sY(NPIX, 0), sY2(NPIX, 0), sSig(NPIX, 0), sSig2(NPIX, 0);
  std::vector<std::vector<float>> yAll(NPIX);   // every filled y, for the exact tail fractions beyond 3 sigma_p
  long nDone = 0, nMissing = 0;

  static Short_t raw[NPIX*NS];
  size_t i0 = 0;
  while(i0 < evs.size()){
    const std::string night = evs[i0].night; size_t i1 = i0; while(i1 < evs.size() && evs[i1].night == night) i1++;
    const TString fn = TString::Format("%s/nights/%s/sources.root", scanDir, night.c_str());
    TFile fin(fn); TTree* t = fin.IsZombie() ? nullptr : (TTree*)fin.Get("sources");
    if(!t){ printf("WARNING: no tree 'sources' in %s - %zu events missing\n", fn.Data(), i1 - i0); nMissing += i1 - i0; i0 = i1; continue; }
    // index of the tree: (file, entry) -> tree entry, reading only the small branches
    char tnight[16], tfile[256]; Long64_t tentry;
    t->SetBranchStatus("*", 0); for(const char* b : {"night", "file", "entry"}) t->SetBranchStatus(b, 1);
    t->SetBranchAddress("night", tnight); t->SetBranchAddress("file", tfile); t->SetBranchAddress("entry", &tentry);
    std::map<std::pair<std::string, long>, Long64_t> idx;
    for(Long64_t k = 0; k < t->GetEntries(); k++){ t->GetEntry(k); idx[{std::string(tfile), (long)tentry}] = k; }
    t->SetBranchStatus("raw", 1); t->SetBranchAddress("raw", raw);
    for(size_t i = i0; i < i1; i++){ const Ev& e = evs[i];
      auto it = idx.find({e.file, e.entry});
      if(it == idx.end()){ printf("WARNING: %s not in %s\n", Label(e).Data(), fn.Data()); nMissing++; continue; }
      t->GetEntry(it->second);
      if(std::string(tnight) != e.night) printf("WARNING: %s: tree night %s\n", Label(e).Data(), tnight);
      int nRead = 0, nFl = 0; double sumSig = 0;
      for(int c = 0; c < NPIX; c++){
        const int n = rng.Integer(kPedLast - kPedFirst + 1) + kPedFirst;          // drawn for every pixel (see header)
        const short* r = &raw[c*NS]; double s = 0; for(int m = kPedFirst; m <= kPedLast; m++) s += r[m];
        const double ped = s/(kPedLast - kPedFirst + 1);
        if(ped < kPedLo || ped > kPedHi) continue;
        double v = 0; for(int m = kPedFirst; m <= kPedLast; m++) v += (r[m] - ped)*(r[m] - ped);
        const double sig = sqrt(v/(kPedLast - kPedFirst + 1));
        const double y = ped - r[n];
        h[c]->Fill(y); yAll[c].push_back(y); nEnt[c]++; sY[c] += y; sY2[c] += y*y; sSig[c] += sig; sSig2[c] += sig*sig;
        if(y < kLo || y >= kHi) nOut[c]++;
        if(sig < kFlatADC){ nFlat[c]++; nFl++; }
        nRead++; sumSig += sig; }
      nDone++;
      if(VERBOSE) printf("event %4ld %s: %d readable, %d flat (sigma_i < %.0f ADC), mean sigma_i %.2f ADC\n", nDone, Label(e).Data(), nRead, nFl, kFlatADC, nRead ? sumSig/nRead : 0.);
      else if(nDone % 500 == 0) printf("  %ld / %zu events\n", nDone, evs.size());
    }
    i0 = i1;
  }
  printf("noiseprofile: %ld events filled, %ld missing\n", nDone, nMissing);

  // ---- per-pixel results ----
  std::vector<double> mean(NPIX, 0), sigP(NPIX, 0), mSig(NPIX, 0), qSig(NPIX, 0);
  for(int c = 0; c < NPIX; c++){ if(nEnt[c] == 0) continue; const double n = nEnt[c];
    mean[c] = sY[c]/n; sigP[c] = sqrt(std::max(0.0, sY2[c]/n - mean[c]*mean[c])); mSig[c] = sSig[c]/n; qSig[c] = sqrt(sSig2[c]/n); }
  // tails (2026-11-09, added after the first full run showed ~6x the Gaussian tail): fraction of fills below mean - 3 sigma_p / above mean + 3 sigma_p
  std::vector<double> tLo(NPIX, 0), tHi(NPIX, 0);
  for(int c = 0; c < NPIX; c++){ if(nEnt[c] == 0) continue; for(float y : yAll[c]){ if(y < mean[c] - 3*sigP[c]) tLo[c]++; else if(y > mean[c] + 3*sigP[c]) tHi[c]++; } tLo[c] /= nEnt[c]; tHi[c] /= nEnt[c]; }
  const long kFew = (long)std::ceil(0.9*nDone);   // "few entries" = readable in < 90% of the events (summary only)
  std::vector<double> good; for(int c = 0; c < NPIX; c++) if(nEnt[c] >= kFew && nEnt[c] > 0) good.push_back(sigP[c]);
  std::vector<double> sorted = good; std::sort(sorted.begin(), sorted.end());
  const double med = sorted.empty() ? 0 : TMath::Median(sorted.size(), sorted.data());

  // table
  { FILE* f = fopen(Form("%s/noise_table.txt", outDir), "w");
    fprintf(f, "# noiseprofile.C %s: %ld events (%s), TRandom3 seed %u, one random sample n in %d-%d per event and readable pixel, y = ped - raw[n] (ADC)\n", t0.AsSQLString(), nDone, eventList, seed, kPedFirst, kPedLast);
    fprintf(f, "# ped = mean of samples %d-%d, readable = %.0f <= ped <= %.0f, sigma_i = rms of samples %d-%d about ped (applytemplatesNsource.C:155-156). All values ADC.\n", kPedFirst, kPedLast, kPedLo, kPedHi, kPedFirst, kPedLast);
    fprintf(f, "# sigma_p = rms of the pixel's y about their mean (exact sums); sqrt_mean_sigma_i2 = sqrt(mean over events of sigma_i^2); n_flat = events with sigma_i < %.0f ADC; n_outside = y outside the histogram %.0f..%.0f ADC; frac_below/above_3sigma_p = fraction of y below mean - 3 sigma_p / above mean + 3 sigma_p (Gaussian 0.00135 each)\n", kFlatADC, kLo, kHi);
    fprintf(f, "# pixel entries mean rms_sigma_p mean_event_sigma_i sqrt_mean_sigma_i2 n_flat n_unreadable n_outside frac_below_3sigma_p frac_above_3sigma_p\n");
    for(int c = 0; c < NPIX; c++) fprintf(f, "%d %ld %.3f %.3f %.3f %.3f %ld %ld %ld %.5f %.5f\n", c, nEnt[c], mean[c], sigP[c], mSig[c], qSig[c], nFlat[c], nDone - nEnt[c], nOut[c], tLo[c], tHi[c]);
    fclose(f); }

  // ROOT file
  { TFile fo(Form("%s/NoiseProfiles.root", outDir), "RECREATE");
    for(TH1F* x : h) x->Write();
    TNamed info("info", Form("noiseprofile.C %s; events %ld from %s; scan %s; TRandom3 seed %u; samples %d-%d; readable %.0f<=ped<=%.0f; y = ped - raw[n] ADC",
                             t0.AsSQLString(), nDone, eventList, scanDir, seed, kPedFirst, kPedLast, kPedLo, kPedHi)); info.Write();
    fo.Close(); }

  // summary in the log
  if(!sorted.empty()) printf("SUMMARY sigma_p (ADC, %zu pixels readable in >= 90%% of the events): min %.2f, median %.2f, max %.2f  (= %.2f / %.2f / %.2f PE at %.1f ADC/PE)\n",
                             sorted.size(), sorted.front(), med, sorted.back(), sorted.front()/ADCPE, med/ADCPE, sorted.back()/ADCPE, ADCPE);
  { int nNone = 0; TString few; for(int c = 0; c < NPIX; c++){ if(nEnt[c] == 0) nNone++; else if(nEnt[c] < kFew) few += Form(" P%d(%ld)", c, nEnt[c]); }
    printf("SUMMARY pixels never readable: %d;  readable in < 90%% of the events (pixel(entries)):%s\n", nNone, few.Length() ? few.Data() : " none");
    TString fl; for(int c = 0; c < NPIX; c++) if(nFlat[c] > 0) fl += Form(" P%d(%ld)", c, nFlat[c]);
    printf("SUMMARY pixels with flat events (sigma_i < %.0f ADC) (pixel(events)):%s\n", kFlatADC, fl.Length() ? fl.Data() : " none");
    double rmax = 0, rmin = 1e9; int cmax = -1, cmin = -1; for(int c = 0; c < NPIX; c++){ if(nEnt[c] < kFew || nEnt[c] == 0 || mSig[c] <= 0) continue; const double r = sigP[c]/mSig[c];
      if(r > rmax){ rmax = r; cmax = c; } if(r < rmin){ rmin = r; cmin = c; } }
    printf("SUMMARY sigma_p / mean sigma_i: min %.3f (P%d), max %.3f (P%d)\n", rmin, cmin, rmax, cmax);
    { std::vector<double> a, b; for(int c = 0; c < NPIX; c++) if(nEnt[c] >= kFew && nEnt[c] > 0){ a.push_back(tLo[c]); b.push_back(tHi[c]); }
      if(!a.empty()) printf("SUMMARY tails beyond 3 sigma_p (median over pixels): below %.3f%%, above %.3f%% (Gaussian 0.135%% each); max below %.3f%%, max above %.3f%%\n",
        100*TMath::Median(a.size(), a.data()), 100*TMath::Median(b.size(), b.data()), 100*TMath::MaxElement(a.size(), a.data()), 100*TMath::MaxElement(b.size(), b.data())); }
    long out = 0; for(long o : nOut) out += o; printf("SUMMARY y outside %.0f..%.0f ADC: %ld fills in all pixels\n", kLo, kHi, out); }

  // ---- PDF ----
  const TString pdf = Form("%s/NoiseProfiles.pdf", outDir);
  const TString head = Form("%ld events of Figure 2 (pages/primary2-5/index.txt), one random sample n in %d-%d per event and readable pixel, y = ped - raw[n];  ped, readable, #sigma_{i} as applytemplatesNsource.C:155-156;  TRandom3 seed %u",
                            nDone, kPedFirst, kPedLast, seed);
  // page 1: camera map of sigma_p
  { TCanvas c("c1", "map", 1600, 1060); c.cd();
    Text(0.02, 0.965, "#bf{Pure-noise rms #sigma_{p} per pixel (ADC)}, sky up (CameraBin), SIAB boundaries drawn. White: never readable.", 0.026);
    Text(0.02, 0.935, head, 0.015);
    Text(0.02, 0.91, Form("Median #sigma_{p} %.1f ADC (= %.2f PE at %.1f ADC/PE) over the %zu pixels readable in #geq 90%% of the events. Numbers in the boxes = #sigma_{p} (ADC).", med, med/ADCPE, ADCPE, sorted.size()), 0.015);
    TPad p("p", "", 0.2, 0.0, 0.8, 0.9); p.Draw(); p.cd(); p.SetLeftMargin(0.12); p.SetRightMargin(0.16);
    TH2F m("m", ";Pixels along camera x axis;Pixels along camera y axis (sky up);#sigma_{p} (ADC)", 16, -0.5, 15.5, 16, -0.5, 15.5); m.SetDirectory(0);
    double lo = 1e9, hi = 0;
    for(int k = 0; k < NPIX; k++){ if(nEnt[k] == 0) continue; int x, y; CameraBin(k, &x, &y); m.SetBinContent(x + 1, y + 1, sigP[k]); lo = std::min(lo, sigP[k]); hi = std::max(hi, sigP[k]); }
    m.SetMinimum(std::max(0.0, lo - 0.5)); m.SetMaximum(hi + 0.5); m.GetZaxis()->SetTitleOffset(1.3);
    gStyle->SetPaintTextFormat(".0f"); m.SetMarkerSize(1.1); m.Draw("COLZ TEXT"); p.Update();
    if(TPaletteAxis* pal = (TPaletteAxis*)m.GetListOfFunctions()->FindObject("palette")){ pal->SetX1NDC(0.85); pal->SetX2NDC(0.89); p.Modified(); p.Update(); }
    IPlotTools::DrawSIABBoundaries();
    c.Print(pdf + "(", "pdf"); }
  // page 2: 16 x 16 grid of all histograms at their camera place
  { TCanvas c("c2", "grid", 1600, 1060); c.cd();
    Text(0.01, 0.975, Form("#bf{All 256 noise profiles} y = ped - raw[n] (ADC), x axis %.0f..%.0f ADC, log y, placed as on the camera map (sky up). Number = pixel; red line = y = 0.", kLo, kHi), 0.018);
    const double gx0 = 0.02, gx1 = 0.98, gy0 = 0.01, gy1 = 0.96;
    std::vector<TPad*> pads;
    for(int k = 0; k < NPIX; k++){ int x, y; CameraBin(k, &x, &y);
      const double w = (gx1 - gx0)/16, hh = (gy1 - gy0)/16;
      c.cd(); TPad* pd = new TPad(Form("g%d", k), "", gx0 + x*w, gy0 + y*hh, gx0 + (x + 1)*w, gy0 + (y + 1)*hh); pd->SetBit(kCanDelete); pads.push_back(pd);
      pd->SetMargin(0.02, 0.02, 0.02, 0.02); pd->SetLogy(); pd->Draw(); pd->cd();
      TH1F* d = (TH1F*)h[k]->Clone(Form("gd%d", k)); d->SetDirectory(0); d->SetBit(kCanDelete); d->SetLineColor(kBlack); d->SetLineWidth(1);
      d->SetMinimum(0.5); d->SetMaximum(std::max(10.0, 3*d->GetMaximum()));
      d->GetXaxis()->SetLabelSize(0); d->GetYaxis()->SetLabelSize(0); d->GetXaxis()->SetTickLength(0.0); d->GetYaxis()->SetTickLength(0.0);
      d->Draw("HIST");
      TLine* z = new TLine(0, 0.5, 0, d->GetMaximum()); z->SetLineColor(kRed); z->SetLineWidth(1); z->SetBit(kCanDelete); z->Draw();
      TLatex* t = new TLatex(0.06, 0.80, Form("%d", k)); t->SetNDC(); t->SetTextSize(0.22); t->SetTextColor(nEnt[k] < kFew ? kRed : kBlue + 2); t->SetBit(kCanDelete); t->Draw(); }
    c.Print(pdf, "pdf"); }
  // pages 3-18: one page per SIAB, pixels at their camera place inside the SIAB, Gaussian with the same mean and rms
  for(int s = 0; s < NPIX/PPS; s++){
    TCanvas c(Form("c3_%d", s), "siab", 1600, 1060); c.cd();
    int xmin = 99, ymin = 99, xmax = -1, ymax = -1;
    for(int k = s*PPS; k < (s + 1)*PPS; k++){ int x, y; CameraBin(k, &x, &y); xmin = std::min(xmin, x); ymin = std::min(ymin, y); xmax = std::max(xmax, x); ymax = std::max(ymax, y); }
    const bool block = (xmax - xmin == 3 && ymax - ymin == 3);   // 4 x 4 camera block -> camera layout, else pixel order
    Text(0.01, 0.97, Form("#bf{SIAB %d} (pixels %d-%d): noise profile y = ped - raw[n] (ADC, black) and a Gaussian of the same mean and rms #sigma_{p} (red), log y, shown #pm%.0f ADC, bins %.0f ADC wide. %s",
                          s, s*PPS, (s + 1)*PPS - 1, kShowSIAB, (kHi - kLo)/kBins, block ? "Pads placed as on the camera (sky up)." : "Pads in pixel order."), 0.018);
    Text(0.01, 0.945, head, 0.013);
    for(int k = s*PPS; k < (s + 1)*PPS; k++){
      int col, row; if(block){ int x, y; CameraBin(k, &x, &y); col = x - xmin; row = y - ymin; } else { col = (k - s*PPS)%4; row = 3 - (k - s*PPS)/4; }
      const double gx0 = 0.01, gx1 = 0.99, gy0 = 0.0, gy1 = 0.93, w = (gx1 - gx0)/4, hh = (gy1 - gy0)/4;
      c.cd(); TPad* pd = new TPad(Form("s%d", k), "", gx0 + col*w, gy0 + row*hh, gx0 + (col + 1)*w, gy0 + (row + 1)*hh); pd->SetBit(kCanDelete);
      pd->SetLeftMargin(0.13); pd->SetRightMargin(0.03); pd->SetTopMargin(0.2); pd->SetBottomMargin(0.16); pd->SetLogy(); pd->Draw(); pd->cd();
      TH1F* d = (TH1F*)h[k]->Clone(Form("sd%d", k)); d->SetDirectory(0); d->SetBit(kCanDelete); d->SetLineColor(kBlack); d->SetLineWidth(2);
      d->SetMinimum(0.5); d->SetMaximum(std::max(10.0, 3*d->GetMaximum()));
      for(TAxis* a : {d->GetXaxis(), d->GetYaxis()}){ a->SetLabelSize(0.065); a->SetTitleSize(0.07); }
      d->GetYaxis()->SetTitleOffset(0.85); d->GetXaxis()->SetTitleOffset(1.0); d->GetYaxis()->SetTitle("events"); d->GetXaxis()->SetRangeUser(-kShowSIAB, kShowSIAB);
      // plain count per bin (2026-11-09, your "why is the siab plots divided by 5 ADC just leave the value"; bin width now in the page title)
      d->Draw("HIST");
      if(nEnt[k] > 0 && sigP[k] > 0){
        TF1* g = new TF1(Form("gs%d", k), "[0]*TMath::Gaus(x,[1],[2],1)", kLo, kHi); g->SetParameters(nEnt[k]*(kHi - kLo)/kBins, mean[k], sigP[k]);
        g->SetNpx(1000); g->SetLineColor(kRed); g->SetLineWidth(4); g->SetLineStyle(1); g->SetBit(kCanDelete); g->Draw("SAME");
        long tail = 0; for(int b = 1; b <= kBins; b++){ if(std::fabs(d->GetBinCenter(b) - mean[k]) > 3*sigP[k]) tail += d->GetBinContent(b); } tail += d->GetBinContent(0) + d->GetBinContent(kBins + 1);
        TLatex* t = new TLatex(0.13, 0.905, Form("#bf{P%d}  %ld events, mean %.1f ADC, #sigma_{p} %.1f ADC", k, nEnt[k], mean[k], sigP[k]));
        t->SetNDC(); t->SetTextSize(0.06); t->SetTextColor(nEnt[k] < kFew ? kRed : kBlack); t->SetBit(kCanDelete); t->Draw();
        TLatex* t2 = new TLatex(0.13, 0.845, Form("#LT#sigma_{i}#GT %.1f ADC;  |y - mean| > 3#sigma_{p}: %.2f%% (Gaussian 0.27%%)", mSig[k], 100.0*tail/nEnt[k]));
        t2->SetNDC(); t2->SetTextSize(0.06); t2->SetTextColor(nEnt[k] < kFew ? kRed : kBlack); t2->SetBit(kCanDelete); t2->Draw(); }
      else { TLatex* t = new TLatex(0.13, 0.86, Form("#bf{P%d}  never readable", k)); t->SetNDC(); t->SetTextSize(0.062); t->SetTextColor(kRed); t->SetBit(kCanDelete); t->Draw(); } }
    c.Print(pdf, "pdf"); }
  // last page: sigma_p vs mean sigma_i (left, as asked) and vs sqrt(mean sigma_i^2) (right, equal in expectation)
  { TCanvas c("c4", "scatter", 1600, 1060); c.cd();
    Text(0.01, 0.965, "#bf{#sigma_{p} vs the per-event noise #sigma_{i}}, one point per pixel (ADC). Grey line: equal. Red points: readable in < 90% of the events.", 0.022);
    Text(0.01, 0.93, "Left: x = mean over events of #sigma_{i}.  Right: x = #sqrt{mean over events of #sigma_{i}^{2}} (= the expected #sigma_{p}, since y is measured about each event's own pedestal).", 0.017);
    TPad a("a", "", 0, 0, 0.5, 0.9), b("b", "", 0.5, 0, 1, 0.9); a.Draw(); b.Draw();
    for(int side = 0; side < 2; side++){ TPad* pd = side ? &b : &a; pd->cd(); pd->SetLeftMargin(0.13); pd->SetRightMargin(0.04);
      std::vector<double> xg, yg, xr, yr; double lo = 1e9, hi = 0;
      for(int k = 0; k < NPIX; k++){ if(nEnt[k] == 0) continue; const double x = side ? qSig[k] : mSig[k];
        (nEnt[k] < kFew ? xr : xg).push_back(x); (nEnt[k] < kFew ? yr : yg).push_back(sigP[k]); lo = std::min({lo, x, sigP[k]}); hi = std::max({hi, x, sigP[k]}); }
      const double sp = std::max(hi - lo, 1.0); lo -= 0.05*sp; hi += 0.05*sp;
      TH1F* f = new TH1F(Form("f%d", side), "", 10, lo, hi); f->SetDirectory(0); f->SetBit(kCanDelete); f->SetMinimum(lo); f->SetMaximum(hi);
      f->GetXaxis()->SetTitle(side ? "#sqrt{#LT#sigma_{i}^{2}#GT} (ADC)" : "mean #sigma_{i} (ADC)"); f->GetYaxis()->SetTitle("#sigma_{p} (ADC)");
      for(TAxis* ax : {f->GetXaxis(), f->GetYaxis()}){ ax->SetTitleSize(0.045); ax->SetLabelSize(0.04); } f->GetYaxis()->SetTitleOffset(1.3); f->Draw("AXIS");
      TLine* l = new TLine(lo, lo, hi, hi); l->SetLineColor(kGray + 1); l->SetLineWidth(2); l->SetBit(kCanDelete); l->Draw();
      if(!xg.empty()){ TGraph* g = new TGraph(xg.size(), xg.data(), yg.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.8); g->SetBit(kCanDelete); g->Draw("P"); }
      if(!xr.empty()){ TGraph* g = new TGraph(xr.size(), xr.data(), yr.data()); g->SetMarkerStyle(20); g->SetMarkerSize(0.9); g->SetMarkerColor(kRed); g->SetBit(kCanDelete); g->Draw("P"); } }
    c.Print(pdf + ")", "pdf"); }
  printf("noiseprofile: wrote %s/NoiseProfiles.root, noise_table.txt, NoiseProfiles.pdf (%d pages) in %d s\n", outDir, 3 + NPIX/PPS, (int)(TDatime().Convert() - t0.Convert()));
  for(TH1F* x : h) delete x;
}
