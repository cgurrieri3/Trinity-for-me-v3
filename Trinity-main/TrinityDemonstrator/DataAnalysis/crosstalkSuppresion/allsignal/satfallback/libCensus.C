// libCensus.C (allsignal/satfallback, 2026-11-20): saturated templates in the library, per floor run (sat_run1..4).
// Per run: pixels with a template, and how many build events stand behind it (pairs tree "events", largest over the pixel's receivers;
// low_statistics = fewer than 10 events, not_checked = 1 event: buildtemplates_sat.C:369-370, LOWSTAT 10 in run_allpixels.sh).
// Also every (pixel, run) without a template. Output lines start with "census" (read by make_numbers_satfallback.sh).
void libCensus(const char* f){
  TFile* F = TFile::Open(f); if(!F || F->IsZombie()){ printf("census ERROR cannot open %s\n", f); return; }
  TTree* t = (TTree*)F->Get("pairs"); if(!t){ printf("census ERROR no pairs tree\n"); return; }
  int src, cs, ev; t->SetBranchAddress("source", &src); t->SetBranchAddress("case", &cs); t->SetBranchAddress("events", &ev);
  std::map<std::pair<int,int>, int> m;
  for(Long64_t i = 0; i < t->GetEntries(); i++){ t->GetEntry(i); if(cs >= 3) m[{src, cs}] = std::max(m[{src, cs}], ev); }
  for(int c = 3; c <= 6; c++){ int n = 0, one = 0, lt10 = 0, ge10 = 0, obj = 0;
    for(int p = 0; p < 256; p++) if(F->Get(Form("P%03d/sat_run%d", p, c - 2))) obj++;
    for(auto& kv : m) if(kv.first.second == c){ n++; if(kv.second <= 1) one++; if(kv.second < 10) lt10++; else ge10++; }
    printf("census sat_run%d objects %d pixels_in_pairs %d one_event %d below10 %d atleast10 %d\n", c - 2, obj, n, one, lt10, ge10); }
  int miss4 = 0, miss4has3 = 0; std::string no34;
  for(int p = 0; p < 256; p++){ const bool h3 = F->Get(Form("P%03d/sat_run3", p)), h4 = F->Get(Form("P%03d/sat_run4", p));
    if(!h4){ miss4++; if(h3) miss4has3++; else no34 += Form(" P%d", p); } }
  printf("census run4_missing %d with_run3 %d without_run3:%s\n", miss4, miss4has3, no34.c_str());
}
