// =====================================================================================
//  mergepulses.C
//
//  Choose the pulses that make the CARE template out of the per-night dumps written by
//  buildtemplate.C, and write the template as their average.
//
//  Why a separate step: buildtemplate.C is run once per night (in parallel, see
//  run_nights.sh and run_nights_hi.sh) and dumps every pulse of that night with its FULL
//  512-sample raw trace.  This macro then applies the rules that concern the sample as a
//  whole rather than one night:
//
//    * at most MAXPERNIGHT pulses from any single night, counted over BOTH passes, so no
//      night dominates the average (2026-09-04: 20);
//    * a fraction HIFRAC of the pulses with an amplitude between HILO and HIHI ADC
//      (2026-09-04: 30 % between 80 and 120 pe = 1928-2892 ADC at 24.1 ADC/pe);
//    * no saturation: every sample of the kept trace must stay inside (SATLO, SATHI);
//    * the EVENT must be healthy.  Some events have a readout in a bad state: either the
//      chosen pixel's baseline drifts over the trace, or a large part of the camera droops
//      in the second half of the readout.  Measured on good and bad events (qualscan.C),
//      the two populations are cleanly separated, so a candidate is rejected when
//        - the chosen pixel's baseline drift |median(last 100) - median(first 100)|
//          exceeds SELDROOPMAX (good events: 1-7 ADC, bad ones: 70-156);
//        - more than FRACDROOPMAX of the pixels drift by more than 200 ADC
//          (good events: none at all, bad ones: 20-33 %);
//        - the chosen pixel is more than SIGRATIOMAX times noisier than the camera median.
//      This check needs the raw event, so mergepulses.C runs in the rootandexact container
//      and needs <listdir> to resolve file names; set checkEvent = false to skip it.
//
//  The two passes: the low band comes from the "noise image" run (one bright pixel in the
//  image, pulses_shared/<night>/), the high band from the "dominant pixel" run
//  (pulses_hi/<night>/), because 80-120 pe pulses never occur as single-pixel events.
//  Both directories of the same night count as one night for the cap: nights are
//  identified by the directory basename.
//
//  Nights are used round-robin, so the pulses are spread evenly over the nights given
//  rather than taken from the first ones.  WITHIN a night the pulses are taken evenly
//  spaced over the night's dump (stride = available/needed, at least 1) rather than from
//  its beginning, so the sample is not biased towards the first hour of each night.
//  If the high band cannot be filled, the macro says so and fills the rest from the low band.
//
//  The averaging window is re-derived here from the t_ns column of the pulse files, so the
//  template range can be changed without re-reading the raw data: T0_NS .. T1_NS
//  (2026-09-04: -400 .. +510 ns, i.e. the template stops at 512 ns).
//
//  <vetofile>  optional list of individual pulses to exclude, one per line as
//              "<raw file> <event> <channel>" (the columns 2, 4 and 5 of an index.txt).
//              Used when a specific event is judged unusable on inspection: the slot is
//              refilled from the same night, so the per-night cap and the band fractions
//              are unaffected.  Blank lines and lines starting with # are ignored.
//
//  crosstalkremoval, 2026-11-02: requireOneSource = true adds the one-source rules after event health
//  (oneSourceRuleBroken): no other pixel of the chosen pixel's SIAB peaks in its own bin; no pixel outside the SIAB
//  touching it at >= NEIGHBOURPE, and no other pixel outside the SIAB at >= ELSEWHEREPE, peaks within +-1 bin of it.
//  (Rules 4 and 5, the SIAB tolerance and no zero in the SIAB, were removed again on 2026-11-02 at your request; the
//  macro with them is superseded/20261102_fourth1000/mergepulses.C.)
//  A rejected slot is refilled from the same night, like the other rejections. Off by default, so the call that made
//  the first selection still reproduces it.
//  crosstalkremoval version 2, 2026-11-02: chronological = true numbers the chosen pulses in time order. Meant for
//  taking every candidate of one source pixel (NMAX and MAXPERNIGHT far above the pool size); off by default.
//  crosstalkremoval relaxed rules, 2026-11-03: SAMEBINPE (last argument) is the height a SIAB mate needs before rule 1
//  counts it. 0 (default) = any height, as before. With the scan no longer requiring crosstalk, a mate with no response
//  has a noise "peak bin" that can land on the source's bin by chance; SAMEBINPE = 4 (the scan's "lit" level) stops rule 1
//  from rejecting an image for that, so small responses are allowed, as the relaxed rules ask.
//  SOURCEPIXEL (after SAMEBINPE): only candidates whose chosen pixel is SOURCEPIXEL are read from the dumps (-1 = all,
//  the default). The relaxed scan writes every source pixel into one pool/, and this picks one pixel out of it.
//
//  Input:  <dirlist>  text file with one dump directory per line, chronological, e.g.
//                       pulses_shared/20260818
//                       pulses_hi/20260818
//                       pulses_shared/20260819
//                       ...
//  Output: <outdir>/pulse_NNNN.txt  the chosen pulses, renumbered, in_window recomputed
//          <outdir>/event_NNNN.txt  the matching per-event record, if the dumps have one
//          <outdir>/index.txt       merged index, with the source directory of each pulse
//          <templ>                  CARE pulse-shape file = average of the chosen pulses
//          stdout                   how many pulses came from each band and each night
//
//  Usage:  root -l -b -q 'mergepulses.C("dirs.txt","pulses_final","template_final.txt",1000)'
//          root -l -b -q 'mergepulses.C("dirs.txt","out","t.txt",1000,20,0.30,1928,2892,-400,510)'
// =====================================================================================
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "IEvent.h"
#include "../../event_cleaning/TimeWalkCleaning/CameraOrientation.h"
#include <TFile.h>
#include <TTree.h>
#include <TSystem.h>
#include <TSystemDirectory.h>
#include <TMD5.h>
#include <TDatime.h>
#include <TList.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <algorithm>

