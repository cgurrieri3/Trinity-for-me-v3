// =====================================================================================
//  paircorrelation_many.C  (crosstalkremoval Phase 4, new 2026-11-04)
//  Runs paircorrelation.C (unchanged, included) for every line of a job file, in ONE ROOT session: the all-pixel batch makes
//  the pair correlation plots of all 63 receivers of a source in several A ranges, unsaturated, saturated, combined and by
//  floor run (~600 plots per source); one container start per plot would take ~40 min per source.
//  Job file, one call per line (whitespace separated; "-" = empty string):
//    table  source  receiver  outdir  AMIN_ADC  AMAX_ADC  compare_table  floorruns_file
//  Usage (rootandexact.sif): root -l -b -q 'paircorrelation_many.C+("jobs.txt")'
// =====================================================================================
#include "paircorrelation.C"
#include <fstream>
#include <sstream>
#include <string>
#include <TROOT.h>

void paircorrelation_many(const char* jobfile)
{
  gErrorIgnoreLevel = kWarning;                     // no "Info in <TCanvas::Print>" line per plot
  std::ifstream in(jobfile); std::string l; int n = 0, bad = 0;
  while(std::getline(in, l)){
    if(l.empty() || l[0] == '#') continue;
    std::istringstream is(l); std::string table, outdir, compare, floorruns; int source, receiver; double amin, amax;
    if(!(is >> table >> source >> receiver >> outdir >> amin >> amax >> compare >> floorruns)){ printf("bad job line: %s\n", l.c_str()); bad++; continue; }
    if(compare == "-") compare = ""; if(floorruns == "-") floorruns = "";
    paircorrelation(table.c_str(), source, receiver, outdir.c_str(), amin, amax, compare.c_str(), floorruns.c_str());
    gROOT->GetListOfCanvases()->Delete();
    n++;
  }
  printf("paircorrelation_many: %d plots from %s (%d bad lines)\n", n, jobfile, bad);
}
