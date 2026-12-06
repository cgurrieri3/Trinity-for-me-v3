// noFallbackTest.C (2026-11-24, TEST ONLY - the model is not changed): what if the trigger SIAB never falls back to the brightest pixel's
// SIAB? Runs every listed Test entry three times with the TEST COPY dev/nofallback/CrosstalkRemoval.h (== master 31a54f29 except
// AS_TRIGRULE 3/4, see its diff_vs_master.txt):
//   default  AS_TRIGRULE 0 = the current model: the cell's SIAB has no pixel >= 240 ADC -> trigger SIAB = brightest pixel's SIAB (fallback 2)
//   A        AS_TRIGRULE 3 = no fallback, same rules: the cell's SIAB stays the trigger SIAB (in a fallback event it then has no primaries)
//   B        AS_TRIGRULE 4 = no fallback + the cell MUSIC's brightest pixel is a primary at any amplitude (its SIAB fitted first in its quadrant)
// Quality (same arithmetic as applyAllSignal.C:80-84): per pixel rms of (pedestal - trace) in -50..700 ns after the quadrant's tref,
// divided by the pixel's own pedestal rms (0-99); 1.0 = noise only. PAIRED: one window per quadrant for all three runs (the earliest
// tref of that quadrant in any run), pixels readable + not flat + non-primary in ALL three runs, in quadrants touched by any run.
// Output: one EV line per entry per run + one CMP line per entry (key = value pairs, parse with awk).
#include "/home/sstepanoff3/crosstalkremoval/allsignal/dev/nofallback/CrosstalkRemoval.h"
#include "IEvent.h"
#include <TFile.h>
#include <TTree.h>
#include <TStopwatch.h>
#include <fstream>
#include <sstream>

