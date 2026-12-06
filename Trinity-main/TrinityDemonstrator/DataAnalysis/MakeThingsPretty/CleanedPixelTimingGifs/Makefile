# Makefile for MakeCleanedPixelTimingGif (copied from TimeWalkGiFs)
#
# The gif includes TimeWalkCleaning's EventCleaning.h and links that folder's other sources (PlotHelp, PCA,
# EventInfo and its dictionary), compiled here from the cleaning's own files. Every object here depends on the
# cleaning's headers, so "make" rebuilds the gif after the cleaning changes.
#
#By: Oscar F Romero Matamala
##https://root.cern/manual/io_custom_classes/

BIN_DIR := .
EXE := $(BIN_DIR)/MakeCleanedPixelTimingGif
DICT_DIR := ${EXACT_DIR}/dict
# the cleaning's folder as compile_script.sh binds it inside the container (only this folder itself is
# bound as the working directory, so a relative ../../ path does not reach it)
CLEANING_DIR := /cedar/DataAnalysis/event_cleaning/TimeWalkCleaning


ARCH := $(shell uname)

# linux flags
ifeq ($(ARCH),Linux)
CXX           = g++
CXXFLAGS      = -g -O3 -Wall -ggdb3 -fPIC -fno-strict-aliasing -D_FILE_OFFSET_BITS=64 -D_LARGE_FILE_SOURCE -D_LARGEFILE64_SOURCE
LD            = g++
LDFLAGS       = -g
SOFLAGS       = -shared
endif

# Apple OS X flags
ifeq ($(ARCH),Darwin)
CXX           = g++
CXXFLAGS      = -g -O3 -Wall -fPIC  -fno-strict-aliasing
LD            = g++
LDFLAGS       = -O
SOFLAGS       = -shared
endif

OutPutOpt     = -o

PREFIX		= /usr/local
# Root

ROOTCFLAGS   := $(shell root-config --cflags)
ROOTLIBS     := $(shell root-config --libs)
ROOTGLIBS    := $(shell root-config --glibs)
ROOTLDFLAGS  := $(shell root-config --ldflags)
ROOTLIBDIR   := $(shell root-config --libdir)

CLLFLAGS += $(ROOTLDFLAGS)

CXXFLAGS     += $(ROOTCFLAGS)
LIBS          = $(ROOTGLIBS)
LIBS         += -lMinuit -L./
LIBS		+= -L$(DICT_DIR)


INCLUDEFLAGS  = -Idict -Iinclude -I./inc/ -I$(DICT_DIR)/include -I./ -I$(CLEANING_DIR)
CXXFLAGS     += $(INCLUDEFLAGS)

ALLFLAGS = $(CXXFLAGS) $(CPPFLAGS) -Wall

# this folder's code, then the cleaning's sources it needs (found through vpath)
CLEANING_SRC := PlotHelp.cpp PCA.cpp EventInfo.cpp EventInfoDict.cpp
OBJ := PlotCleanedPixelTimingGif.o $(CLEANING_SRC:%.cpp=%.o)
vpath %.cpp $(CLEANING_DIR)
CLEANING_HDR := $(wildcard $(CLEANING_DIR)/*.h) $(shell find $(CLEANING_DIR)/SaturatedPixelPE -name '*.h')

# ROOT looks for the EventInfo dictionary's .pcm next to the executable
PCM := EventInfoDict_rdict.pcm


CP  := cp

#Recipe

.PHONY: all clean
all: $(EXE) $(PCM)

$(EXE): $(OBJ) | $(BIN_DIR)
	$(LD) $(OBJ) $(CXXFLAGS) $(LIBS) $(LDFLAGS) $(OutPutOpt) $@ -D__STDC_LIMIT_MACROS -D__STDC_CONSTANT_MACROS -lExACT
	@echo "$@ Compilation done"

%.o: %.cpp $(CLEANING_HDR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

PlotCleanedPixelTimingGif.o: PlotCleanedPixelTimingGif.h

$(PCM): $(CLEANING_DIR)/EventInfoDict_rdict.pcm
	$(CP) $< $@

clean:

	@echo "Cleaning up..."
	rm -f $(BIN_DIR)/*.o $(EXE) $(PCM)
	@echo "Clean complete."

.SUFFIXES: .o
