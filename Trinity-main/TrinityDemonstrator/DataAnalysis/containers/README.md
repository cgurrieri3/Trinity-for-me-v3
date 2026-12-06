These are all the group containers for root and python


containers can be built with 
apptainer build file.sif file.def
except rootandexact, which has to be built with ./build_rootandexact.sh

rootandexact.sif/.def is for root and exact to run scripts 
  ExACT is cloned from github.gatech.edu over SSH as whoever builds it. The one-time SSH
  setup, the build command and fixes for build errors are in README_rootandexact.md.
python3_10.sif/.def is for python script and includes pip installed packages



packinglist.def is a sample file
Origanlroot.sif is just root installed