// ---- crosstalkremoval settings (2026-11-02): the one-source rules, used when requireOneSource is true ----
const bool   kPrintOneSourceRejects = true;   // one line per candidate the one-source rules reject
const int    kWindowFirst   = 230;            // the scan's W0..W1 (run_nights_hi.sh), where each pixel's own peak bin is found
const int    kWindowLast    = 250;
const int    kPixelsPerSIAB = 16;             // pixelID/16 is the SIAB
const int    kOutsideCoincidentBins = 1;     // rules 2 and 3 look at pixels outside the SIAB peaking within this many bins of the chosen one
const double kADCperPE      = 24.1;

namespace {
  struct CandPulse {          // renamed: libExACT already defines a class called Pulse
    TString dir;                // dump directory it came from
    std::string line;           // its index.txt line, copied into the merged index
    int num;                    // pulse number inside that directory
    double amp;                 // amplitude [ADC]
  };
  struct Night {
    TString name;
    std::vector<CandPulse> hi, lo;  // pulses inside and outside the high-amplitude band
    int taken, posHi, posLo;    // how many taken, and how far through each band
    int strHi, strLo;           // stride: take every strX-th pulse, to cover the whole night
    Night() : taken(0), posHi(0), posLo(0), strHi(1), strLo(1) {}
  };
  // read one pulse file: full trace (sample, t_ns, raw ADC, normalised, in_window)
  bool readPulse(const TString& fn, std::vector<double>& t, std::vector<double>& raw,
                 std::vector<double>& norm, std::string& hdr1){
    std::ifstream in(fn); if(!in) return false;
    std::string hdr2, l;
    std::getline(in, hdr1); std::getline(in, hdr2);
    t.clear(); raw.clear(); norm.clear();
    while(std::getline(in, l)){
      int s, f; double x, r, y;
      if(sscanf(l.c_str(), "%d %lf %lf %lf %d", &s, &x, &r, &y, &f) != 5) continue;
      t.push_back(x); raw.push_back(r); norm.push_back(y);
    }
    return !t.empty();
  }
  bool saturated(const std::vector<double>& raw, double lo, double hi){
    for(size_t i = 0; i < raw.size(); i++) if(raw[i] <= lo || raw[i] >= hi) return true;
    return false;
  }
  double med(std::vector<double> v){
    if(v.empty()) return 0;
    std::nth_element(v.begin(), v.begin()+v.size()/2, v.end());
    return v[v.size()/2];
  }
  // Write the chosen sample as index.txt, preceded by everything a later rebuild needs:
  // where the raw files are, how the recorded names map back onto them, how a row becomes a
  // normalised trace, and which template these rows produced.  rebuildfromindex.C consumes
  // exactly this, so the manifest alone reproduces the template from the archive.
  void writeIndex(const TString& fn, const std::vector<std::string>& lines,
                  const char* templ, const char* archive, double dt_ns,
                  double T0_NS, double T1_NS, int NMAX, int MAXPERNIGHT, double HIFRAC,
                  double HILO, double HIHI, double SATLO, double SATHI,
                  double SELDROOPMAX, double FRACDROOPMAX, double SIGRATIOMAX,
                  const char* dirlist, const char* vetofile, const std::string& oneSourceNote)
  {
    TString sum = "unavailable";
    if(TMD5* m = TMD5::FileChecksum(templ)){ sum = m->AsString(); delete m; }
    TString day = TDatime().AsSQLString(); day.Resize(10);

    FILE* f = fopen(fn, "w");
    if(!f){ printf("cannot write %s\n", fn.Data()); return; }
    fprintf(f, "# The %zu pulses averaged into the CARE pulse template, built %s.\n", lines.size(), day.Data());
    fprintf(f, "#\n");
    fprintf(f, "# This manifest is the reproducible definition of that template: it and the raw\n");
    fprintf(f, "# archive are enough to rebuild the template exactly, with no per-night dumps and\n");
    fprintf(f, "# no re-selection.  See README.md, and rebuild with\n");
    fprintf(f, "#     ./rebuild_from_index.sh <this file> <output template>\n");
    fprintf(f, "#\n");
    fprintf(f, "# Raw file of a row:  <archive>/<night>/RawDataMerged/<file>\n");
    fprintf(f, "#   archive   %s\n", archive);
    fprintf(f, "#   night     the last component of source_dir; both passes of a night share it\n");
    fprintf(f, "#   file      as recorded below, with the colons of the timestamp restored --\n");
    fprintf(f, "#             the columns hold the colon-free symlink names ROOT had to be given,\n");
    fprintf(f, "#             so ..._2024-11-25T07_05_55.775_0000.root in this file is\n");
    fprintf(f, "#                ..._2024-11-25T07:05:55.775_0000.root in the archive.\n");
    fprintf(f, "#             The symlinks themselves are not needed to reproduce the template.\n");
    fprintf(f, "#\n");
    fprintf(f, "# Template from the rows: read <tree> entry <event>, channel <channel>, and take\n");
    fprintf(f, "# the whole raw trace, then\n");
    fprintf(f, "#     normalised(k) = (raw(k) - baseline_ADC) / amplitude_ADC\n");
    fprintf(f, "#     t(k)          = (k - min_sample) * %g ns\n", dt_ns);
    fprintf(f, "# and average normalised over t = %g .. %g ns across every row.\n", T0_NS, T1_NS);
    fprintf(f, "# baseline_ADC is the median of the trace and amplitude_ADC = baseline - raw(min_sample);\n");
    fprintf(f, "# both are whole ADC counts, so the single decimal below is exact and so is the rebuild.\n");
    fprintf(f, "# Template file format: \"750 1\", then one \"<t_ns> <value>\" line per point, then \"*\".\n");
    fprintf(f, "#\n");
    fprintf(f, "# Sample selection (mergepulses.C): dirs=%s veto=%s nmax=%d max/night=%d\n",
            dirlist, (vetofile && vetofile[0]) ? vetofile : "(none)", NMAX, MAXPERNIGHT);
    fprintf(f, "#   high band %.0f%% of %g-%g ADC, saturation window %g-%g ADC,\n",
            100*HIFRAC, HILO, HIHI, SATLO, SATHI);
    fprintf(f, "#   event health: drift<=%g ADC, drooping pixels<=%.0f%%, noise ratio<=%g\n",
            SELDROOPMAX, 100*FRACDROOPMAX, SIGRATIOMAX);
    if(!oneSourceNote.empty()) fprintf(f, "%s", oneSourceNote.c_str());
    fprintf(f, "# The nights these rows were drawn from are pinned by nights_scan.txt and %s.\n", dirlist);
    fprintf(f, "#\n");
    fprintf(f, "# Produced %s\n#   md5 %s\n", templ, sum.Data());
    fprintf(f, "#\n");
    fprintf(f, "# pulse  file  tree  event  channel  baseline_ADC  amplitude_ADC  min_sample  n_other_pixels_above_5sigma  source_dir\n");
    for(size_t i = 0; i < lines.size(); i++) fprintf(f, "%s\n", lines[i].c_str());
    fclose(f);
  }

