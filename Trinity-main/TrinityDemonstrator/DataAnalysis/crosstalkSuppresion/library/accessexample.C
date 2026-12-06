// =====================================================================================
//  accessexample.C  (crosstalkremoval Phase 4, new 2026-11-04) -- the example of library/ACCESS.md
//
//  Corrects ONE held-out unsaturated event of a source pixel using only the packed library (CrosstalkTemplates.h) and the raw
//  file, exactly the way applytemplates_camera.C does it from the text templates, and compares the result pixel by pixel with
//  that macro's camera_pe.txt (same event). Steps:
//    1 raw traces of all 256 channels; pedestal = mean of samples 0-99; y = pedestal - raw; a channel is used if its pedestal
//      is 3000-4100 ADC; a receiver with pedestal rms < 3 ADC is a flat channel and is not corrected (applytemplates_camera.C)
//    2 the source's peak sample k0 = largest y in samples 230-250; A and t0 from xtalk::FitPrimary with P<NNN>/primary
//    3 every SIAB mate (case mates_low if A < 1500 ADC, else mates_high) and every quadrant pixel (case quadrant):
//      raw'(n) = raw(n) + z(10 n - t0), z = A T or C (xtalk::Library::Predict); the pedestal is taken again from raw'
//    4 PE after = largest (pedestal' - raw') in samples 230-250 / 24.1 ADC, the "peak_after_PE" column of camera_pe.txt
//  Usage (rootandexact.sif, ExACT include path set):
//    root -l -b -q 'library/accessexample.C+("library/CrosstalkTemplates_v1.root",181,"library/PrimaryPixel181/data",0)'
//    the last argument: held-out image number; 0 = the first held-out event of response_unsat/events.txt
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "CrosstalkTemplates.h"
#include "../templates/rawpath.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include <TFile.h>
#include <TTree.h>
#include <fstream>
#include <sstream>

void accessexample(const char* library = "library/CrosstalkTemplates_v1.root", int SOURCE = 181, const char* data = "library/PrimaryPixel181/data", int IMAGE = 0)
{
  const int kPixels = 256, kSamples = 512, kPedFirst = 0, kPedLast = 99, W0 = 230, W1 = 250; const double kADCperPE = 24.1, kFlatADC = 3;
  // the event: a held-out row of events.txt
  std::string img, night, file, sample; long entry = -1;
  { std::ifstream in(Form("%s/response_unsat/events.txt", data)); std::string l;
    while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); std::string i, n, f, s; long e; is >> i >> n >> f >> e >> s;
      if(s != "heldout") continue; if(IMAGE > 0 && atoi(i.c_str()) != IMAGE) continue; img = i; night = n; file = f; entry = e; break; } }
  if(entry < 0){ printf("no held-out event %d in %s/response_unsat/events.txt\n", IMAGE, data); return; }
  // 1. raw traces
  TFile* f = TFile::Open(rawpath::resolve(file.c_str(), night.c_str(), rawpath::kArchive)); if(!f || f->IsZombie()){ printf("raw file not readable\n"); return; }
  TTree* t = (TTree*)f->Get("Test"); IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); t->GetEntry(entry);
  std::vector<std::vector<double>> raw(kPixels); std::vector<double> ped(kPixels, 0), rms(kPixels, 0); std::vector<bool> ok(kPixels, false);
  for(int c = 0; c < kPixels; c++){ std::vector<Int_t> tr = ev->GetSignalValue(c); if((int)tr.size() < kSamples) continue;
    double p = 0; for(int n = kPedFirst; n <= kPedLast; n++) p += tr[n]; p /= (kPedLast - kPedFirst + 1); if(p < 3000 || p > 4100) continue;
    double s = 0; for(int n = kPedFirst; n <= kPedLast; n++) s += (tr[n]-p)*(tr[n]-p);
    ped[c] = p; rms[c] = sqrt(s/(kPedLast - kPedFirst + 1)); ok[c] = true; raw[c].assign(tr.begin(), tr.begin() + kSamples); }
  f->Close();
  // 2. A and t0 of the source
  xtalk::Library lib; lib.verbose = true; if(!lib.Open(library)) return;
  const std::vector<float>* Tjj = lib.Primary(SOURCE); if(!Tjj || !ok[SOURCE]){ printf("no primary template / source channel\n"); return; }
  std::vector<double> ys(kSamples); for(int n = 0; n < kSamples; n++) ys[n] = ped[SOURCE] - raw[SOURCE][n];
  int k0 = W0; for(int n = W0; n <= W1; n++) if(ys[n] > ys[k0]) k0 = n;
  double A, t0; xtalk::FitPrimary(ys, k0, *Tjj, A, t0);
  printf("image %s (%s, %s E%ld): A %.1f ADC = %.2f PE, t0 %.2f ns, peak sample %d\n", img.c_str(), night.c_str(), file.c_str(), entry, A, A/kADCperPE, t0, k0);
  // 3. correct the receivers
  const int sx_s = 0; (void)sx_s; int sx, sy; CameraBin(SOURCE, &sx, &sy);
  std::vector<double> afterPE(kPixels, -999);
  int nCorr = 0, nFlat = 0;
  for(int c = 0; c < kPixels; c++){
    if(c == SOURCE || !ok[c]) continue; int x, y; CameraBin(c, &x, &y);
    const bool mate = c/16 == SOURCE/16, quad = !mate && x/8 == sx/8 && y/8 == sy/8; if(!mate && !quad) continue;
    if(rms[c] < kFlatADC){ nFlat++; continue; }
    const int cs = xtalk::Library::UnsatCase(A, mate);
    std::vector<double> rc(kSamples); for(int n = 0; n < kSamples; n++) rc[n] = raw[c][n] + lib.Predict(SOURCE, cs, c, 10.0*n, t0, A);
    double p = 0; for(int n = kPedFirst; n <= kPedLast; n++) p += rc[n]; p /= (kPedLast - kPedFirst + 1);
    double best = -1e9; for(int n = W0; n <= W1; n++) best = std::max(best, p - rc[n]);
    afterPE[c] = best/kADCperPE; nCorr++; }
  lib.PrintStats();
  // 4. compare with applytemplates_camera.C's camera_pe.txt of the same event
  std::ifstream in(Form("%s/applied_unsat/image%s/camera_pe.txt", data, img.c_str())); std::string l; double maxd = 0; int nCmp = 0, worst = -1;
  while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream is(l); int c, siab, x, y, cs, rd; std::string cl; double pb, pa; int nb, na;
    if(!(is >> c >> siab >> x >> y >> cl >> cs >> rd >> pb >> nb >> pa >> na)) continue; if(afterPE[c] < -900 || cs == 0) continue;
    const double d = fabs(afterPE[c] - pa); if(d > maxd){ maxd = d; worst = c; } nCmp++; }
  printf("corrected %d receivers (%d flat channels skipped); compared with applytemplates_camera.C camera_pe.txt: %d pixels, largest |PE after difference| %.4f PE (P%d)\n",
         nCorr, nFlat, nCmp, maxd, worst);
}
