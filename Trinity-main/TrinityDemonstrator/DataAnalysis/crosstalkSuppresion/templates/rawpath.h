// =====================================================================================
//  rawpath.h
//
//  Turn a row of pulses_final/index.txt back into the raw file it was measured from, so
//  every macro here resolves paths the same way and none of them needs lists/ or
//  rawlinks_shared/ to exist.
//
//  The index records the BARE file name as ROOT saw it, through the colon-free symlinks of
//  rawlinks_shared/ (ROOT cannot open a path containing ':').  The archive keeps the colons,
//  so the timestamp has to be mapped back, and the night comes from the source_dir column:
//
//      <archive>/<night>/RawDataMerged/<file with colons restored>
//
//  See the header of pulses_final/index.txt, which records the same rule for a reader who
//  has only that file.
// =====================================================================================
#ifndef PULSE_TEMPLATE_RAWPATH_H
#define PULSE_TEMPLATE_RAWPATH_H
#include <TString.h>
#include <cctype>

namespace rawpath {

  const char* kArchive = "/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/MergedData/Output";

  // CoBo0_AsAd0_2024-11-25T07_05_55.775_0000.root -> ..._2024-11-25T07:05:55.775_0000.root
  // Only the first two '_' of the T<hh>_<mm>_<ss.sss> group are colons; the trailing
  // "_0000" and everything before the T are left alone.
  inline TString restoreColons(const TString& bare){
    TString s(bare);
    Ssiz_t T = s.Index("T");
    if(T != kNPOS){
      int done = 0;
      for(Ssiz_t i = T+1; i < s.Length() && done < 2; i++){
        if(s[i] == '_'){ s[i] = ':'; done++; }
        else if(!isdigit(s[i])) break;
      }
    }
    return s;
  }

  // "(pulses_hi/20241125)" or "pulses_hi/20241125" -> "20241125"
  inline TString nightOf(const TString& sourceDir){
    TString s(sourceDir); s.ReplaceAll("(", ""); s.ReplaceAll(")", "");
    Ssiz_t sl = s.Last('/');
    return (sl == kNPOS) ? s : TString(s(sl+1, s.Length()));
  }

  // Two layouts: the raw archive, <archive>/<night>/RawDataMerged/<file>, and the cleaning's merged files,
  // <archive>/<night>/Merged_<file>, used when the archive path ends in MergedData/Output.
  inline TString resolve(const TString& bareFile, const TString& night, const char* archive = kArchive){
    const TString file = restoreColons(bareFile);
    if(TString(archive).EndsWith("MergedData/Output"))
      return TString::Format("%s/%s/%s%s", archive, night.Data(), file.BeginsWith("Merged_") ? "" : "Merged_", file.Data());
    return TString::Format("%s/%s/RawDataMerged/%s", archive, night.Data(), file.Data());
  }

}
#endif
