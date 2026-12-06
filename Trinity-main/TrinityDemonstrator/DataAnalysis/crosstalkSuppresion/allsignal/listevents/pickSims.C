// =====================================================================================
//  pickSims.C  (crosstalkremoval/allsignal/listevents, new 2026-11-24)
//  User 2026-11-23: "some sample simulated events run through the crosstalk - lets go with 100".
//  Rule (mine, for the user's OK): every 20260924_taudavid _tdem file (all Tilt_90, parallel layout: Test entry k = Sim entry k,
//  trinity-sim-tree-not-parallel-to-events memory) -> every Sim entry with triggered == 1 is a candidate; candidates already in
//  the gif list (exclude file) are dropped; then N showers are drawn uniformly at random (TRandom3 seed PS_SEED, default 20261124)
//  with at most one per file. Only the split Sim branches "triggered" and "neutrinoenergy" are read (no traces).
//  Output: CSV in the EventGifs.txt format "Output,File,Event" (name SimR001..), sorted by neutrino energy (lowest first),
//  + <out>.population.txt (number of files / triggered showers read).
//  Usage: run_listevents.sh pick <N> <out.csv>
// =====================================================================================
#include <TFile.h>
#include <TTree.h>
#include <TRandom3.h>
#include <TSystem.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <set>
#include <map>
#include <vector>
#include <string>
#include <algorithm>

void pickSims(const char* fileList, const char* excludeCsv, int N, const char* outCsv){
  setvbuf(stdout, NULL, _IOLBF, 0);
  const char* sv = gSystem->Getenv("PS_SEED"); const unsigned seed = sv ? atoi(sv) : 20261124;
  // already listed rows (path + entry; /cedar = /projects/.../TrinityDemonstrator as the gif tool's mount)
  const std::string cedar = "/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator";
  std::set<std::string> excl; { std::ifstream in(excludeCsv); std::string l;
    while(std::getline(in, l)){ std::stringstream ss(l); std::string n, p, e; if(!std::getline(ss, n, ',') || !std::getline(ss, p, ',') || !std::getline(ss, e, ',')) continue;
      if(p.rfind("/cedar", 0) == 0) p = cedar + p.substr(6); excl.insert(p + " " + std::to_string(atol(e.c_str()))); } }
  std::vector<std::string> files; { std::ifstream in(fileList); std::string l; while(std::getline(in, l)) if(!l.empty()) files.push_back(l); }
  struct Cand { int file; long entry; float enu; };
  std::vector<Cand> cand; int nRead = 0, nBad = 0, nTrig = 0, nExcl = 0; long nThrown = 0;
  for(size_t i = 0; i < files.size(); i++){
    TFile* f = TFile::Open(files[i].c_str()); TTree* s = (f && !f->IsZombie()) ? (TTree*)f->Get("Sim") : nullptr;
    if(!s){ nBad++; printf("WARNING unreadable %s\n", files[i].c_str()); if(f) f->Close(); continue; }
    Bool_t trig = 0; Float_t enu = 0; s->SetBranchStatus("*", 0); s->SetBranchStatus("triggered", 1); s->SetBranchStatus("neutrinoenergy", 1);
    s->SetBranchAddress("triggered", &trig); s->SetBranchAddress("neutrinoenergy", &enu);
    for(Long64_t e = 0; e < s->GetEntries(); e++){ s->GetEntry(e); nThrown++; if(!trig) continue; nTrig++;
      if(excl.count(files[i] + " " + std::to_string((long)e))){ nExcl++; continue; } cand.push_back({(int)i, (long)e, enu}); }
    nRead++; f->Close(); delete f;
    if(nRead % 100 == 0) printf("pickSims: %d files read, %d triggered so far\n", nRead, nTrig); }
  // uniform over candidates, at most one per file
  TRandom3 rng(seed); std::vector<int> order(cand.size()); for(size_t k = 0; k < cand.size(); k++) order[k] = k;
  for(int k = (int)order.size() - 1; k > 0; k--){ const int j = rng.Integer(k + 1); std::swap(order[k], order[j]); }
  std::set<int> usedFile; std::vector<Cand> pick;
  for(int k : order){ if((int)pick.size() >= N) break; if(usedFile.count(cand[k].file)) continue; usedFile.insert(cand[k].file); pick.push_back(cand[k]); }
  std::sort(pick.begin(), pick.end(), [](const Cand& a, const Cand& b){ return a.enu < b.enu; });
  FILE* o = fopen(outCsv, "w"); fprintf(o, "Output,File,Event\n");
  for(size_t k = 0; k < pick.size(); k++) fprintf(o, "SimR%03zu,%s,%ld\n", k + 1, files[pick[k].file].c_str(), pick[k].entry);
  fclose(o);
  FILE* p = fopen(TString::Format("%s.population.txt", outCsv), "w");
  fprintf(p, "# pickSims.C %s seed %u\nfiles_listed %zu files_read %d unreadable %d thrown %ld triggered %d excluded_in_giflist %d candidates %zu picked %zu\n",
          TDatime().AsSQLString(), seed, files.size(), nRead, nBad, nThrown, nTrig, nExcl, cand.size(), pick.size());
  fprintf(p, "# picked: name neutrino_energy_GeV file entry\n");
  for(size_t k = 0; k < pick.size(); k++) fprintf(p, "SimR%03zu %.4g %s %ld\n", k + 1, pick[k].enu, gSystem->BaseName(files[pick[k].file].c_str()), pick[k].entry);
  fclose(p);
  printf("pickSims: %d files read (%d unreadable), %ld thrown, %d triggered, %d already in the gif list, %zu picked -> %s\n", nRead, nBad, nThrown, nTrig, nExcl, pick.size(), outCsv);
}