  // one raw file kept open between candidates, since they are visited night by night
  struct RawCache {
    std::map<std::string,std::string> path;   // bare name -> full path
    std::string open; TFile* f; TTree* t; IEvent* ev;
    RawCache() : f(0), t(0), ev(0) {}
    void load(const char* listdir){
      TSystemDirectory dir("d", listdir); TList* fl = dir.GetListOfFiles();
      if(!fl) return;
      for(TObject* o : *fl){
        TString nm = o->GetName(); if(!nm.EndsWith(".txt")) continue;
        std::ifstream in(TString::Format("%s/%s", listdir, nm.Data())); std::string l;
        while(std::getline(in, l)) if(!l.empty()) path[gSystem->BaseName(l.c_str())] = l;
      }
    }
    bool get(const std::string& file, const std::string& tree){
      if(file == open && t) return true;
      if(f){ f->Close(); delete f; f = 0; t = 0; ev = 0; }
      open.clear();
      if(!path.count(file)) return false;
      f = TFile::Open(path[file].c_str()); if(!f || f->IsZombie()){ f = 0; return false; }
      t = (TTree*)f->Get(tree.c_str()); if(!t){ f->Close(); f = 0; return false; }
      ev = new IEvent(); t->SetBranchAddress("Events", &ev); open = file;
      return true;
    }
  };
  // health of the event a candidate pulse came from
  bool eventOK(RawCache& rc, const std::string& file, const std::string& tree, long evt, int ch,
               double SELDROOPMAX, double FRACDROOPMAX, double SIGRATIOMAX, const char** why){
    if(!rc.get(file, tree)){ *why = "raw file not found"; return false; }
    rc.t->GetEntry(evt);
    std::vector<double> sig; int nDroop = 0, npix = 0; double selS = -1, selD = -1;
    for(int c = 0; c < 256; c++){
      std::vector<Int_t> tr = rc.ev->GetSignalValue(c); if(tr.size() < 512) continue;
      std::vector<double> all(tr.begin(), tr.end());
      double b = med(all); if(b < 3000 || b > 4100) continue; npix++;
      std::vector<double> dev; dev.reserve(all.size());
      for(size_t i = 0; i < all.size(); i++) dev.push_back(fabs(all[i]-b));
      double sg = 1.4826*med(dev); sig.push_back(sg);
      std::vector<double> first(all.begin(), all.begin()+100), last(all.end()-100, all.end());
      double dr = fabs(med(last) - med(first)); if(dr > 200) nDroop++;
      if(c == ch){ selS = sg; selD = dr; }
    }
    if(!npix || selS < 0){ *why = "chosen pixel not readable"; return false; }
    if(selD > SELDROOPMAX){ *why = "chosen pixel baseline drifts"; return false; }
    if((double)nDroop/npix > FRACDROOPMAX){ *why = "camera droops in the second half"; return false; }
    if(selS > SIGRATIOMAX*med(sig)){ *why = "chosen pixel much noisier than the camera"; return false; }
    return true;
  }

