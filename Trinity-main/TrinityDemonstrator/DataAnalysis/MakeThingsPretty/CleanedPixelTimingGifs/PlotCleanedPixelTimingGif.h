// TimeWalkCleaning's own code: its settings, its measurement rules (pedestal, peak, saturation, rise bin,
// calibration, triggered pixel, snapshot) and its time walk. Included rather than copied, so the cleaned
// pixels in the gif are always the ones the cleaning finds with the settings it has now.
// The Makefile adds event_cleaning/TimeWalkCleaning to the include path.
#include "EventCleaning.h"
#include <TPad.h>

// Makes an animated gif of one event's cleaned image in time. The cleaned pixels are the panel-3 pixels of
// TimeWalkCleaning (triggered pixel + 8 PE seed stage + 4 PE extension stage).
//   left:  the PE of every cleaned pixel at the time bin of the frame. The colour scale is the same on every
//          frame, so a pixel brightens as its pulse comes in, peaks, and goes dark again as the pulse falls.
//   right: each cleaned pixel's own peak time bin (the cleaning's PeakTime<EV> map), with the pixels that
//          peak in the frame's time bin outlined and that bin marked on the colour bar.
// The first frame is the cleaned image itself with every pixel at its own peak time bin (panel 3 of the cleaning
// PDF), then the frames step one time bin at a time from just before the earliest cleaned pixel rises to well
// after the latest one peaks.
// Pixels are placed sky up (CameraBin), like every picture the cleaning makes. The raw layout of data and CARE
// sims alike has the sky at the bottom, so CameraBin turns both by 180 deg; no further flip is needed for sims.


// ---- Gif settings ----
// Frame delays in centiseconds (GIF delays are whole cs).
const int CleanedImageFrameDelay = 300; // the first frame: the cleaned image, each pixel at its own peak
const int TimeBinFrameDelay      = 40;  // one time bin
const int LastFrameDelay         = 150; // the last time bin, before the gif loops back to the cleaned image

// Time bins the frames run over: from BinsBeforeFirstRise before the earliest rise bin of the cleaned
// pixels to BinsAfterLastPeak after the latest peak bin, so every pulse is seen coming in and fading out.
const int BinsBeforeFirstRise = 3;
const int BinsAfterLastPeak   = 15;

// Each cleaned pixel's PE printed on it in the left camera.
const bool ShowPENumbers = true;

// A cleaned pixel with no signal at a bin (0 PE) is filled with this instead, so it is painted in the
// darkest colour and the cleaned image keeps its shape. COLZ leaves a bin holding exactly 0 white, like
// the pixels that are not in the cleaned image.
const float NoSignalFillPE = 1e-3;

// Outline of the pixels that peak in the frame's time bin, on both cameras (drawn over a black line so
// it reads on any colour). The triggered pixel has a black outline, as on the cleaning's PeakTime map.
const Color_t PeakingNowColor = kWhite;
const int PeakingNowOutlineWidth = 2;        // plus 2 for the black line under it
const double PeakingNowOutlineInset = 0.08;  // camera bins in from the pixel's edges
const int TriggeredOutlineWidth = 3;
const double TriggeredOutlineInset = 0.02;

// Per-event checks printed to stdout:
//   PrintPixelTimeline: one line per cleaned pixel (rise, peak, PE) and one line per frame
//   PrintWalkDiagnostics: the cleaning's own time-walk printout ("admitted"/"rejected" lines)
const bool PrintPixelTimeline   = true;
const bool PrintWalkDiagnostics = false;

std::string gifDir = "/cedar/DataAnalysis/MakeThingsPretty/CleanedPixelTimingGifs/Gifs/";
TCanvas* gifCanvas = 0;


// One row of the gif list: Output,File,Event
struct GifRequest {
    std::string output;    // gif name prefix, the event number and settings are added to it
    std::string filePath;  // full path to a merged data file or a sim _tdem.root file
    Long64_t testEntry;    // entry in the Test tree (the E# of the cleaning PDF for data)
};

// What the gif says about where the event came from, in the cleaning PDF's terms
struct EventLabel {
    std::string text;       // top line of every frame
    std::string fileTitle;  // F# of the cleaning's titles (data: hh:mm of the file; sims: the run)
    int night = 0;          // data: night folder; sims: SEvent date
    int eventNumber = -1;   // data: Test entry; sims: sim event number
};

// One event measured the way TimeWalkCleaning's event loop measures it, and its cleaned pixels
struct CleanedEvent {
    std::vector<std::vector<Int_t>> traces;
    std::vector<float> pedestals;
    std::vector<float> calibrationFactors;           // ADC -> PE, per pixel
    std::vector<int> peakTimeBin;                    // own peak bin, first railed sample when saturated
    std::vector<int> riseTimeBin;                    // the time bin the walk uses
    std::vector<IUtilities::SatSpan> saturationSpans;
    std::vector<float> snapshotPE;                   // panel 1: every pixel at the snapshot bin, calibrated
    std::vector<int> cleanedPixels;                  // panel 3 (SurvivingPixelsPanel3)
    int triggeredPixelID = -1;
    int triggeredMUSICID = -1;
    int snapshotBin = -1;                            // triggered pixel's peak bin, where the cleaning reads its images

    PixelSignals Signals() const { return {traces, pedestals, calibrationFactors, peakTimeBin}; }
};


// Reading the list and the event
std::vector<std::vector<std::string>> splitCSVLines(const std::vector<std::string>& lines);
int extractYYYYMMDD(const std::string& text);
std::vector<Long64_t> MatchTestToSimEntries(TTree* testTree, TTree* simTree, SEvent* simEvent);
bool FlasherCalibrationUsable(const std::string& flasherName);
bool MeasureCleanedEvent(Long64_t testEntry, int night, CleanedEvent& event);

// What the frames show
BinWindow SweepBins(const CleanedEvent& event);
float LargestCleanedPE(const CleanedEvent& event, const BinWindow& sweep);
std::vector<int> PixelsPeakingAt(const CleanedEvent& event, int bin);
std::string TimeBinText(int bin, int snapshotBin);
void PrintCleanedPixelTimeline(const CleanedEvent& event, const BinWindow& sweep);

// Drawing
void FillCleanedCamera(TH2F* camera, const CleanedEvent& event, const std::vector<float>& pePerPixel);
void DrawPixelOutline(int pixelID, Color_t color, int lineWidth, double inset);
void DrawPENumbers(const CleanedEvent& event, const std::vector<float>& pePerPixel, float maxPE);
void DrawPEPad(TH2F* camera, const CleanedEvent& event, const std::vector<float>& pePerPixel, float maxPE,
               const std::vector<int>& peakingNow);
void MarkTimeBinOnColourBar(TH2F* peakTimeMap, int bin);
void DrawPeakTimePad(TH2F* peakTimeMap, const CleanedEvent& event, const TimeGradientFit& gradient,
                     const std::vector<int>& peakingNow, int shownBin);
void DrawFrameText(const EventLabel& label, const std::string& timeLine, const std::string& leftTitle,
                   const std::string& rightTitle, const std::string& settingsLine, float maxPE);
void MakeCleanedPixelTimingGif(const CleanedEvent& event, const EventLabel& label, const std::string& gifPath);
void MakeGifForRequest(const GifRequest& request);
