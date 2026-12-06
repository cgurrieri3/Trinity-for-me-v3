// cookieScan.C v2 (allsignal/cookie, 2026-11-20) - per merged file and per entry: is the event a "cookie" (DECISIONS 108/109), and which one?
// A cookie = 20 channels that give no signal while the rest of the camera works (bad configuration). Two sets of 20 are known:
//   A {6,9,38,41,65,78,84,97,110,116,134,137,166,169,193,206,212,225,238,244}   (scanAllSignal.C:100; holds the group-1 flat pixels 84,116,212,244)
//   B {12,22,25,44,54,57,81,94,113,126,140,150,153,172,182,185,209,222,241,254}  (20250326 flashes, chipCheck.C 2026-11-20; holds group 2: 12,44,140,172)
// Those channels are flat with or without light, so every entry is tested the same way:
//   nA / nB   how many of the set have rms < 3 ADC in samples 150-219 (scanAllSignal.C:101); cookie A / B = nA / nB >= 15
//   nAll      how many of ALL 256 pixels have rms < 3 ADC in samples 150-219 - an UNKNOWN pattern = nAll >= 15 and neither A nor B
// Flashes (camera median raw amplitude > 300 ADC, litCheck.C) also give the dark pixels (amplitude < 0.2 x median): chipsA / chipsB = how
// many of each set, other = dark pixels in neither set; a flash with >= 15 dark pixels outside A and B is an unknown pattern too.
// v1 (pattern A only) = cookieScan.C.v1_patternA; its 81-night partial output = scan_A_partial_20261120/.
// Test tree: every entry; HLED tree: every CK_HLEDSTRIDE-th (4). Writes <outdir>/
//   files.txt    per file and tree: entries read, cookie A, cookie B, unknown, flashes, flashes with chipsA >= 15 / chipsB >= 15 / unknown dark set,
//                cookie switches (cookie or not, between consecutive entries read)
//   hist.txt     per tree: entries by nA, by nB, by nAll (cookies and non-cookies separately), flashes by chipsA and chipsB
//   state.txt    every cookie or unknown entry, and every entry with 1 <= nA or nB <= 14 (in between): full row
//   unknown.txt  every unknown entry with its list of flat pixels (150-219) and, for flashes, its dark pixels
//   counts.txt   totals and the cross-table cookie (none/A/B) x flash
#include "TFile.h"
#include "TTree.h"
#include "TSystem.h"
#include "IEvent.h"
#include <vector>
#include <string>
#include <fstream>
#include <cmath>
#include <cstdio>
#include <algorithm>

namespace ck {
  const int kPixels = 256, kSamples = 512, kHistMax = 60;
  const int kSetA[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};
  const int kSetB[20] = {12, 22, 25, 44, 54, 57, 81, 94, 113, 126, 140, 150, 153, 172, 182, 185, 209, 222, 241, 254};
  const double kFlatADC = 3, kFlashMed = 300, kChipFrac = 0.2;
  const int kCookieMin = 15;
  double Rms(const std::vector<Int_t>& t, int a, int b){ double m = 0, q = 0; for(int n = a; n <= b; n++) m += t[n]; m /= (b - a + 1);
    for(int n = a; n <= b; n++) q += (t[n]-m)*(t[n]-m); return sqrt(q/(b - a + 1)); }
  std::string Join(const std::vector<int>& v){ if(v.empty()) return "-"; std::string s; for(size_t i = 0; i < v.size(); i++) s += (i ? "," : "") + std::to_string(v[i]); return s; }
  struct Row { int nA = 0, nB = 0, nAll = 0, nAped = 0, nBped = 0, nFlat0 = 0, chipsA = -1, chipsB = -1, other = -1; double med = 0; bool flash = false;
    std::vector<int> flat150, dark;   // pixels flat in 150-219; dark pixels of a flash
    int Cookie() const { return nA >= kCookieMin ? 1 : nB >= kCookieMin ? 2 : 0; }   // 0 none, 1 A, 2 B
    bool Unknown() const { return Cookie() == 0 && (nAll >= kCookieMin || (flash && other >= kCookieMin)); } };
  Row Measure(IEvent* ev){
    Row r; std::vector<std::vector<Int_t>> tr(kPixels); std::vector<double> amp(kPixels, -1e9), a; std::vector<char> inA(kPixels, 0), inB(kPixels, 0);
    for(int c : kSetA) inA[c] = 1; for(int c : kSetB) inB[c] = 1;
    for(int c = 0; c < kPixels; c++){ tr[c] = ev->GetSignalValue(c); if((int)tr[c].size() < kSamples) continue;
      double p = 0; for(int n = 0; n < 100; n++) p += tr[c][n]; p /= 100;
      const bool flat0 = Rms(tr[c], 0, 99) < kFlatADC, flat150 = Rms(tr[c], 150, 219) < kFlatADC;
      if(flat0){ r.nFlat0++; if(inA[c]) r.nAped++; if(inB[c]) r.nBped++; }
      if(flat150){ r.nAll++; r.flat150.push_back(c); if(inA[c]) r.nA++; if(inB[c]) r.nB++; }
      amp[c] = p - *std::min_element(tr[c].begin() + 230, tr[c].begin() + 251); a.push_back(amp[c]); }
    if(!a.empty()){ std::sort(a.begin(), a.end()); r.med = a[a.size()/2]; }
    r.flash = r.med > kFlashMed;
    if(r.flash){ r.chipsA = 0; r.chipsB = 0; r.other = 0;
      for(int c = 0; c < kPixels; c++){ if(amp[c] < -1e8 || amp[c] >= kChipFrac*r.med) continue; r.dark.push_back(c); if(inA[c]) r.chipsA++; else if(inB[c]) r.chipsB++; else r.other++; } }
    return r; }
}

