#!/bin/bash
# run_script.sh

# ./run_script.sh /DataAnalysis/MakeThingsPretty/CleanedPixelTimingGifs/CleanedPixelTimingGifs.txt
# The list path is inside TrinityDemonstrator, and the File column inside the list uses /cedar/ paths.
# RISE_FRACTION, TIME_WINDOW and SATURATED_MODEL in front work as for the cleaning's run_script.sh, e.g.
#   SATURATED_MODEL=2 ./run_script.sh /DataAnalysis/MakeThingsPretty/CleanedPixelTimingGifs/CleanedPixelTimingGifs.txt
LIST=$1
echo "Making cleaned-pixel timing gifs from $LIST"
# Same ExACT bind as compile_script.sh: the binary loads libExACT.so from /exact/dict at runtime.
apptainer exec --bind /data/TrinityLabComputer/Trinity/exact:/exact,/projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator:/cedar /projects/cos-lab-aotte6/cos-4a17118/Trinity/TrinityDemonstrator/DataAnalysis/containers/rootandexact.sif /cedar/DataAnalysis/MakeThingsPretty/CleanedPixelTimingGifs/MakeCleanedPixelTimingGif $LIST /cedar/
