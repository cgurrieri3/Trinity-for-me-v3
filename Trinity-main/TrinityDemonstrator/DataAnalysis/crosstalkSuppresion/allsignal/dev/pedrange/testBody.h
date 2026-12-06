// testBody.h (allsignal/dev/pedrange, 2026-11-17): run the included model on a list "night file entry" of RAW merged-file Test entries,
// write one text line per event (flags, primaries, readable / used pixels, hash of the corrected traces) + the corrected traces (binary).
// Included by testOld.C (frozen 1201fe87 header) and testNew.C (current header, AS_PEDRANGE from the environment). Flash-like events
// (median raw amplitude of the camera >= 100 ADC) are skipped: a flash costs ~20 min.
#include <TFile.h>
#include <TTree.h>
#include <TSystem.h>
#include "IEvent.h"
#include <fstream>
#include <sstream>
void RunList(const char* list, const char* outTxt, const char* outBin){
  setvbuf(stdout, NULL, _IOLBF, 0);
  xtr::Model m; if(!m.Open("../../../library/CrosstalkTemplates_v1.root")) return;
  xtr::Settings s = xtr::Settings::FromEnv(); printf("settings: %s\n", s.Text().c_str());
  FILE* ft = fopen(outTxt, "w"); FILE* fb = fopen(outBin, "wb"); fprintf(ft, "# settings %s\n", s.Text().c_str());
  std::ifstream in(list); std::string l;
  while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream ss(l); std::string night, file; Long64_t e; ss >> night >> file >> e;
    TFile* f = TFile::Open(Form("/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output/%s/%s", night.c_str(), file.c_str()));
    TTree* t = f ? (TTree*)f->Get("Test") : nullptr; if(!t){ printf("cannot read %s\n", l.c_str()); continue; }
    IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(e);
    std::vector<double> yv; for(int c = 0; c < 256; c++){ std::vector<Int_t> tr = ev->GetSignalValue(c); if(tr.size() < 512) continue; double p = 0; for(int n = 0; n < 100; n++) p += tr[n]; p /= 100;
      yv.push_back(p - *std::min_element(tr.begin() + 230, tr.begin() + 251)); }
    std::nth_element(yv.begin(), yv.begin() + yv.size()/2, yv.end()); const double med = yv.empty() ? 0 : yv[yv.size()/2];
    if(med >= 100){ fprintf(ft, "SKIP %s %s %lld flash-like median %.0f\n", night.c_str(), file.c_str(), e, med); delete ev; f->Close(); continue; }
    xtr::Result r = m.Correct(ev->GetSignalValue(), ev->GetROIMusicID(), s);
    std::string prim, nook, nouse; for(int c = 0; c < 256; c++){ const auto& P = r.pix[c];
      if(P.role == xtr::kPrimary) prim += std::to_string(c) + ","; if(!P.ok) nook += std::to_string(c) + ","; else if(!P.use) nouse += std::to_string(c) + ","; }
    unsigned long long h = 1469598103934665603ULL; for(double v : r.corrected){ const unsigned char* b = (const unsigned char*)&v; for(int k = 0; k < 8; k++){ h ^= b[k]; h *= 1099511628211ULL; } }
    fprintf(ft, "EV %s %s %lld flags %s prim %s notok %s notused %s hash %016llx\n", night.c_str(), file.c_str(), e, r.Flags().c_str(),
            prim.empty() ? "-" : prim.c_str(), nook.empty() ? "-" : nook.c_str(), nouse.empty() ? "-" : nouse.c_str(), h);
    fwrite(r.corrected.data(), sizeof(double), r.corrected.size(), fb);
    printf("%s %s E%lld: primaries [%s] not readable [%s] hash %016llx\n", night.c_str(), file.c_str(), e, prim.c_str(), nook.c_str(), h);
    delete ev; f->Close(); delete f; }
  fclose(ft); fclose(fb); }
