#!/bin/bash
# night_pedestal_shift.sh [night output dir] (2026-11-23): |pedestal_after - pedestal_raw| (mean of samples 0-99, ADC) over every PIXEL row of
# a CorrectedData night (CrosstalkFit/*.txt; columns 23 = pedestal_raw_ADC, 24 = pedestal_after_ADC by the "# cols PIXEL" line, checked
# below) -> night_pedestal_shift.txt. Default: the test night 20241023, TestDay_cleanprim (model 58d940ac).
D=${1:-/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/CorrectedData/TestDay_cleanprim/20241023}
f1=$(ls $D/CrosstalkFit/*.txt | head -1)
c=$(grep -m1 '^# cols PIXEL' "$f1" | tr ' ' '\n' | awk 'NR>2{print NR-2, $0}' | grep -E ' pedestal_(raw|after)_ADC$' | awk '{print $1}' | paste -sd' ')
[ "$c" = "23 24" ] || { echo "unexpected PIXEL columns: $c"; exit 1; }
awk -v d="$D" '/^PIXEL /{x=$24-$23; if(x<0)x=-x; n++; s+=x; if(x>1)a++; if(x>2)b++; if(x>5)c++; if(x>m)m=x} END{printf "night %s pixel_rows %d mean_abs_shift_ADC %.2f over1 %d over1_pct %.2f over2 %d over5 %d max_ADC %.1f\n", d, n, s/n, a, 100*a/n, b, c, m}' $D/CrosstalkFit/*.txt
