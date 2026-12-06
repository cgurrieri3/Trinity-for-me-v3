// =====================================================================================
//  decision_common.h  (crosstalkremoval Phase 4, Step 1 decision pages, new 2026-11-04)
//  Small helpers shared by decision_step7.C and decision_flat_noise.C: drawing text, reading the template text files of
//  buildtemplates.C / buildtemplates_sat.C, reading raw events (as buildtemplates.C does: rawpath::resolve, tree "Test",
//  branch "Events"), and the 2.5 ns template grid with buildtemplates.C's linear interpolation (lines 94-97).
// =====================================================================================
#ifndef DECISION_COMMON_H
#define DECISION_COMMON_H
#include "IEvent.h"
#include "../rawpath.h"
#include <TFile.h>
#include <TROOT.h>
#include <TTree.h>
#include <TLatex.h>
#include <TLine.h>
#include <TDatime.h>
#include <TString.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <cmath>

namespace dc {
  const int    kPixels = 256, kSamples = 512, kPixelsPerSIAB = 16;
  const double kADCperPE = 24.1;
  const double DU = 2.5, UMIN = -2500, UMAX = 2800;            // template grid of buildtemplates.C, ns
  const int    NB = (int)((UMAX - UMIN)/DU);
  // the "20 flat channels" of CHECKLIST.md Phase 6
  const int    kFlat[20] = {6, 9, 38, 41, 65, 78, 84, 97, 110, 116, 134, 137, 166, 169, 193, 206, 212, 225, 238, 244};

  inline double Interp(const std::vector<double>& T, double u){
    const double x = (u - UMIN)/DU - 0.5; int b = (int)floor(x); const double f = x - b;
    if(b < 0) return T[0]; if(b >= NB - 1) return T[NB-1];
    return T[b]*(1-f) + T[b+1]*f; }
  inline double Centre(int b){ return UMIN + (b + 0.5)*DU; }

  void Text(double x, double y, const char* s, double size, Color_t c = kBlack){
    TLatex* t = new TLatex(x, y, s); t->SetNDC(); t->SetTextSize(size); t->SetTextFont(42); t->SetTextColor(c); t->SetBit(kCanDelete); t->Draw(); }
  void HLine(double x0, double x1, double y, Color_t c = kGray+1, int st = 2){ TLine* l = new TLine(x0, y, x1, y); l->SetLineColor(c); l->SetLineStyle(st); l->SetBit(kCanDelete); l->Draw(); }
  void VLine(double x, double y0, double y1, Color_t c = kGray+1, int st = 2, int w = 1){ TLine* l = new TLine(x, y0, x, y1); l->SetLineColor(c); l->SetLineStyle(st); l->SetLineWidth(w); l->SetBit(kCanDelete); l->Draw(); }
  double NightTime(const std::string& n){ int d = atoi(n.c_str()); TDatime t(d/10000, (d/100)%100, d%100, 12, 0, 0); return t.Convert(); }

  // template text file: "# u_ns P144 err_P144 ..." then rows; returns pixel -> template on the grid (errors dropped)
  std::map<int, std::vector<double>> ReadTemplates(const char* fn){
    std::map<int, std::vector<double>> T; std::ifstream in(fn); std::string l; std::vector<int> cols;
    while(std::getline(in, l)){
      if(l.rfind("# u_ns", 0) == 0){ std::istringstream is(l.substr(2)); std::string w; is >> w; while(is >> w){ if(w[0] == 'P') cols.push_back(atoi(w.c_str()+1)); } for(int p : cols) T[p].reserve(NB); continue; }
      if(l.empty() || l[0] == '#') continue;
      std::istringstream is(l); double u; is >> u; for(int p : cols){ double v, e; is >> v >> e; T[p].push_back(v); }
    }
    return T; }

  // one event's 256 raw traces (empty vector = not readable)
  struct RawEvent { std::vector<std::vector<Int_t>> tr; bool ok = false; };
  class RawReader {
    std::string openFile; TFile* f = nullptr; TTree* t = nullptr; IEvent* ev = nullptr;
  public:
    ~RawReader(){ close(); }
    void close(){ if(ev){ delete ev; ev = nullptr; } if(f){ f->Close(); delete f; f = nullptr; } t = nullptr; openFile = ""; }
    RawEvent get(const std::string& file, const std::string& night, long entry){
      RawEvent r;
      if(file != openFile){ close();
        f = TFile::Open(rawpath::resolve(file.c_str(), night.c_str(), rawpath::kArchive)); gROOT->cd();   // pages' objects stay in memory, not in the raw file
        if(!f || f->IsZombie()){ f = nullptr; return r; }
        t = (TTree*)f->Get("Test"); if(!t){ close(); return r; }
        ev = new IEvent(); t->SetBranchAddress("Events", &ev); openFile = file; }
      if(!t || t->GetEntry(entry) <= 0) return r;
      r.tr.resize(kPixels); for(int c = 0; c < kPixels; c++) r.tr[c] = ev->GetSignalValue(c);
      r.ok = true; return r; }
  };
  inline double Mean(const std::vector<Int_t>& tr, int a, int b){ double s = 0; for(int k = a; k <= b; k++) s += tr[k]; return s/(b-a+1); }
  inline double Rms(const std::vector<Int_t>& tr, int a, int b, double m){ double s = 0; for(int k = a; k <= b; k++) s += (tr[k]-m)*(tr[k]-m); return sqrt(s/(b-a+1)); }
  inline int Cls(int source, int p){                              // 0 source, 1 SIAB mate, 2 quadrant, 3 other (as buildtemplates.C)
    int sx, sy, x, y; CameraBin(source, &sx, &sy); CameraBin(p, &x, &y);
    if(p == source) return 0; if(p/kPixelsPerSIAB == source/kPixelsPerSIAB) return 1; if(x/8 == sx/8 && y/8 == sy/8) return 2; return 3; }
}
#endif