void noFallbackTest(const char* list, const char* mergedDir, const char* library)
{
  using namespace xtr;
  Model M; if(!M.Open(library)){ printf("cannot open library %s\n", library); return; }
  Settings base = Settings::FromEnv(); base.verbose = 0;
  const int rules[3] = {0, 3, 4}; const char* name[3] = {"default", "A", "B"};
  printf("SETTINGS(default) %s\n", base.Text().c_str());
  std::ifstream in(list); std::string line, openPath; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = new IEvent();
  while(std::getline(in, line)){
    if(line.empty() || line[0] == '#') continue;
    std::istringstream ss(line); std::string night, file; long long entry; ss >> night >> file >> entry;
    const std::string path = std::string(mergedDir) + "/" + night + "/" + file;
    if(path != openPath){ if(f) f->Close(); f = TFile::Open(path.c_str(), "READ"); t = f ? (TTree*)f->Get("Test") : nullptr; openPath = path;
      if(t) t->SetBranchAddress("Events", &ev); }
    if(!t){ printf("MISSING %s\n", path.c_str()); continue; }
    t->GetEntry(entry);
    const std::vector<std::vector<Int_t>> raw = ev->GetSignalValue(); const std::vector<Int_t> roi = ev->GetROIMusicID();
    Result r[3]; double secs[3];
    for(int v = 0; v < 3; v++){ Settings s = base; s.trigRule = rules[v]; TStopwatch sw; r[v] = M.Correct(raw, roi, s); secs[v] = sw.CpuTime(); }
    const std::string id = night + " " + file + " " + std::to_string(entry);
    bool okAll = true; for(int v = 0; v < 3; v++) if(!r[v].ok || r[v].corrected.size() != (size_t)NPIX*NS) okAll = false;
    for(int v = 0; v < 3; v++){
      int nc = 0, nneg = 0, ncyc = 0; std::string ks, qs;
      for(const SIABFit& S : r[v].siabs){ if(!S.converged && !S.cycled) nc++; if(S.cycled) ncyc++; if(S.K.K < 0) nneg++;
        ks += Form("%sS%d%s:%.3f", ks.empty() ? "" : ",", S.siab, S.trigger ? "T" : "", S.K.K); }
      for(const QuadFit& Q : r[v].quads){ if(!Q.converged && !Q.cycled) nc++; if(Q.cycled) ncyc++; if(Q.scQ < 0) nneg++;
        qs += Form("%sQ%d:%.3f", qs.empty() ? "" : ",", Q.q, Q.scQ); }
      printf("EV %s run=%s ok=%d trigCell=%d cellBest=%.1f cellTop=%d trigSIAB=%d fallback=%d kept=%d brightest=%d brightADC=%.1f nPrim=%d nSIAB=%zu nQuad=%zu notConv=%d cyc=%d Kneg=%d sec=%.2f K=%s KQ=%s flags=%s\n",
             id.c_str(), name[v], r[v].ok, r[v].trigCell, r[v].cellBest, r[v].cellTop, r[v].trigSIAB, r[v].trigFallback, r[v].trigNoPass, r[v].brightest,
             r[v].brightest >= 0 ? r[v].pix[r[v].brightest].yRaw : NAN, r[v].nPrim, r[v].siabs.size(), r[v].quads.size(), nc, ncyc, nneg, secs[v],
             ks.empty() ? "-" : ks.c_str(), qs.empty() ? "-" : qs.c_str(), r[v].Flags().c_str()); }
    if(!okAll){ printf("CMP %s okAll=0\n", id.c_str()); continue; }
    // identical check vs default
    double dA = 0, dB = 0;
    for(size_t k = 0; k < r[0].corrected.size(); k++){ dA = std::max(dA, std::fabs(r[1].corrected[k] - r[0].corrected[k])); dB = std::max(dB, std::fabs(r[2].corrected[k] - r[0].corrected[k])); }
    // paired quality
    const std::vector<Pixel>& P0 = r[0].pix;
    double tq[4]; for(int q = 0; q < 4; q++) tq[q] = 1e300;
    for(int v = 0; v < 3; v++) for(const QuadFit& Q : r[v].quads) tq[Q.q] = std::min(tq[Q.q], Q.tref);
    double sB = 0, sA[3] = {0, 0, 0}; int m = 0; double sBq[4] = {0,0,0,0}, sAq[3][4] = {{0}}; int mq[4] = {0,0,0,0};
    for(int c = 0; c < NPIX; c++){
      if(!P0[c].ok || !P0[c].use || P0[c].rms <= 0) continue; const int q = P0[c].quad; if(q < 0 || tq[q] > 1e299) continue;
      bool prim = false; for(int v = 0; v < 3; v++) if(r[v].pix[c].primary) prim = true; if(prim) continue;
      double pc[3]; for(int v = 0; v < 3; v++){ double s = 0; for(int n = 0; n <= 99; n++) s += r[v].corrected[c*NS + n]; pc[v] = s/100; }
      double b = 0, a[3] = {0, 0, 0}; int k = 0;
      for(int n = 0; n < NS; n++){ const double u = 10.0*n - tq[q]; if(u < kResFirst || u > kResLast) continue;
        const double yb = P0[c].ped - raw[c][n]; b += yb*yb; for(int v = 0; v < 3; v++){ const double ya = pc[v] - r[v].corrected[c*NS + n]; a[v] += ya*ya; } k++; }
      if(!k) continue;
      const double rb = sqrt(b/k)/P0[c].rms; sB += rb; sBq[q] += rb; mq[q]++; m++;
      for(int v = 0; v < 3; v++){ const double ra = sqrt(a[v]/k)/P0[c].rms; sA[v] += ra; sAq[v][q] += ra; } }
    std::string perq;
    for(int q = 0; q < 4; q++) if(mq[q]) perq += Form(" Q%d=%.3f/%.3f/%.3f/%.3f(%d)", q, sBq[q]/mq[q], sAq[0][q]/mq[q], sAq[1][q]/mq[q], sAq[2][q]/mq[q], mq[q]);
    printf("CMP %s okAll=1 fallbackDefault=%d maxDiffA=%.4f maxDiffB=%.4f npx=%d before=%.4f default=%.4f A=%.4f B=%.4f perQuad(before/default/A/B)%s\n",
           id.c_str(), r[0].trigFallback, dA, dB, m, m ? sB/m : NAN, m ? sA[0]/m : NAN, m ? sA[1]/m : NAN, m ? sA[2]/m : NAN, perq.c_str());
    fflush(stdout);
  }
  if(f) f->Close();
}
