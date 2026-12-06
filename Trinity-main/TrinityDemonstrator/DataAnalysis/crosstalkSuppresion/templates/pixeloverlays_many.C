// =====================================================================================
//  pixeloverlays_many.C  (crosstalkremoval Phase 4, new 2026-11-04)
//  Runs pixeloverlays.C (included; its default-off XTALK_OVERLAYCACHE switched on here) for every line of a job file in ONE
//  ROOT session, so a source's raw events are read from the NFS share once and every overlay variant is drawn from memory
//  (your choice 2026-11-04: overlays drawn later and faster; ~10 reads of ~3 min per pixel before).
//  Job file, one call per line (whitespace separated; PIXELS "-" = all 256 + the 256-panel correlation, "none" = only the
//  correlation, or a comma list):
//    source  indexfile  outdir  PEDFIRST  PEDLAST  PIXELS  NORM  AMIN_ADC  AMAX_ADC  COLOURBY
//  Usage (rootandexact.sif, ExACT include path set): root -l -b -q 'pixeloverlays_many.C+("jobs.txt")'
// =====================================================================================
#include "pixeloverlays.C"
#include <TSystem.h>
#include <TROOT.h>
#include <fstream>
#include <sstream>
#include <string>

void pixeloverlays_many(const char* jobfile)
{
  gSystem->Setenv("XTALK_OVERLAYCACHE", "1");
  gErrorIgnoreLevel = kWarning;
  std::ifstream in(jobfile); std::string l; int n = 0, bad = 0;
  while(std::getline(in, l)){
    if(l.empty() || l[0] == '#') continue;
    std::istringstream is(l); int source, pf, pl, norm, colourby; std::string idx, outdir, pixels; double amin, amax;
    if(!(is >> source >> idx >> outdir >> pf >> pl >> pixels >> norm >> amin >> amax >> colourby)){ printf("bad job line: %s\n", l.c_str()); bad++; continue; }
    if(pixels == "-") pixels = "";
    pixeloverlays(source, idx.c_str(), outdir.c_str(), pf, pl, 230, 250, rawpath::kArchive, pixels.c_str(), norm, amin, amax, colourby);
    gROOT->GetListOfCanvases()->Delete();
    n++;
  }
  printf("pixeloverlays_many: %d calls from %s (%d bad lines)\n", n, jobfile, bad);
}