void cookieScan(const char* filelist, const char* outdir, const char* night){
  using namespace ck;
  const int VERB = gSystem->Getenv("CK_VERBOSE") ? atoi(gSystem->Getenv("CK_VERBOSE")) : 0;
  const int STRIDE = gSystem->Getenv("CK_HLEDSTRIDE") ? std::max(1, atoi(gSystem->Getenv("CK_HLEDSTRIDE"))) : 4;
  gSystem->mkdir(outdir, kTRUE);
  FILE* ff = fopen(Form("%s/files.txt", outdir), "w"); FILE* fs = fopen(Form("%s/state.txt", outdir), "w"); FILE* fu = fopen(Form("%s/unknown.txt", outdir), "w");
  fprintf(ff, "# night file tree read stride cookieA cookieB unknown flashes flash_chipsA_ge15 flash_chipsB_ge15 flash_unknown switches"
              "   (cookieScan.C v2: cookie A/B = >= 15 of the set rms < 3 ADC in samples 150-219; flash = camera median amplitude > 300 ADC)\n");
  const char* rowCols = "night file tree entry cookie nA nB nAll nAped nBped nFlat0 med chipsA chipsB other";
  fprintf(fs, "# %s   (cookie 0 none, 1 A, 2 B, 9 unknown)\n", rowCols);
  fprintf(fu, "# %s flat150_pixels dark_pixels\n", rowCols);
  const char* trees[2] = {"Test", "HLED"};
  std::vector<long> hA[2], hB[2], hAllCookie[2], hAllNone[2], hChA[2], hChB[2];
  for(int k = 0; k < 2; k++){ hA[k].assign(21, 0); hB[k].assign(21, 0); hAllCookie[k].assign(kHistMax + 1, 0); hAllNone[k].assign(kHistMax + 1, 0); hChA[k].assign(21, 0); hChB[k].assign(21, 0); }
  long nFiles = 0, nUnread = 0, nTot[2] = {}, nCk[2][3] = {}, nFl[2][3] = {}, nUnk[2] = {}, nAB[2] = {};
  std::vector<std::string> names; { std::ifstream in(filelist); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') names.push_back(l); }
  for(auto& fn : names){
    TFile* f = TFile::Open(fn.c_str()); if(!f || f->IsZombie()){ nUnread++; if(f) delete f; if(VERB) printf("  unreadable %s\n", fn.c_str()); continue; }
    nFiles++; const TString base = gSystem->BaseName(fn.c_str());
    for(int k = 0; k < 2; k++){
      TTree* t = (TTree*)f->Get(trees[k]); if(!t || !t->GetBranch("Events")) continue;
      IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev);
      const int step = k == 0 ? 1 : STRIDE;
      long rd = 0, cA = 0, cB = 0, unk = 0, fl = 0, fA = 0, fB = 0, fU = 0, sw = 0; int prev = -1;
      for(Long64_t e = 0; e < t->GetEntries(); e += step){
        t->GetEntry(e); const Row r = Measure(ev); rd++; nTot[k]++;
        const int ck = r.Cookie(); const bool un = r.Unknown();
        if(r.nA >= kCookieMin && r.nB >= kCookieMin) nAB[k]++;
        nCk[k][ck]++; if(r.flash) nFl[k][ck]++; if(ck == 1) cA++; if(ck == 2) cB++; if(un){ unk++; nUnk[k]++; }
        hA[k][r.nA]++; hB[k][r.nB]++; (ck ? hAllCookie[k] : hAllNone[k])[std::min(r.nAll, kHistMax)]++;
        if(r.flash){ fl++; hChA[k][r.chipsA]++; hChB[k][r.chipsB]++; if(r.chipsA >= kCookieMin) fA++; if(r.chipsB >= kCookieMin) fB++; if(r.chipsA < kCookieMin && r.chipsB < kCookieMin && r.other >= kCookieMin) fU++; }
        const int on = ck > 0; if(prev >= 0 && on != prev) sw++; prev = on;
        const bool between = (r.nA > 0 && r.nA < kCookieMin) || (r.nB > 0 && r.nB < kCookieMin);
        const std::string row = Form("%s %s %s %lld %d %d %d %d %d %d %d %.0f %d %d %d", night, base.Data(), trees[k], e, un ? 9 : ck, r.nA, r.nB, r.nAll, r.nAped, r.nBped, r.nFlat0, r.med, r.chipsA, r.chipsB, r.other);
        if(ck || un || between) fprintf(fs, "%s\n", row.c_str());
        if(un) fprintf(fu, "%s %s %s\n", row.c_str(), Join(r.flat150).c_str(), Join(r.dark).c_str());
      }
      fprintf(ff, "%s %s %s %ld %d %ld %ld %ld %ld %ld %ld %ld %ld\n", night, base.Data(), trees[k], rd, step, cA, cB, unk, fl, fA, fB, fU, sw);
      if(VERB) printf("  %s %s: %ld read, cookie A %ld B %ld unknown %ld, flashes %ld\n", base.Data(), trees[k], rd, cA, cB, unk, fl);
      delete ev;
    }
    f->Close(); delete f;
  }
  fclose(ff); fclose(fs); fclose(fu);
  FILE* fh = fopen(Form("%s/hist.txt", outdir), "w");
  fprintf(fh, "# tree what value count   (nA, nB: entries by count; nAll_cookie / nAll_none: entries by nAll, cookie entries / the rest, %d = %d or more; chipsA, chipsB: flashes)\n", kHistMax, kHistMax);
  for(int k = 0; k < 2; k++){
    for(int v = 0; v <= 20; v++) fprintf(fh, "%s nA %d %ld\n", trees[k], v, hA[k][v]);
    for(int v = 0; v <= 20; v++) fprintf(fh, "%s nB %d %ld\n", trees[k], v, hB[k][v]);
    for(int v = 0; v <= kHistMax; v++) fprintf(fh, "%s nAll_cookie %d %ld\n", trees[k], v, hAllCookie[k][v]);
    for(int v = 0; v <= kHistMax; v++) fprintf(fh, "%s nAll_none %d %ld\n", trees[k], v, hAllNone[k][v]);
    for(int v = 0; v <= 20; v++) fprintf(fh, "%s chipsA %d %ld\n", trees[k], v, hChA[k][v]);
    for(int v = 0; v <= 20; v++) fprintf(fh, "%s chipsB %d %ld\n", trees[k], v, hChB[k][v]); }
  fclose(fh);
  FILE* fc = fopen(Form("%s/counts.txt", outdir), "w");
  fprintf(fc, "files_read %ld\nfiles_unreadable %ld\nhled_stride %d\n", nFiles, nUnread, STRIDE);
  for(int k = 0; k < 2; k++){ fprintf(fc, "%s_entries_read %ld\n", trees[k], nTot[k]);
    const char* nm[3] = {"none", "A", "B"};
    for(int c = 0; c < 3; c++) fprintf(fc, "%s_cookie_%s %ld\n%s_cookie_%s_flashes %ld\n", trees[k], nm[c], nCk[k][c], trees[k], nm[c], nFl[k][c]);
    fprintf(fc, "%s_unknown %ld\n%s_both_A_and_B %ld\n", trees[k], nUnk[k], trees[k], nAB[k]); }
  fclose(fc);
  printf("night %s: %ld files (%ld unreadable); Test %ld read, cookie A %ld, B %ld, unknown %ld; HLED %ld read, cookie A %ld, B %ld, unknown %ld\n",
         night, nFiles, nUnread, nTot[0], nCk[0][1], nCk[0][2], nUnk[0], nTot[1], nCk[1][1], nCk[1][2], nUnk[1]);
}
