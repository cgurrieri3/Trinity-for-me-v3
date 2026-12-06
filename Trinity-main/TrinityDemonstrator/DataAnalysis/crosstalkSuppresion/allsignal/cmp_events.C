// R2 check: every event stored in multisiab/scan_all for the night is in the new scan with identical raw traces and old branches
#include "TFile.h"
#include "TTree.h"
#include <map>
#include <string>
void cmp_events(const char* oldf, const char* newf){
  TFile fo(oldf), fn(newf); TTree* to = (TTree*)fo.Get("events"); TTree* tn = (TTree*)fn.Get("events");
  static Short_t ro[256*512], rn[256*512]; char fileo[256], filen[256]; Long64_t eo, en; Int_t seto[2], setn[2], topo, topn, nco, ncn, whyo, whyn, fc, sn; Float_t ao, an;
  to->SetBranchAddress("raw", ro); to->SetBranchAddress("file", fileo); to->SetBranchAddress("entry", &eo); to->SetBranchAddress("set", seto); to->SetBranchAddress("brightest", &topo); to->SetBranchAddress("nc", &nco); to->SetBranchAddress("brightest_ADC", &ao); to->SetBranchAddress("stored_for", &whyo);
  tn->SetBranchAddress("raw", rn); tn->SetBranchAddress("file", filen); tn->SetBranchAddress("entry", &en); tn->SetBranchAddress("set", setn); tn->SetBranchAddress("brightest", &topn); tn->SetBranchAddress("nc", &ncn); tn->SetBranchAddress("brightest_ADC", &an); tn->SetBranchAddress("stored_for", &whyn);
  tn->SetBranchAddress("forced", &fc); tn->SetBranchAddress("set_new", &sn);
  std::map<std::string, Long64_t> idx; long nf = 0, nnew[4] = {0};
  for(Long64_t i = 0; i < tn->GetEntries(); i++){ tn->GetEntry(i); idx[std::string(filen) + " " + std::to_string(en)] = i; if(fc) nf++; if((whyn >> 12) & 15) for(int k = 0; k < 4; k++) if(whyn & (1 << (12 + k))) nnew[k]++; }
  long found = 0, missing = 0, rawbad = 0, brbad = 0;
  for(Long64_t i = 0; i < to->GetEntries(); i++){ to->GetEntry(i); auto it = idx.find(std::string(fileo) + " " + std::to_string(eo)); if(it == idx.end()){ missing++; printf("MISSING %s %lld\n", fileo, eo); continue; }
    found++; tn->GetEntry(it->second); bool same = true; for(int k = 0; k < 256*512; k++) if(ro[k] != rn[k]){ same = false; break; } if(!same) rawbad++;
    if(seto[0] != setn[0] || seto[1] != setn[1] || topo != topn || nco != ncn || ao != an || whyo != (whyn & 4095)) brbad++; }
  printf("old stored %lld, new stored %lld (forced %ld, new-set bits %ld %ld %ld %ld); old found %ld missing %ld; raw differ %ld; old branches differ %ld\n", to->GetEntries(), tn->GetEntries(), nf, nnew[0], nnew[1], nnew[2], nnew[3], found, missing, rawbad, brbad);
}
