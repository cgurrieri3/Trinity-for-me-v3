// testModel.C (allsignal/dev, 2026-11-14): compile + smoke test of ../CrosstalkRemoval.h on events of a new scan's events.root.
// Usage: testModel("<events.root>", first entry, number, verbose). Settings from AS_* (xtr::Settings::FromEnv).
R__ADD_INCLUDE_PATH(/exact/dict/include)
R__LOAD_LIBRARY(/exact/dict/libExACT.so)
#include "../CrosstalkRemoval.h"
#include <TFile.h>
#include <TTree.h>
#include <TStopwatch.h>
void testModel(const char* fn, Long64_t first = 0, int num = 1, int verbose = 1){
  setvbuf(stdout, NULL, _IOLBF, 0);
  xtr::Model m; if(!m.Open("../../library/CrosstalkTemplates_v1.root")) return;
  xtr::Settings s = xtr::Settings::FromEnv(); s.verbose = verbose; printf("settings: %s\n", s.Text().c_str());
  TFile f(fn); TTree* t = (TTree*)f.Get("events"); if(!t){ printf("no events tree\n"); return; }
  static Short_t raw[256*512]; char night[16], file[256]; Long64_t entry; Int_t nroi = 0, roi[64], setNew = -9;
  t->SetBranchAddress("raw", raw); t->SetBranchAddress("night", night); t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry);
  t->SetBranchAddress("nroi", &nroi); t->SetBranchAddress("roimusic", roi); t->SetBranchAddress("set_new", &setNew);
  for(Long64_t k = first; k < std::min(first + num, t->GetEntries()); k++){ t->GetEntry(k);
    std::vector<Int_t> rv(roi, roi + nroi);
    printf("\n===== tree entry %lld: %s %s E%lld, set_new %d\n", k, night, file, entry, setNew);
    TStopwatch sw; xtr::Result r = m.Correct(raw, rv, s);
    printf("===== %.2f s real; flags %s\n", sw.RealTime(), r.Flags().c_str()); }
}
