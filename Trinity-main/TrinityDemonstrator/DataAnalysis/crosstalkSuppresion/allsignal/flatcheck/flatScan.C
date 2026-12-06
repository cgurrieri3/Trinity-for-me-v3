// flatScan.C (allsignal/flatcheck, 2026-11-17) - every event of a night: which pixels the crosstalk model leaves out, and why.
// The model (../CrosstalkRemoval.h Prep, kPedLo/kPedHi/kFlatADC) takes the pedestal p = mean of samples 0-99 and the noise = rms of
// samples 0-99 about p, then
//   - drops a pixel whose p is outside kPedLo..kPedHi (3000-4100 ADC)          -> "out"  (not readable)
//   - does not use a pixel whose rms is below kFlatADC (3 ADC)                  -> "flat" (dead channel)
// Here both are computed for EVERY pixel (the rms also when p is out of range), so the two checks can be compared, plus the
// whole-trace rms / min / max of each flagged pixel (is the whole trace flat, or only its start?).
// Same input as the full scan (scanAllSignal.C): the Test tree of the night's merged files, every entry, no event cut.
// Also: the scan's "20 flat channels" event state (scanAllSignal.C:100-101, 297-299: of 20 fixed channels, how many have rms < 3 ADC in
// samples 150-219; >= 15 = that state, left out of the scan) - logged per flagged event as flatstate (-1 when not computed).
// Writes <outdir>/
//   counts.txt        files, events, events with a flat / out pixel, pixel counts by class (flat in range, flat + out, out not flat)
//   events.txt        one row per event with >= 1 flat or out pixel: night file entry n_flat n_out flatstate flat_pixels out_pixels
//   pixels.txt        one row per flagged pixel: night file entry pixel ped rms0_99 rms_all min max class
//   per_channel.txt   per channel: events flat, events out
// cout (FS_VERBOSE): 0 = night summary only; 1 = + every file; 2 = + every flagged event.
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

namespace fs {
  const int    kPixels = 256, kSamples = 512;
  const double kPedLo = 3000, kPedHi = 4100, kFlatADC = 3;           // = ../CrosstalkRemoval.h:83
  const int    kFlatChannels[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};   // scanAllSignal.C:100
  const int    kFlatFirst = 150, kFlatLast = 219;                    // scanAllSignal.C:101
  struct Stat { double mean = 0, rms = 0; };
  Stat MeanRms(const std::vector<Int_t>& t, int a, int b){ Stat s; for(int n = a; n <= b; n++) s.mean += t[n]; s.mean /= (b - a + 1);
    for(int n = a; n <= b; n++) s.rms += (t[n] - s.mean)*(t[n] - s.mean); s.rms = sqrt(s.rms/(b - a + 1)); return s; }
}

