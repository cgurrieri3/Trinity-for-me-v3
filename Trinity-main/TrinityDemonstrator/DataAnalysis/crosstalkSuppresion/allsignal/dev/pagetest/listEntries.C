// print "night file entry" of the first n entries of an events.root (dev helper, 2026-11-15)
void listEntries(const char* fn, int n = 13){ TFile f(fn); TTree* t = (TTree*)f.Get("events"); char night[16], file[256]; Long64_t entry;
  t->SetBranchAddress("night", night); t->SetBranchAddress("file", file); t->SetBranchAddress("entry", &entry);
  for(Long64_t k = 0; k < std::min<Long64_t>(n, t->GetEntries()); k++){ t->GetEntry(k); printf("LIST %s %s %lld\n", night, file, entry); } }
