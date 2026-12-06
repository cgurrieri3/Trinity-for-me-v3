// =====================================================================================
//  checklibrary.C  (crosstalkremoval Phase 4, new 2026-11-04)
//  Reads EVERY value of the packed library through library/CrosstalkTemplates.h and compares it with the text templates it was
//  packed from (library/PrimaryPixel<NNN>/data/response_unsat/, response_sat/): the largest absolute and relative difference
//  per source and case (the text files carry 6 significant digits, the library stores floats). Also counts the pairs of the
//  "pairs" tree against the template rows, and times the reading.
//  Usage: root -l -b -q 'checklibrary.C+("library/CrosstalkTemplates_v1.root","library","all")'
// =====================================================================================
#include "../library/CrosstalkTemplates.h"
#include <TStopwatch.h>
#include <fstream>
#include <sstream>
#include <set>

namespace {
  struct Tab { std::vector<int> px; std::map<int, std::vector<double>> v; bool ok = false; };
  Tab ReadTab(const std::string& fn){ Tab T; std::ifstream in(fn); std::string l; if(!in) return T;
    while(std::getline(in, l)){ if(l.rfind("# u_ns", 0) == 0){ std::istringstream is(l.substr(2)); std::string w; is >> w; while(is >> w) if(w[0] == 'P') T.px.push_back(atoi(w.c_str()+1)); continue; }
      if(l.empty() || l[0] == '#') continue; std::istringstream is(l); double u; is >> u; for(int p : T.px){ double a, e; is >> a >> e; T.v[p].push_back(a); } }
    T.ok = !T.px.empty(); return T; }
}

void checklibrary(const char* file = "library/CrosstalkTemplates_v1.root", const char* root = "library", const char* pixels = "all")
{
  std::set<int> want; if(std::string(pixels) != "all"){ std::stringstream ss(pixels); std::string t; while(std::getline(ss, t, ',')) want.insert(atoi(t.c_str())); }
  TStopwatch sw; xtalk::Library lib; if(!lib.Open(file)) return;
  double gAbs = 0, gRel = 0; long nVal = 0; int nObj = 0, nMissing = 0, nRowsBad = 0;
  for(int p = 0; p < 256; p++){
    if(!want.empty() && !want.count(p)) continue;
    const std::string D = Form("%s/PrimaryPixel%03d/data", root, p);
    if(!lib.Primary(p)) continue;
    for(int cs = 0; cs < xtalk::kNCases; cs++){
      const xtalk::SourceCase* sc = lib.Get(p, cs);
      std::vector<Tab> tabs;
      if(cs == 0) tabs.push_back(ReadTab(D + "/response_unsat/templates_mates_low_linear.txt"));
      else if(cs == 1) tabs.push_back(ReadTab(D + "/response_unsat/templates_mates_high_constant.txt"));
      else if(cs == 2) tabs.push_back(ReadTab(D + "/response_unsat/templates_quadrant_linear.txt"));
      else { const int r = cs - 2; tabs.push_back(ReadTab(Form("%s/response_sat/templates_run%d_mates_constant.txt", D.c_str(), r))); tabs.push_back(ReadTab(Form("%s/response_sat/templates_run%d_quadrant_constant.txt", D.c_str(), r))); }
      bool textOk = true; for(auto& t : tabs) textOk = textOk && t.ok;
      if(!sc){ if(textOk){ printf("P%d %s: in the text files but not in the library\n", p, xtalk::CaseName(cs)); nMissing++; } continue; }
      nObj++; double mAbs = 0, mRel = 0; size_t nRowsText = 0;
      for(auto& t : tabs) for(int q : t.px){ nRowsText++; const int row = sc->Row(q); if(row < 0){ nRowsBad++; continue; }
        const auto& v = t.v.at(q); for(size_t b = 0; b < v.size(); b++){ const double d = fabs(v[b] - sc->T[row][b]); mAbs = std::max(mAbs, d); if(fabs(v[b]) > 1e-12) mRel = std::max(mRel, d/fabs(v[b])); nVal++; } }
      if(nRowsText != sc->receivers.size()) nRowsBad++;
      gAbs = std::max(gAbs, mAbs); gRel = std::max(gRel, mRel);
      int nPairs = 0; for(int q : sc->receivers) if(lib.Pair(p, cs, q)) nPairs++;
      printf("P%d %-10s %2zu receivers, pairs %2d, largest |difference| %.3g (relative %.3g)\n", p, xtalk::CaseName(cs), sc->receivers.size(), nPairs, mAbs, mRel);
    }
  }
  lib.PrintStats();
  printf("checklibrary: %d objects, %ld values compared, largest |difference| %.3g, largest relative %.3g; %d in text but missing, %d row mismatches; %.1f s\n",
         nObj, nVal, gAbs, gRel, nMissing, nRowsBad, sw.RealTime());
}