void flatScan(const char* filelist, const char* outdir, const char* night){
  using namespace fs;
  const int VERB = gSystem->Getenv("FS_VERBOSE") ? atoi(gSystem->Getenv("FS_VERBOSE")) : 0;
  gSystem->mkdir(outdir, kTRUE);
  FILE* fe = fopen(Form("%s/events.txt", outdir), "w"); FILE* fp = fopen(Form("%s/pixels.txt", outdir), "w");
  fprintf(fe, "# night file entry n_flat n_out flatstate flat_pixels out_pixels   (flat = rms of samples 0-99 < %.0f ADC; out = pedestal (mean 0-99) outside %.0f-%.0f ADC; flatstate = of the 20 fixed channels, how many have rms < 3 ADC in %d-%d; '-' = none)\n",
          kFlatADC, kPedLo, kPedHi, kFlatFirst, kFlatLast);
  fprintf(fp, "# night file entry pixel ped rms0_99 rms_all min max class   (class: flat = rms0_99 < %.0f, pedestal in range; flat+out; out = pedestal out of range, not flat)\n", kFlatADC);
  long nFiles = 0, nUnread = 0, nEv = 0, evFlat = 0, evOut = 0, evAny = 0, pxFlatIn = 0, pxFlatOut = 0, pxOutOnly = 0, pxShort = 0, evState = 0;
  std::vector<long> chFlat(kPixels, 0), chOut(kPixels, 0);
  std::vector<std::string> names; { std::ifstream in(filelist); std::string l; while(std::getline(in, l)) if(!l.empty() && l[0] != '#') names.push_back(l); }
  for(auto& fn : names){
    TFile* f = TFile::Open(fn.c_str()); TTree* t = (f && !f->IsZombie()) ? (TTree*)f->Get("Test") : nullptr;
    if(!t){ nUnread++; if(f){ f->Close(); delete f; } if(VERB >= 1) printf("  unreadable %s\n", fn.c_str()); continue; }
    nFiles++; IEvent* ev = new IEvent(); t->SetBranchAddress("Events", &ev); const TString base = gSystem->BaseName(fn.c_str());
    long fEv = 0, fAny = 0;
    for(Long64_t e = 0; e < t->GetEntries(); e++){
      t->GetEntry(e); nEv++; fEv++;
      std::vector<std::vector<Int_t>> tr(kPixels); std::vector<int> flat, out; std::vector<Stat> st(kPixels);
      for(int c = 0; c < kPixels; c++){ tr[c] = ev->GetSignalValue(c); if((int)tr[c].size() < kSamples){ pxShort++; continue; }
        st[c] = MeanRms(tr[c], 0, 99); const bool isOut = st[c].mean < kPedLo || st[c].mean > kPedHi, isFlat = st[c].rms < kFlatADC;
        if(isFlat) flat.push_back(c); if(isOut) out.push_back(c);
        if(isFlat && !isOut) pxFlatIn++; else if(isFlat && isOut) pxFlatOut++; else if(isOut) pxOutOnly++; }
      if(flat.empty() && out.empty()) continue;
      evAny++; fAny++; if(!flat.empty()) evFlat++; if(!out.empty()) evOut++;
      for(int c : flat) chFlat[c]++; for(int c : out) chOut[c]++;
      int nLow = 0; for(int c : kFlatChannels){ if((int)tr[c].size() < kSamples) continue; if(MeanRms(tr[c], kFlatFirst, kFlatLast).rms < kFlatADC) nLow++; }
      if(nLow >= 15) evState++;
      auto join = [](const std::vector<int>& v){ if(v.empty()) return std::string("-"); std::string s; for(size_t i = 0; i < v.size(); i++) s += (i ? "," : "") + std::to_string(v[i]); return s; };
      fprintf(fe, "%s %s %lld %zu %zu %d %s %s\n", night, base.Data(), e, flat.size(), out.size(), nLow, join(flat).c_str(), join(out).c_str());
      std::vector<int> all = flat; for(int c : out) if(std::find(flat.begin(), flat.end(), c) == flat.end()) all.push_back(c); std::sort(all.begin(), all.end());
      for(int c : all){ const Stat a = MeanRms(tr[c], 0, kSamples - 1); const int mn = *std::min_element(tr[c].begin(), tr[c].end()), mx = *std::max_element(tr[c].begin(), tr[c].end());
        const bool isOut = st[c].mean < kPedLo || st[c].mean > kPedHi, isFlat = st[c].rms < kFlatADC;
        fprintf(fp, "%s %s %lld %d %.2f %.3f %.3f %d %d %s\n", night, base.Data(), e, c, st[c].mean, st[c].rms, a.rms, mn, mx, isFlat ? (isOut ? "flat+out" : "flat") : "out"); }
      if(VERB >= 2) printf("  %s E%lld flat %zu [%s] out %zu [%s] flatstate %d\n", base.Data(), e, flat.size(), join(flat).c_str(), out.size(), join(out).c_str(), nLow);
    }
    if(VERB >= 1) printf("  %s: %ld events, %ld flagged\n", base.Data(), fEv, fAny);
    delete ev; f->Close(); delete f;
  }
  fclose(fe); fclose(fp);
  FILE* fc = fopen(Form("%s/per_channel.txt", outdir), "w"); fprintf(fc, "# pixel events_flat events_out\n");
  for(int c = 0; c < kPixels; c++) if(chFlat[c] || chOut[c]) fprintf(fc, "%d %ld %ld\n", c, chFlat[c], chOut[c]); fclose(fc);
  FILE* fo = fopen(Form("%s/counts.txt", outdir), "w");
  fprintf(fo, "# flatScan.C night %s (Test tree, every entry; flat = rms 0-99 < %.0f ADC, out = pedestal 0-99 outside %.0f-%.0f ADC)\n", night, kFlatADC, kPedLo, kPedHi);
  fprintf(fo, "files_read %ld\nfiles_unreadable %ld\nevents_read %ld\nevents_with_flat_or_out %ld\nevents_with_flat %ld\nevents_with_out %ld\nevents_flatstate_ge15 %ld\n"
              "pixels_flat_in_range %ld\npixels_flat_and_out %ld\npixels_out_not_flat %ld\nchannels_without_512_samples %ld\n",
          nFiles, nUnread, nEv, evAny, evFlat, evOut, evState, pxFlatIn, pxFlatOut, pxOutOnly, pxShort);
  fclose(fo);
  printf("night %s: %ld files (%ld unreadable), %ld events; with flat %ld, with out %ld; pixels flat-in-range %ld, flat+out %ld, out-not-flat %ld\n",
         night, nFiles, nUnread, nEv, evFlat, evOut, pxFlatIn, pxFlatOut, pxOutOnly);
}