  // crosstalkremoval, 2026-11-02: the chosen pixel must be the only pulse of light in the image. Each pixel is measured
  // as the scan does: baseline = median of the trace, own peak bin = lowest sample in kWindowFirst..kWindowLast.
  //   rule 1, inside its SIAB: no other pixel peaks in the chosen pixel's own bin. Crosstalk peaks +1..+4 bins late,
  //           so a pixel at +0 holds light (rule set by eye from images 0631 and 0950 of the first selection).
  //   rules 2 and 3, outside its SIAB, for pixels peaking within kOutsideCoincidentBins of the chosen pixel. The timing
  //           leaves out the +6..+8 far-field pixels, which reach the same PE but are not light.
  //   rule 2: no pixel touching the chosen one (edge or corner) at NEIGHBOURPE or more: light spilling over the SIAB
  //           edge (images 0131, 0157, 0607). Touching pixels in time are mostly at +0 whatever their PE.
  //   rule 3: no other pixel at ELSEWHEREPE or more: a second spot of light (image 0794). Below ~14 PE these pixels
  //           split evenly over -1, 0, +1, i.e. noise (logs/second_pixel_scan.txt, README).
  //   A threshold <= 0 switches its rule off.
  // Returns 0 when the image passes, else the rule it broke; <other> is the pixel that broke it.
  int oneSourceRuleBroken(RawCache& rc, const std::string& file, const std::string& tree, long evt, int ch,
                          double NEIGHBOURPE, double ELSEWHEREPE, int* other, double* otherPE, double SAMEBINPE = 0)
  {
    *other = -1; *otherPE = 0;
    if(!rc.get(file, tree)) return -1;
    rc.t->GetEntry(evt);
    std::vector<double> height(256, -1);
    std::vector<int> peakBin(256, -1);
    for(int c = 0; c < 256; c++){
      std::vector<Int_t> tr = rc.ev->GetSignalValue(c); if((int)tr.size() <= kWindowLast) continue;
      std::vector<double> all(tr.begin(), tr.end());
      const double b = med(all); if(b < 3000 || b > 4100) continue;
      peakBin[c] = std::min_element(tr.begin()+kWindowFirst, tr.begin()+kWindowLast+1) - tr.begin();
      height[c] = b - tr[peakBin[c]];
    }
    if(height[ch] < 0) return -1;
    const int firstOfSIAB = ch/kPixelsPerSIAB*kPixelsPerSIAB;
    for(int c = firstOfSIAB; c < firstOfSIAB + kPixelsPerSIAB; c++)             // rule 1 first, so an image breaking
      if(c != ch && height[c] >= 0 && height[c] >= SAMEBINPE*kADCperPE && peakBin[c] == peakBin[ch]){   // both is counted under rule 1
        *other = c; *otherPE = height[c]/kADCperPE; return 1; }
    int chX, chY; CameraBin(ch, &chX, &chY);
    int rule = 0;
    for(int c = 0; c < 256; c++){
      if(c/kPixelsPerSIAB == ch/kPixelsPerSIAB || height[c] < 0 || abs(peakBin[c] - peakBin[ch]) > kOutsideCoincidentBins) continue;
      int x, y; CameraBin(c, &x, &y);
      const bool touches = abs(x - chX) <= 1 && abs(y - chY) <= 1;
      if(touches && NEIGHBOURPE > 0 && height[c] >= NEIGHBOURPE*kADCperPE){ *other = c; *otherPE = height[c]/kADCperPE; return 2; }
      if(!touches && ELSEWHEREPE > 0 && height[c] >= ELSEWHEREPE*kADCperPE && rule == 0){
        rule = 3; *other = c; *otherPE = height[c]/kADCperPE; }                  // keep looking: rule 2 counts first
    }
    return rule;
  }
}

