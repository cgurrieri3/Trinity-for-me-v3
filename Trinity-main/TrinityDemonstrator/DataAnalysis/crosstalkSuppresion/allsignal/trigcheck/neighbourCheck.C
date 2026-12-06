// neighbourCheck.C (allsignal/trigcheck, 2026-11-17): is the recorded trigger cell (ROIMusicID) of entry e the one of a NEIGHBOURING entry?
// For each listed event: the MUSIC of the brightest pixel (raw amplitude, 230-250) of entries e-1, e, e+1 and their recorded cells' MUSICs.
// Input "night file entry cell fallback". Output per event: fallback, MUSIC(cell e), brightest MUSIC of e-1, e, e+1, MUSIC(cell e-1), MUSIC(cell e+1).
#include "TFile.h"
#include "TTree.h"
#include "IEvent.h"
#include "IUtilities.h"
#include <fstream>
#include <sstream>
#include <algorithm>
int BrightMusic(IEvent* ev){ int best = -1; double by = -1e9; for(int c = 0; c < 256; c++){ std::vector<Int_t> tr = ev->GetSignalValue(c); if(tr.size() < 512) continue;
  double p = 0; for(int s = 0; s < 100; s++) p += tr[s]; p /= 100; const double y = p - *std::min_element(tr.begin() + 230, tr.begin() + 251); if(y > by){ by = y; best = c; } } return best/8; }
int CellMusic(IEvent* ev){ std::vector<Int_t> r = ev->GetROIMusicID(); return r.empty() ? -1 : IUtilities::GetMUSICPosition(r[0]); }
void neighbourCheck(const char* list, const char* out){
  FILE* fo = fopen(out, "w"); fprintf(fo, "# night file entry fallback cellM_e brightM_prev brightM_e brightM_next cellM_prev cellM_next\n");
  std::ifstream in(list); std::string l, curF; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = new IEvent();
  while(std::getline(in, l)){ std::istringstream ss(l); std::string n, fn; Long64_t e; int cell, fb; ss >> n >> fn >> e >> cell >> fb;
    if(fn != curF){ if(f){ f->Close(); delete f; } f = TFile::Open(Form("/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output/%s/%s", n.c_str(), fn.c_str()));
      t = (TTree*)f->Get("Test"); t->SetBranchAddress("Events", &ev); curF = fn; }
    int bm[3] = {-9, -9, -9}, cm[3] = {-9, -9, -9};
    for(int d = -1; d <= 1; d++){ const Long64_t k = e + d; if(k < 0 || k >= t->GetEntries()) continue; t->GetEntry(k); bm[d+1] = BrightMusic(ev); cm[d+1] = CellMusic(ev); }
    fprintf(fo, "%s %s %lld %d %d %d %d %d %d %d\n", n.c_str(), fn.c_str(), e, fb, cm[1], bm[0], bm[1], bm[2], cm[0], cm[2]); }
  fclose(fo); }
