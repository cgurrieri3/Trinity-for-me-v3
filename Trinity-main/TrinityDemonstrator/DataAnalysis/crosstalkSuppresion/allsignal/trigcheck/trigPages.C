// trigPages.C (allsignal/trigcheck, 2026-11-17): one camera page per event - raw amplitude of every pixel (pedestal = mean of samples 0-99,
// minus the lowest sample of 230-250, ADC; = the scan's / model's raw amplitude), MakeCamera look (PrettyCamera.h from the event-plots skill:
// sky up, night horizon, red SIAB lines), with the MUSIC of the recorded trigger cell (ROIMusicID -> IUtilities::GetMUSICPosition) outlined
// (black + white line). Label: the cell, its MUSIC / pixels / SIAB, the MUSIC's best pixel, and the camera's brightest pixel.
// Input "night file entry label [tree]" (tree Test by default, or HLED; shown on the page); pages -> <outdir>/page_NNN.png/.pdf (run_trigPages.sh joins them).
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "PrettyCamera.h"
#include "TFile.h"
#include "TTree.h"
#include "TBox.h"
#include "TLatex.h"
#include "TStyle.h"
#include "TSystem.h"
#include "IEvent.h"
#include "IUtilities.h"
#include <fstream>
#include <sstream>
#include <algorithm>
void trigPages(const char* list, const char* outdir){
  gStyle->SetOptStat(0); gSystem->mkdir(outdir, kTRUE);
  TCanvas* c = PrettyCamera::Canvas("c"); int nPages = 0;
  std::ifstream in(list); std::string l;
  while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string night, file, label, tree; Long64_t e; ss >> night >> file >> e >> label >> tree; if(tree.empty()) tree = "Test";   // 5th column = tree (Test default, or HLED)
    TFile* f = TFile::Open(Form("/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output/%s/%s", night.c_str(), file.c_str()));
    TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get(tree.c_str()) : nullptr; if(!t){ printf("cannot read %s\n", l.c_str()); continue; }
    IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(e);
    std::vector<double> y(256, 0); int top = -1;
    TH2F* raw = PrettyCamera::NewCamera(Form("raw%d", nPages));
    for(int q = 0; q < 256; q++){ std::vector<Int_t> tr = ev->GetSignalValue(q); if(tr.size() < 512) continue; double p = 0; for(int s = 0; s < 100; s++) p += tr[s]; p /= 100;
      y[q] = p - *std::min_element(tr.begin() + 230, tr.begin() + 251); if(top < 0 || y[q] > y[top]) top = q;
      int x, yy; IPlotTools::FindBin(q, &x, &yy); raw->SetBinContent(x + 1, yy + 1, y[q]); }
    std::vector<Int_t> roi = ev->GetROIMusicID(); const int cell = roi.empty() ? -1 : roi[0]; const int m = cell >= 0 ? IUtilities::GetMUSICPosition(cell) : -1;
    double mb = -1e9; int mp = -1; for(int q = 8*m; q < 8*m + 8 && m >= 0; q++) if(y[q] > mb){ mb = y[q]; mp = q; }
    // the MUSIC's outline on the sky-up picture (its 8 pixels form a 2 x 4 block; checked)
    double x0 = 99, x1 = -99, y0 = 99, y1 = -99;
    for(int q = 8*m; q < 8*m + 8 && m >= 0; q++){ int x, yy; IPlotTools::FindBin(q, &x, &yy); x0 = std::min(x0, 15.0 - x); x1 = std::max(x1, 15.0 - x); y0 = std::min(y0, 15.0 - yy); y1 = std::max(y1, 15.0 - yy); }
    if(m >= 0 && !((x1 - x0 == 1 && y1 - y0 == 3) || (x1 - x0 == 3 && y1 - y0 == 1))) printf("WARNING MUSIC %d is not a 2 x 4 block (%g-%g, %g-%g)\n", m, x0, x1, y0, y1);
    c->Clear(); c->cd();
    TH2F* h = PrettyCamera::SkyUp(raw, Form("su%d", nPages)); double zmin = 0; for(int q = 0; q < 256; q++) zmin = std::min(zmin, y[q]);   // negative amplitudes would be drawn white (below the minimum)
    PrettyCamera::Style(h, "raw amplitude, samples 230-250 (ADC)", 10*floor(zmin/10));
    PrettyCamera::Draw(h, PrettyCamera::DataHorizonY(atoi(night.c_str())));
    if(m >= 0){ TBox* b1 = new TBox(x0 - 0.5, y0 - 0.5, x1 + 0.5, y1 + 0.5); b1->SetFillStyle(0); b1->SetLineColor(kBlack); b1->SetLineWidth(7); b1->Draw();
      TBox* b2 = new TBox(x0 - 0.5, y0 - 0.5, x1 + 0.5, y1 + 0.5); b2->SetFillStyle(0); b2->SetLineColor(kWhite); b2->SetLineWidth(3); b2->Draw(); }
    gPad->Update(); c->cd();
    const std::string stem = file.substr(0, file.size() - 5);
    TLatex tx; tx.SetNDC(); tx.SetTextFont(42); tx.SetTextSize(0.026);
    tx.DrawLatex(0.03, 0.965, Form("%s  %s  %s tree, entry %lld  -  %s", night.c_str(), stem.substr(stem.find('T') + 1).c_str(), tree.c_str(), e,
                 label.find("low") == 0 ? "trigger MUSIC below 240 ADC" : "normal event, for comparison"));
    tx.DrawLatex(0.03, 0.925, Form("box = recorded cell %d = MUSIC %d (P%d-%d, SIAB %d), best %d ADC;  brightest P%d %.0f ADC (MUSIC %d)",
                 cell, m, 8*m, 8*m + 7, m/2, (int)lround(mb), top, y[top], top/8));
    nPages++; c->SaveAs(Form("%s/page_%03d.png", outdir, nPages)); c->SaveAs(Form("%s/page_%03d.pdf", outdir, nPages));
    printf("%s %s %s E%lld %s: cell %d MUSIC %d best P%d %.0f ADC; brightest P%d %.0f ADC MUSIC %d\n", night.c_str(), stem.c_str(), tree.c_str(), e, label.c_str(), cell, m, mp, mb, top, y[top], top/8);
    delete ev; f->Close(); delete f; }
  printf("trigPages: %d pages\n", nPages);
}