void mergepulses(const char* dirlist, const char* outdir, const char* templ,
                 int NMAX=1000, int MAXPERNIGHT=20, double HIFRAC=0.30,
                 double HILO=1928, double HIHI=2892,
                 double T0_NS=-400, double T1_NS=510,
                 double SATLO=20, double SATHI=4075,
                 bool checkEvent=true, const char* listdir="lists",
                 double SELDROOPMAX=30, double FRACDROOPMAX=0.05, double SIGRATIOMAX=3.0,
                 const char* vetofile="",
                 const char* archive="/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output",
                 bool requireOneSource=false, double NEIGHBOURPE=-1, double ELSEWHEREPE=-1, bool chronological=false,
                 double SAMEBINPE=0, int SOURCEPIXEL=-1)
{
  // pulses excluded by hand, keyed "file event channel"
  std::map<std::string,bool> veto;
  if(vetofile && vetofile[0]){
    std::ifstream in(vetofile); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); std::string f; long e; int c;
      if(is >> f >> e >> c) veto[TString::Format("%s %ld %d", f.c_str(), e, c).Data()] = true;
    }
    printf("veto list: %zu pulses excluded by hand (%s)\n", veto.size(), vetofile);
  }
  int nVetoed = 0;
  RawCache rc; int nBadEvent = 0;
  if(checkEvent || requireOneSource){ rc.load(listdir); printf("event check on: %zu raw files known from %s/\n", rc.path.size(), listdir); }
  // crosstalkremoval: the one-source rules (oneSourceRuleBroken), checked after event health; a rejected slot is refilled
  // from the same night like any other rejection. Off by default, so the first selection's call still reproduces it.
  int nSameBinInSIAB = 0, nLitNeighbour = 0, nLitElsewhere = 0;
  std::string oneSourceNote;
  if(requireOneSource){
    oneSourceNote = "#   one source: no other pixel of the chosen pixel's SIAB peaks in its own bin";
    if(SAMEBINPE > 0) oneSourceNote += Form(" at >= %g PE (%.0f ADC)", SAMEBINPE, SAMEBINPE*kADCperPE);
    if(NEIGHBOURPE > 0) oneSourceNote += Form(",\n#               no pixel outside the SIAB touching it at >= %g PE (%.0f ADC) peaking within +-%d bin of it",
                                              NEIGHBOURPE, NEIGHBOURPE*kADCperPE, kOutsideCoincidentBins);
    if(ELSEWHEREPE > 0) oneSourceNote += Form(",\n#               no other pixel outside the SIAB at >= %g PE (%.0f ADC) peaking within +-%d bin of it",
                                              ELSEWHEREPE, ELSEWHEREPE*kADCperPE, kOutsideCoincidentBins);
    oneSourceNote += Form(" (own peak bin = lowest sample in %d-%d)\n", kWindowFirst, kWindowLast);
    printf("%s", oneSourceNote.c_str() + 4);
  }
  auto passesOneSource = [&](const std::string& file, const std::string& tree, long evt, int ch) {
    if(!requireOneSource) return true;
    int other; double otherPE;
    const int rule = oneSourceRuleBroken(rc, file, tree, evt, ch, NEIGHBOURPE, ELSEWHEREPE, &other, &otherPE, SAMEBINPE);
    if(rule == 0) return true;
    if(rule == 1) nSameBinInSIAB++;
    if(rule == 2) nLitNeighbour++;
    if(rule == 3) nLitElsewhere++;
    if(kPrintOneSourceRejects)
      printf("one-source reject: %s %s %ld pixel %d: %s, pixel %d at %.1f PE\n", file.c_str(), tree.c_str(), evt, ch,
             rule == 1 ? "same peak bin in its SIAB" : rule == 2 ? "touching pixel outside its SIAB in time with it" :
             rule == 3 ? "other pixel outside its SIAB in time with it" : "event not readable",
             other, otherPE);
    return false;
  };
  // ---- read the per-night indices, grouping the two passes of a night together ----------
  std::vector<Night> nights; std::map<std::string,int> byName;
  std::vector<TString> dirs;
  { std::ifstream in(dirlist); std::string l; while(std::getline(in, l)) if(!l.empty()) dirs.push_back(l.c_str()); }
  int nTotal = 0, nSat = 0;
  for(size_t d = 0; d < dirs.size(); d++){
    std::string name = gSystem->BaseName(dirs[d]);
    if(!byName.count(name)){ byName[name] = nights.size(); Night nn; nn.name = name.c_str(); nights.push_back(nn); }
    Night& N = nights[byName[name]];
    std::ifstream in(TString::Format("%s/index.txt", dirs[d].Data())); std::string l;
    while(std::getline(in, l)){
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l);
      int num; std::string file, tree; long ev; int ch; double b, A; int im;
      if(!(is >> num >> file >> tree >> ev >> ch >> b >> A >> im)) continue;
      if(SOURCEPIXEL >= 0 && ch != SOURCEPIXEL) continue;     // relaxed rules: one source pixel out of the shared pool
      nTotal++;
      CandPulse p; p.dir = dirs[d]; p.line = l; p.num = num; p.amp = A;
      if(A >= HILO && A <= HIHI) N.hi.push_back(p); else N.lo.push_back(p);
    }
  }
  int nHiAvail = 0; for(size_t i = 0; i < nights.size(); i++) nHiAvail += nights[i].hi.size();
  printf("%zu nights, %d pulses in the dumps, %d of them in the %g-%g ADC band (%.0f-%.0f pe)\n",
         nights.size(), nTotal, nHiAvail, HILO, HIHI, HILO/24.1, HIHI/24.1);

  // ---- choose: high band first (round-robin over nights), then the rest ------------------
  int wantHi = (int)lround(NMAX*HIFRAC);
  // stride per night and per band: spread the pulses we need over the whole night's dump
  int perNightHi = std::max(1, (int)ceil((double)wantHi/std::max((size_t)1, nights.size())));
  int perNightLo = std::max(1, (int)ceil((double)(NMAX-wantHi)/std::max((size_t)1, nights.size())));
  for(size_t i = 0; i < nights.size(); i++){
    Night& N = nights[i];
    N.strHi = std::max(1, (int)(N.hi.size()/std::max(1, std::min(perNightHi, MAXPERNIGHT))));
    N.strLo = std::max(1, (int)(N.lo.size()/std::max(1, std::min(perNightLo, MAXPERNIGHT))));
  }
  std::vector<CandPulse> chosen; int nChosenHi = 0;
  for(bool any = true; any && (int)chosen.size() < wantHi; ){
    any = false;
    for(size_t i = 0; i < nights.size() && (int)chosen.size() < wantHi; i++){
      Night& N = nights[i];
      while(N.posHi < (int)N.hi.size() && N.taken < MAXPERNIGHT){
        CandPulse& p = N.hi[N.posHi]; N.posHi += N.strHi;
        std::vector<double> t, raw, norm; std::string h1;
        if(!readPulse(TString::Format("%s/pulse_%04d.txt", p.dir.Data(), p.num), t, raw, norm, h1)) continue;
        if(saturated(raw, SATLO, SATHI)){ nSat++; continue; }
        { std::istringstream is(p.line);
          int num; std::string file, tree; long evt; int ch; double bb, AA; int im;
          is >> num >> file >> tree >> evt >> ch >> bb >> AA >> im;
          if(veto.count(TString::Format("%s %ld %d", file.c_str(), evt, ch).Data())){ nVetoed++; continue; }
          const char* why = "";
          if(checkEvent && !eventOK(rc, file, tree, evt, ch, SELDROOPMAX, FRACDROOPMAX, SIGRATIOMAX, &why)){ nBadEvent++; continue; }
          if(!passesOneSource(file, tree, evt, ch)) continue;
        }
        chosen.push_back(p); N.taken++; nChosenHi++; any = true; break;
      }
    }
  }
  for(bool any = true; any && (int)chosen.size() < NMAX; ){
    any = false;
    for(size_t i = 0; i < nights.size() && (int)chosen.size() < NMAX; i++){
      Night& N = nights[i];
      while(N.posLo < (int)N.lo.size() && N.taken < MAXPERNIGHT){
        CandPulse& p = N.lo[N.posLo]; N.posLo += N.strLo;
        std::vector<double> t, raw, norm; std::string h1;
        if(!readPulse(TString::Format("%s/pulse_%04d.txt", p.dir.Data(), p.num), t, raw, norm, h1)) continue;
        if(saturated(raw, SATLO, SATHI)){ nSat++; continue; }
        { std::istringstream is(p.line);
          int num; std::string file, tree; long evt; int ch; double bb, AA; int im;
          is >> num >> file >> tree >> evt >> ch >> bb >> AA >> im;
          if(veto.count(TString::Format("%s %ld %d", file.c_str(), evt, ch).Data())){ nVetoed++; continue; }
          const char* why = "";
          if(checkEvent && !eventOK(rc, file, tree, evt, ch, SELDROOPMAX, FRACDROOPMAX, SIGRATIOMAX, &why)){ nBadEvent++; continue; }
          if(!passesOneSource(file, tree, evt, ch)) continue;
        }
        chosen.push_back(p); N.taken++; any = true; break;
      }
    }
  }
  if(nChosenHi < wantHi && !chronological)
    printf("WARNING: wanted %d pulses in the %g-%g ADC band, got %d (per-night cap %d, or the band is exhausted)\n",
           wantHi, HILO, HIHI, nChosenHi, MAXPERNIGHT);
  // crosstalkremoval version 2: when every candidate is taken, number the images in time order (night in <dirlist>
  // order, then the order the night's scan found them in) instead of one night after another in turn
  if(chronological)
    std::stable_sort(chosen.begin(), chosen.end(), [&](const CandPulse& a, const CandPulse& b){
      const int nightA = byName[gSystem->BaseName(a.dir)], nightB = byName[gSystem->BaseName(b.dir)];
      return nightA != nightB ? nightA < nightB : a.num < b.num; });

  // ---- write the chosen pulses and average them ------------------------------------------
  gSystem->mkdir(outdir, kTRUE);
  std::vector<std::string> idxLines;          // written after the template, see writeIndex below
  std::vector<double> sum, tax; int n = 0;
  for(size_t k = 0; k < chosen.size(); k++){
    CandPulse& p = chosen[k];
    std::vector<double> t, raw, norm; std::string h1;
    readPulse(TString::Format("%s/pulse_%04d.txt", p.dir.Data(), p.num), t, raw, norm, h1);
    FILE* po = fopen(TString::Format("%s/pulse_%04d.txt", outdir, (int)k+1), "w");
    fprintf(po, "%s\n", h1.c_str());
    fprintf(po, "# full trace, %zu samples. columns: sample  t_ns(0=minimum)  raw_ADC  normalised=(raw-baseline)/amplitude  in_window(1=used for the average, %g..%g ns)\n",
            t.size(), T0_NS, T1_NS);
    int j = 0;
    for(size_t i = 0; i < t.size(); i++){
      int inwin = (t[i] >= T0_NS-0.001 && t[i] <= T1_NS+0.001) ? 1 : 0;
      fprintf(po, "%zu %g %g %.6f %d\n", i, t[i], raw[i], norm[i], inwin);
      if(inwin){ if((int)sum.size() <= j){ sum.push_back(0); tax.push_back(t[i]); } sum[j] += norm[i]; j++; }
    }
    fclose(po);
    // carry over the per-event record if buildtemplate.C wrote one
    { TString esrc = TString::Format("%s/event_%04d.txt", p.dir.Data(), p.num);
      if(!gSystem->AccessPathName(esrc))
        gSystem->CopyFile(esrc, TString::Format("%s/event_%04d.txt", outdir, (int)k+1), kTRUE); }
    idxLines.push_back(Form("%04d %s  (%s)", (int)k+1, p.line.substr(p.line.find(' ')+1).c_str(), p.dir.Data()));
    n++;
  }

  FILE* o = fopen(templ, "w"); fprintf(o, "750 1\n");
  for(size_t k = 0; k < sum.size(); k++) fprintf(o, "%g %.6f\n", tax[k], sum[k]/n);
  fprintf(o, "*\n"); fclose(o);

  // the index is the reproducible definition of the template, so it records how to get back
  // to the raw data and how to turn it into the template -- see writeIndex above
  double dt = (tax.size() > 1) ? tax[1]-tax[0] : 0;
  writeIndex(TString::Format("%s/index.txt", outdir), idxLines, templ, archive, dt,
             T0_NS, T1_NS, NMAX, MAXPERNIGHT, HIFRAC, HILO, HIHI, SATLO, SATHI,
             SELDROOPMAX, FRACDROOPMAX, SIGRATIOMAX, dirlist, vetofile, oneSourceNote);

  // ---- report ----------------------------------------------------------------------------
  int nUsed = 0; for(size_t i = 0; i < nights.size(); i++) if(nights[i].taken) nUsed++;
  printf("chosen %d pulses (%d in the high band, %.0f%%), %d rejected as saturated, %d rejected on event health, %d vetoed by hand, %d nights contributing\n",
         n, nChosenHi, n ? 100.0*nChosenHi/n : 0, nSat, nBadEvent, nVetoed, nUsed);
  if(requireOneSource) printf("one-source rules rejected %d: %d with a pixel of the SIAB in the same peak bin, %d with a touching pixel outside the SIAB in time, %d with another pixel outside the SIAB in time\n",
         nSameBinInSIAB + nLitNeighbour + nLitElsewhere, nSameBinInSIAB, nLitNeighbour, nLitElsewhere);
  printf("per night (max %d): ", MAXPERNIGHT);
  for(size_t i = 0; i < nights.size(); i++) if(nights[i].taken) printf("%s:%d ", nights[i].name.Data(), nights[i].taken);
  printf("\n");
  printf("template %s : %zu points, %g .. %g ns, t=0 at the minimum\n",
         templ, sum.size(), tax.empty()?0:tax.front(), tax.empty()?0:tax.back());
}
