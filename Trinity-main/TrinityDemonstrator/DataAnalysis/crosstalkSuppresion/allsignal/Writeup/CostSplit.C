// CostSplit.C (allsignal/Writeup, 2026-11-16): CPU seconds of the crosstalk model per entry of a Merged_fc_cr_ file, split by the number of
// primaries (CrosstalkFit.n_primaries; CrosstalkFit.seconds = the model's time for that entry, ApplyCorrections.cpp Process()).
// Bins: 0-16, 17-64, 65-191, 192-256 primaries (>= 192 = whole-camera flashes: every SIAB holds primaries).
// Writes one line per tree and bin to stdout; make_writeup.sh saves it as build/cost_split.txt (read by make_numbers.sh).
//   root -l -b -q 'CostSplit.C("<file>", "<label>")'
#include <TFile.h>
#include <TTree.h>
#include <cstdio>
void CostSplit(const char* fn, const char* label){
  TFile* f = TFile::Open(fn, "READ"); if(!f || f->IsZombie()){ printf("ERROR cannot open %s\n", fn); return; }
  const int lo[5] = {0, 17, 65, 192, 257};
  for(const char* tn : {"CrosstalkFit", "CrosstalkFit_HLED"}){
    TTree* t = (TTree*)f->Get(tn); if(!t){ printf("%s %s missing\n", label, tn); continue; }
    Int_t np = 0; Float_t s = 0; t->SetBranchAddress("n_primaries", &np); t->SetBranchAddress("seconds", &s);
    double S[4] = {0}, mx[4] = {0}; long N[4] = {0}; double tot = 0;
    for(Long64_t i = 0; i < t->GetEntries(); i++){ t->GetEntry(i); tot += s;
      for(int k = 0; k < 4; k++) if(np >= lo[k] && np < lo[k+1]){ S[k] += s; N[k]++; if(s > mx[k]) mx[k] = s; } }
    printf("%s %s entries %lld total_s %.0f\n", label, tn, t->GetEntries(), tot);
    for(int k = 0; k < 4; k++) printf("%s %s bin %d-%d entries %ld seconds %.0f share_pct %.1f mean_s %.1f max_s %.0f\n", label, tn, lo[k], lo[k+1]-1,
                                     N[k], S[k], tot > 0 ? 100*S[k]/tot : 0, N[k] ? S[k]/N[k] : 0, mx[k]); }
  f->Close(); }
