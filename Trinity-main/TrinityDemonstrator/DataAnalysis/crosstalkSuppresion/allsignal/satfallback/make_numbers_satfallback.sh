#!/bin/bash
# make_numbers_satfallback.sh (allsignal/satfallback, 2026-11-20, DECISIONS 107) -> satfallback_numbers.txt: every number the write-up
# quotes about the saturated-template fallback. Read by ../Writeup/make_numbers.sh (grep of fixed line starts). Needs the ROOT container
# (libCensus.C) and Kerberos for /projects.
#   census ...   library v1 saturated templates per floor run (libCensus.C)
#   builder ...  MAXRUN / LOWSTAT of the library build (../../templates/run_allpixels.sh)
#   batch ...    stored cosmic batch pages_cosmic + pages_cosmic_every4 (model 1201fe87; its case rule = SatCase, no fallback):
#                events, saturated primaries, those whose floor run has no template for the pixel, floor runs >= 5 and >= 7
#   regress ...  ../dev/satfallback: AS_SATFALLBACK 0 vs devset_v4clean (58d940ac), 1 vs 0, 2 vs 1 (files that differ)
. "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/../../paths.sh"   # machine paths: crosstalkSuppresion/paths.sh
cd "$(dirname "$(readlink -f "$0")")"; AS=..; OUT=satfallback_numbers.txt; T=$OUT.part
RE=$XT_SIF
LIB=$XT_ROOT/library/CrosstalkTemplates_v1.root
{ echo "# make_numbers_satfallback.sh $(date '+%F %T'); library $LIB md5 $(md5sum $LIB | cut -c1-8)"
  apptainer exec --bind $XT_BINDS "$RE" root -l -b -q "libCensus.C(\"$LIB\")" 2>&1 | grep '^census'
  ma=$(grep -m1 -E '^ *REJSIGMA=6; REJMINPE=10; MAXRUN=[0-9]+; LOWSTAT=[0-9]+' ../../templates/run_allpixels.sh | grep -o -E 'MAXRUN=[0-9]+|LOWSTAT=[0-9]+' | tr '=\n' '  ')
  echo "builder $ma line $(grep -n -m1 -E '^ *REJSIGMA=6; REJMINPE=10; MAXRUN=[0-9]+' ../../templates/run_allpixels.sh | cut -d: -f1)"
  # missing (pixel run) list from the census macro's objects: rebuild it here with the same file
  apptainer exec --bind $XT_BINDS "$RE" root -l -b -q -e "TFile* F = TFile::Open(\"$LIB\"); for(int p = 0; p < 256; p++) for(int r = 1; r <= 4; r++) if(!F->Get(Form(\"P%03d/sat_run%d\", p, r))) printf(\"miss %d %d\\n\", p, r);" 2>&1 | grep '^miss' > $T.miss
  find $AS/pages_cosmic $AS/pages_cosmic_every4 -maxdepth 2 -name summary.txt | xargs awk -v M=$T.miss '
    BEGIN { while((getline l < M) > 0){ split(l, a, " "); miss[a[2] " " a[3]] = 1 } }
    FNR == 1 { ev++ }
    $1 == "primary" && $3 == 1 { k = FILENAME ":" $2; if(k in seen) next; seen[k] = 1; sat++
      if($9 >= 5){ five++; if($9 >= 7) seven++; fev[FILENAME] = 1 } else if(($2 " " $9) in miss){ m++; mev[FILENAME] = 1; mr[$9]++ } }
    END { nm = 0; for(e in mev) nm++; nf = 0; for(e in fev) nf++
      print "part", ev, sat, m, mr[3] + 0, mr[4] + 0, nm, five, nf, seven }' | awk '{ for(i = 2; i <= NF; i++) t[i] += $i }   # xargs may split the files into several awk calls
    END { printf "batch events %d saturated_primaries %d missing_run %d missing_run3 %d missing_run4 %d missing_events %d floor5plus %d floor5plus_events %d floor7plus %d\n", t[2], t[3], t[4], t[5], t[6], t[7], t[8], t[9], t[10] }'
  D=$AS/dev/satfallback
  cmpruns(){ local A=$1 N=$2 bad=0 tot=0 evs=""; for d in $N/event_*; do e=$(basename $d); for f in pixels.txt rounds.txt camera_pe.txt; do tot=$((tot+1)); cmp -s $A/$e/$f $d/$f || { bad=$((bad+1)); evs="$evs $e"; }; done
      tot=$((tot+1)); body(){ sed -n 2p "$1" | sed 's/ [0-9.]* s$//'; sed -n '3,$p' "$1"; }   # summary.txt minus line 1 (settings) and the seconds
      cmp -s <(body $A/$e/summary.txt) <(body $d/summary.txt) || { bad=$((bad+1)); evs="$evs $e"; }; done
    for f in siabs.txt quadrants.txt; do tot=$((tot+1)); cmp -s $A/$f $N/$f || bad=$((bad+1)); done
    echo "$bad $tot $(echo $evs | tr ' ' '\n' | sort -u | grep -c event_) $(ls -d $N/event_* | wc -l)"; }
  set -- $(cmpruns $AS/devset_v4clean $D/devset_sf0); echo "regress sf0_vs_v4clean differ $1 of $2 files, events_changed $3 of $4"
  set -- $(cmpruns $D/devset_sf0 $D/devset_sf1);     echo "regress sf1_vs_sf0 differ $1 of $2 files, events_changed $3 of $4"
  [ -f $D/devset_sf2/DONE ] && { set -- $(cmpruns $D/devset_sf1 $D/devset_sf2); echo "regress sf2_vs_sf1 differ $1 of $2 files, events_changed $3 of $4"; }
  # which events changed, with their fallback flags (sf1 vs sf0 and sf2 vs sf1)
  for pr in "devset_sf0 devset_sf1" "devset_sf1 devset_sf2"; do set -- $pr
    for d in $D/$2/event_*; do e=$(basename $d); cmp -s $D/$1/$e/pixels.txt $d/pixels.txt && continue
      echo "changed $2 ${e#event_} primaries $(sed -n 2p $d/summary.txt | grep -o -E '[0-9]+ primar' | grep -o -E '[0-9]+') flags $(grep -o -E 'P[0-9]+_satrun[0-9]+_used[0-9]' $d/summary.txt | sort -u | tr '\n' ',' | sed 's/,$//')"; done; done
} > $T
rm -f $T.miss; n=$(grep -c -E '^(census|builder|batch|regress) ' $T)
[ "$n" -ge 9 ] && ! grep -q 'ERROR' $T || { echo "make_numbers_satfallback: only $n lines or an ERROR - not written"; cat $T; exit 1; }
mv $T $OUT; cat $OUT
