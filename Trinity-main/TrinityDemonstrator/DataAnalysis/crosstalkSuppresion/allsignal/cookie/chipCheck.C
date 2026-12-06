// chipCheck.C (allsignal/cookie, 2026-11-20): for a list "night file entry ...", per event: camera median raw amplitude (pedestal 0-99 minus
// min of 230-250, litCheck.C), the pixels with amplitude < 0.2 x that median (the "chocolate chips" when the event is a flash), and how many of
// scanAllSignal.C's 20 fixed channels have rms < 3 ADC in samples 150-219 (the scan's f_flat state, >= 15) and in samples 0-99.
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "TFile.h"
#include "TTree.h"
#include <fstream>
#include <sstream>
#include <algorithm>
const int kCh20[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};   // scanAllSignal.C:100
double Rms(const std::vector<Int_t>& t, int a, int b){ double m = 0, q = 0; for(int n = a; n <= b; n++) m += t[n]; m /= (b - a + 1); for(int n = a; n <= b; n++) q += (t[n]-m)*(t[n]-m); return sqrt(q/(b - a + 1)); }
void chipCheck(const char* list){
  const char* D = "/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output";
  std::ifstream in(list); std::string l;
  while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string night, file; long long e; ss >> night >> file >> e;
    TFile* f = TFile::Open(Form("%s/%s/%s", D, night.c_str(), file.c_str())); std::string tree = "Test"; ss >> tree; TTree* t = (TTree*)f->Get(tree.c_str()); IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(e);
    std::vector<double> amp(256, -1e9), a; std::vector<std::vector<Int_t>> tr(256);
    for(int q = 0; q < 256; q++){ tr[q] = ev->GetSignalValue(q); if(tr[q].size() < 512) continue; double p = 0; for(int n = 0; n < 100; n++) p += tr[q][n]; p /= 100;
      amp[q] = p - *std::min_element(tr[q].begin() + 230, tr[q].begin() + 251); a.push_back(amp[q]); }
    std::sort(a.begin(), a.end()); const double med = a[a.size()/2];
    std::string chips; int nIn = 0, nOut = 0; for(int q = 0; q < 256; q++) if(amp[q] > -1e8 && amp[q] < 0.2*med){ bool in20 = std::find(kCh20, kCh20 + 20, q) != kCh20 + 20; chips += std::to_string(q) + (in20 ? "" : "*") + " "; (in20 ? nIn : nOut)++; }
    int n150 = 0, n0 = 0; for(int c : kCh20){ if(tr[c].size() < 512) continue; if(Rms(tr[c], 150, 219) < 3) n150++; if(Rms(tr[c], 0, 99) < 3) n0++; }
    // pattern B (found 2026-11-20 in 20250326 flashes): the same counts for its 20 channels; all = every pixel flat in 150-219
    const int kChB[20] = {12, 22, 25, 44, 54, 57, 81, 94, 113, 126, 140, 150, 153, 172, 182, 185, 209, 222, 241, 254};
    int nB150 = 0, nB0 = 0, nAll150 = 0; for(int c : kChB){ if(tr[c].size() < 512) continue; if(Rms(tr[c], 150, 219) < 3) nB150++; if(Rms(tr[c], 0, 99) < 3) nB0++; }
    for(int c = 0; c < 256; c++) if(tr[c].size() >= 512 && Rms(tr[c], 150, 219) < 3) nAll150++;
    printf("%s %s %s E%lld | B flat in 150-219: %d, in 0-99: %d | all pixels flat in 150-219: %d | ", night.c_str(), tree.c_str(), file.substr(file.find('T') + 1, 8).c_str(), e, nB150, nB0, nAll150);
    printf("%s %s E%lld median %.0f | 20ch flat in 150-219: %d, in 0-99: %d", night.c_str(), file.substr(file.find('T') + 1, 8).c_str(), e, med, n150, n0);
    if(med > 300) printf(" | chips (amp < 0.2 median): %d of the 20 + %d others: %s", nIn, nOut, chips.c_str());
    printf("\n"); delete ev; f->Close(); }
}
