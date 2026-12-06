// trigCheck.C (allsignal/trigcheck, 2026-11-17): for events with the trigger cell's SIAB below 240 ADC (scan trig_fallback 2) and normal
// events (fallback 0), what the triggered MUSIC holds: its best pixel in 230-250 (the scan's amplitude), its best pixel anywhere in 100-400
// and that pixel's peak sample, the sum of its 8 pixels' amplitudes in 230-250, and the peak sample of the camera's brightest pixel.
// Input "night file entry cell fallback". Also prints the cell -> MUSIC -> pixels map (IUtilities::GetMUSICPosition).
#include "TFile.h"
#include "TTree.h"
#include "IEvent.h"
#include "IUtilities.h"
#include <fstream>
#include <sstream>
#include <algorithm>
void trigCheck(const char* list, const char* out){
  printf("cell -> MUSIC -> pixels -> SIAB:"); for(int c = 0; c < 32; c++){ int m = IUtilities::GetMUSICPosition(c); printf(" %d:M%d(P%d-%d,S%d)", c, m, 8*m, 8*m+7, m/2); } printf("\n");
  FILE* fo = fopen(out, "w"); fprintf(fo, "# night file entry cell fallback best_230_250 best_100_400 t_best_100_400 sum8_230_250 n_pix_ge100_230_250 brightest brightest_ADC t_brightest\n");
  std::ifstream in(list); std::string l, curF; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = new IEvent();
  while(std::getline(in, l)){ std::istringstream ss(l); std::string n, fn; Long64_t e; int cell, fb; ss >> n >> fn >> e >> cell >> fb;
    if(fn != curF){ if(f){ f->Close(); delete f; } f = TFile::Open(Form("/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output/%s/%s", n.c_str(), fn.c_str()));
      t = (TTree*)f->Get("Test"); t->SetBranchAddress("Events", &ev); curF = fn; }
    t->GetEntry(e); const int m = IUtilities::GetMUSICPosition(cell);
    double y[256], ped[256]; int bestPix = -1; std::vector<std::vector<Int_t>> tr(256);
    for(int c = 0; c < 256; c++){ tr[c] = ev->GetSignalValue(c); double p = 0; for(int s = 0; s < 100; s++) p += tr[c][s]; ped[c] = p/100;
      y[c] = ped[c] - *std::min_element(tr[c].begin() + 230, tr[c].begin() + 251); if(bestPix < 0 || y[c] > y[bestPix]) bestPix = c; }
    double b1 = -1e9, b2 = -1e9, sum = 0; int tb = -1, nge = 0;
    for(int c = 8*m; c < 8*m + 8; c++){ b1 = std::max(b1, y[c]); sum += y[c]; if(y[c] >= 100) nge++;
      for(int s = 100; s <= 400; s++) if(ped[c] - tr[c][s] > b2){ b2 = ped[c] - tr[c][s]; tb = s; } }
    int tB = std::min_element(tr[bestPix].begin() + 100, tr[bestPix].begin() + 401) - tr[bestPix].begin();
    fprintf(fo, "%s %s %lld %d %d %.0f %.0f %d %.0f %d %d %.0f %d\n", n.c_str(), fn.c_str(), e, cell, fb, b1, b2, tb, sum, nge, bestPix, y[bestPix], tB); }
  fclose(fo); }
