// primcount.C (lowamp/weak100, 2026-11-25): per host of a list, pixels that the PI rule would call primaries at floors 25-240 ADC.
// Prep = allsignal/CrosstalkRemoval.h:291-295 (pedestal 0-99, rms >= 3 ADC = use, y_raw = pedestal - min(230-250)); rule = other SIABs
// y_raw > floor (the trigger SIAB's 0.2 x brightest rule is NOT applied here: an upper count). SIABs with >= 13 such pixels have < 4
// receivers left (kMinRecv, CrosstalkRemoval.h:85). Output: one row per host and floor; summary medians per floor.
#include <TFile.h>
#include <TTree.h>
#include <fstream>
#include <sstream>
#include <set>
#include <map>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
void primcount(const char* HOSTS, const char* SCAN, const char* OUT){
  const double fl[6] = {25, 50, 75, 100, 150, 240}; const int NF = 6;
  std::set<std::string> want; std::set<std::string> nights;
  { std::ifstream in(HOSTS); std::string l; while(std::getline(in, l)){ if(l.empty() || l[0] == '#') continue; std::istringstream s(l); std::string n, f; long e; s >> n >> f >> e; want.insert(n + " " + f + " " + std::to_string(e)); nights.insert(n); } }
  FILE* o = fopen(OUT, "w"); fprintf(o, "# host floor_ADC n_pixels_above n_SIABs_with n_SIABs_ge13\n");
  std::vector<std::vector<double>> np(NF), ns(NF), n13(NF);
  for(auto& n : nights){ TFile f(Form("%s/nights/%s/events.root", SCAN, n.c_str())); TTree* t = (TTree*)f.Get("events"); if(!t) continue;
    char night[16], file[256]; Long64_t entry; static Short_t raw[256*512];
    t->SetBranchAddress("night", night); t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry); t->SetBranchAddress("raw", raw);
    for(Long64_t k = 0; k < t->GetEntries(); k++){ t->GetEntry(k); const std::string key = std::string(night) + " " + file + " " + std::to_string((long)entry); if(!want.count(key)) continue;
      std::vector<double> y(256, -1e9);
      for(int c = 0; c < 256; c++){ const Short_t* r = raw + c*512; double s = 0; for(int i = 0; i < 100; i++) s += r[i]; const double p = s/100; if(p < 3000 || p > 4100) continue;
        double v = 0; for(int i = 0; i < 100; i++) v += (r[i]-p)*(r[i]-p); if(std::sqrt(v/100) < 3) continue; double mn = 1e9; for(int i = 230; i <= 250; i++) mn = std::min(mn, (double)r[i]); y[c] = p - mn; }
      for(int j = 0; j < NF; j++){ int a = 0; std::map<int,int> per; for(int c = 0; c < 256; c++) if(y[c] > fl[j]){ a++; per[c/16]++; } int s13 = 0; for(auto& q : per) s13 += q.second >= 13;
        fprintf(o, "%s %.0f %d %zu %d\n", key.c_str(), fl[j], a, per.size(), s13); np[j].push_back(a); ns[j].push_back(per.size()); n13[j].push_back(s13); } } }
  auto med = [](std::vector<double> v){ if(v.empty()) return -1.0; std::sort(v.begin(), v.end()); return v[v.size()/2]; };
  for(int j = 0; j < NF; j++){ printf("floor %3.0f ADC: hosts %zu, median pixels above %.0f, median SIABs with one %.0f, median SIABs with >= 13 (< 4 receivers) %.0f\n", fl[j], np[j].size(), med(np[j]), med(ns[j]), med(n13[j]));
    fprintf(o, "# summary floor %.0f median_pixels %.0f median_SIABs %.0f median_SIABs_ge13 %.0f\n", fl[j], med(np[j]), med(ns[j]), med(n13[j])); }
  fclose(o); }
