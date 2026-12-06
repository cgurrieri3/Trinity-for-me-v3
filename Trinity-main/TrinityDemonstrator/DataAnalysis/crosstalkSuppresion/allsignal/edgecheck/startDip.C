// startDip.C (scratch, 2026-11-23): is the template edge artefact the start of every trace?
// (1) raw: mean of (pedestal(0-99) - raw(n)), n = 0..29, over pixels of QUIET Test entries (camera max amplitude < 150 ADC),
//     and over quiet pixels (< 100 ADC) whose SIAB has a bright mate (> 500 ADC) - if the two agree, the dip is not crosstalk.
// (2) corrected vs raw (same entry of the Merged_cr_ file): mean (stored - raw)(n) over the pixels the model changed,
//     split by the entry's number of primaries (pixels the model changed with an own amplitude > 240 ADC are not counted).
#include <TFile.h>
#include <TTree.h>
#include <cstdio>
#include <vector>
#include <cmath>
#include "IEvent.h"
using std::vector;
static double Ped(const vector<Int_t>& t){ double s = 0; for(int n = 0; n < 100; n++) s += t[n]; return s/100; }
static double Rms(const vector<Int_t>& t, double p){ double s = 0; for(int n = 0; n < 100; n++) s += (t[n]-p)*(t[n]-p); return sqrt(s/100); }
static double Amp(const vector<Int_t>& t, double p){ double m = 1e9; for(int n = 230; n <= 250; n++) m = std::min(m, (double)t[n]); return p - m; }
void startDip(const char* rawf, const char* corf){
  const int NS = 30;
  TFile fr(rawf); TTree* tr = (TTree*)fr.Get("Test"); IEvent* er = new IEvent(); tr->SetBranchAddress("Events", &er);
  TFile fc(corf); TTree* tc = (TTree*)fc.Get("Test"); IEvent* ec = new IEvent(); tc->SetBranchAddress("Events", &ec);
  Bool_t isCor = 0; tc->SetBranchAddress("isCrosstalkCorrected", &isCor);
  vector<double> qs(NS, 0), bs(NS, 0); long nq = 0, nb = 0, nqEv = 0;
  const int NG = 4; const char* gname[NG] = {"1-4 primaries", "5-19", "20-63", ">= 64"};
  vector<vector<double>> cs(NG, vector<double>(NS + 1, 0)); vector<long> cn(NG, 0), ce(NG, 0);
  for(Long64_t i = 0; i < tr->GetEntries(); i++){
    tr->GetEntry(i); tc->GetEntry(i);
    vector<double> p(256, 0), a(256, 0); vector<int> ok(256, 0); double amax = 0, asum = 0;
    for(int c = 0; c < 256; c++){ vector<Int_t> t = er->GetSignalValue(c); if((int)t.size() < 512) continue;
      p[c] = Ped(t); if(Rms(t, p[c]) < 3) continue; ok[c] = 1; a[c] = Amp(t, p[c]); amax = std::max(amax, a[c]); asum += a[c]; }
    if(asum/256 > 400) continue;                                              // flash-like: leave out
    nqEv++; for(int c = 0; c < 256; c++){ if(!ok[c]) continue; double sm = 0; for(int m = 16*(c/16); m < 16*(c/16) + 16; m++) if(ok[m]) sm = std::max(sm, a[m]); if(sm >= 100) continue; vector<Int_t> t = er->GetSignalValue(c); for(int n = 0; n < NS; n++) qs[n] += p[c] - t[n]; nq++; }
    for(int c = 0; c < 256; c++){ if(!ok[c] || a[c] > 100) continue; bool bright = false;
      for(int m = 16*(c/16); m < 16*(c/16) + 16; m++) if(m != c && ok[m] && a[m] > 500) bright = true;
      if(bright){ vector<Int_t> t = er->GetSignalValue(c); for(int n = 0; n < NS; n++) bs[n] += p[c] - t[n]; nb++; } }
    if(!isCor) continue;
    int nprim = 0; for(int c = 0; c < 256; c++) if(ok[c] && a[c] > 240) nprim++;   // the model's primary rule, raw amplitude (approx.)
    if(nprim == 0) continue;
    int g = nprim < 5 ? 0 : nprim < 20 ? 1 : nprim < 64 ? 2 : 3; ce[g]++;
    for(int c = 0; c < 256; c++){ if(!ok[c] || a[c] > 240) continue; vector<Int_t> t = er->GetSignalValue(c), u = ec->GetSignalValue(c);
      bool changed = false; for(int n = 0; n < 512; n++) if(t[n] != u[n]){ changed = true; break; } if(!changed) continue;
      for(int n = 0; n < NS; n++) cs[g][n] += u[n] - t[n];
      double d = 0; for(int n = 0; n < 100; n++) d += u[n] - t[n]; cs[g][NS] += d/100; cn[g]++; }
  }
  printf("# (1) raw, mean of pedestal(0-99) - raw(n) [ADC], %s\n", rawf);
  printf("#   pixels in a quiet SIAB (every SIAB pixel < 100 ADC), non-flash entries: %ld entries, %ld pixel traces;  quiet pixels next to a bright mate (> 500 ADC): %ld pixel traces\n", nqEv, nq, nb);
  printf("# n   quiet_entries   next_to_bright_mate\n");
  for(int n = 0; n < NS; n++) printf("%2d %9.2f %9.2f\n", n, nq ? qs[n]/nq : NAN, nb ? bs[n]/nb : NAN);
  printf("# (2) corrected file %s: mean stored - raw (n) [ADC] over changed non-primary pixels (raw amplitude <= 240), by primaries in the entry\n", corf);
  printf("# n"); for(int g = 0; g < NG; g++) printf("  %s(%ld ent, %ld px)", gname[g], ce[g], cn[g]); printf("\n");
  for(int n = 0; n < NS; n++){ printf("%2d", n); for(int g = 0; g < NG; g++) printf(" %9.2f", cn[g] ? cs[g][n]/cn[g] : NAN); printf("\n"); }
  printf("ped"); for(int g = 0; g < NG; g++) printf(" %9.2f", cn[g] ? cs[g][NS]/cn[g] : NAN); printf("   <- pedestal shift = mean over samples 0-99\n");
}
