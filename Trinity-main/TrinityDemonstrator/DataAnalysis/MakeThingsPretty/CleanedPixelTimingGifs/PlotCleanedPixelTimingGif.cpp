#include "PlotCleanedPixelTimingGif.h"

std::vector<std::vector<std::string>> splitCSVLines(const std::vector<std::string>& lines) {
    std::vector<std::vector<std::string>> result;

    for (const auto& line : lines) {
        std::vector<std::string> row;
        std::stringstream ss(line);
        std::string item;

        while (std::getline(ss, item, ',')) {
            row.push_back(item);
        }

        result.push_back(row);
    }

    return result;
}

// First 8-digit run starting with "20" in the text. On a merged data path that is the night folder,
// which is also the night the flasher calibration is named after.
int extractYYYYMMDD(const std::string& text){
    for (size_t pos = 0; pos + 8 <= text.size(); pos++){
        if (text.compare(pos, 2, "20") != 0) continue;

        bool allDigits = true;
        for (size_t digit = pos; digit < pos + 8; digit++){
            if (!std::isdigit(static_cast<unsigned char>(text[digit]))){
                allDigits = false;
                break;
            }
        }

        if (allDigits){
            return std::atoi(text.substr(pos, 8).c_str());
        }
    }

    return 0;
}

// Test entries carry no event identifier, so each one is matched to its Sim (truth) entry from the
// layout of the file, the same rule TimeWalkCleaning uses:
//   - Test holds only the showers that triggered: Test entry k is the k-th triggered Sim entry.
//   - Test holds every thrown shower: the two trees are parallel, Test entry k is Sim entry k.
// Returns an empty vector when neither layout fits.
std::vector<Long64_t> MatchTestToSimEntries(TTree* testTree, TTree* simTree, SEvent* simEvent){
    std::vector<Long64_t> triggeredSimEntries;
    for (Long64_t simEntry = 0; simEntry < simTree->GetEntries(); simEntry++){
        simTree->GetEntry(simEntry);
        if (simEvent->GetTriggered()) triggeredSimEntries.push_back(simEntry);
    }

    const Long64_t nTest = testTree->GetEntries();
    std::vector<Long64_t> simEntryForTestEntry;
    if ((Long64_t)triggeredSimEntries.size() == nTest){
        simEntryForTestEntry = triggeredSimEntries;
    } else if (simTree->GetEntries() == nTest){
        for (Long64_t testEntry = 0; testEntry < nTest; testEntry++) simEntryForTestEntry.push_back(testEntry);
    } else {
        cout << "WARNING: Test entries match neither Sim layout; the gif gets no run name or sim event number" << endl;
    }
    return simEntryForTestEntry;
}


// ExACT (CEvent::LoadFlasherCalibration) segfaults when the flasher file or its CamFlasher44 histogram is
// missing, so look first. On those nights the cleaning stops too, so there is no cleaned image to show.
bool FlasherCalibrationUsable(const std::string& flasherName)
{
    const std::string flasherPath = CalibrationFactorDir + flasherName + "_FlasherCalibration_Factor.root";
    TFile flasherFile(flasherPath.c_str(), "READ");
    if (flasherFile.IsZombie()) {
        cerr << "Error: could not open flasher calibration " << flasherPath << endl;
        return false;
    }
    if (!flasherFile.Get("CamFlasher44")) {
        cerr << "Error: " << flasherPath << " has no CamFlasher44 histogram"
             << (flasherFile.Get("CamFlasher") ? " (only the old CamFlasher)" : "")
             << ". TimeWalkCleaning stops on this night (ExACT asks for CamFlasher44), so no gif is made." << endl;
        return false;
    }
    return true;
}


// The measurement steps of TimeWalkCleaning's event loop (EventCleaning.cpp, "Pass 1" to the time walk), in the
// same order and with the cleaning's own functions, for Test entry testEntry of the open tree. Needs the cleaning's
// globals set: tree, ev, cev (date set), sipmInfo for data, whatData.
bool MeasureCleanedEvent(Long64_t testEntry, int night, CleanedEvent& event)
{
    tree->GetEntry(testEntry);
    const std::vector<Int_t> triggeredMUSICs = ev->GetROIMusicID();
    const int peakSearchStart = PeakSearchFirstBin();
    const int peakSearchEnd   = PeakSearchEndBin();

    // Pass 1: every pixel's own peak
    event.traces.assign(MaxNofChannels, std::vector<Int_t>());
    for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++) {
        event.traces[pixelID] = ev->GetSignalValue(pixelID);
        Pulse* pulse = new Pulse(event.traces[pixelID], peakSearchStart, peakSearchEnd, 512, true);
        event.pedestals.push_back(PedestalForPixel(event.traces[pixelID], pulse->GetPedestal()));
        event.peakTimeBin.push_back(pulse->GetTimePeak());
        delete pulse;
    }
    std::vector<float> peakAmplitudes;
    for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++) {
        peakAmplitudes.push_back(AmplitudeAtBin(event.traces[pixelID], event.pedestals[pixelID], event.peakTimeBin[pixelID]));
    }
    cev->SetTriggeredMUSICID(triggeredMUSICs[0]);

    // Saturation moves a railed pixel's peak bin; the rise bin is the walk's time bin
    const std::vector<float> railLevels = GetRailLevels(event.traces, event.pedestals, peakSearchStart, peakSearchEnd);
    event.saturationSpans = FindSaturationSpans(event.traces, railLevels, peakSearchStart, peakSearchEnd);
    ApplySaturationPeakMode(event.peakTimeBin, event.saturationSpans);
    event.riseTimeBin = FindRiseTimeBins(event.traces, event.pedestals, peakAmplitudes, event.peakTimeBin);

    // Triggered pixel and snapshot bin
    if (!FlasherCalibrationUsable(whatData == "sim" ? "all1new" : std::to_string(night))) return false;
    event.calibrationFactors = GetCalibrationFactors();
    const std::vector<float> calibratedPeakAmplitudes = ApplyCalibration(peakAmplitudes, event.calibrationFactors);
    event.triggeredMUSICID = FindTriggeredMUSIC(calibratedPeakAmplitudes, triggeredMUSICs[0]);
    event.triggeredPixelID = util->GetMaximumPixelID(calibratedPeakAmplitudes, event.triggeredMUSICID);
    event.snapshotBin      = event.peakTimeBin[event.triggeredPixelID];

    // Pass 2: the snapshot image (panel 1), saturated pixels as UseSaturatedPixelModel says
    std::vector<float> amplitudes = TakeAmplitudeSnapshot(event.traces, event.pedestals, event.snapshotBin);
    if (UseSaturatedPixelModel) {
        // the default TraceLocation is only for the saturated-pixel list, which the gif does not write
        amplitudes = ReplaceSaturatedAmplitudes(event.traces, event.pedestals, event.calibrationFactors,
                                                event.saturationSpans, amplitudes, TraceLocation());
    }
    StoreCalibratedAmplitudes(amplitudes);
    event.snapshotPE = cev->GetAmplitudeValuesTimeBin();

    // The time walk: panel 3 is the cleaned image
    RunTimeWalk(event.Signals(), event.riseTimeBin, event.triggeredPixelID, event.snapshotPE, PrintWalkDiagnostics);
    event.cleanedPixels = SurvivingPixelsPanel3;
    return true;
}


// ---- What the frames show ----

// Time bins of the frames: from BinsBeforeFirstRise before the earliest cleaned rise bin to BinsAfterLastPeak
// after the latest cleaned peak bin, inside the trace. The triggered pixel is always a cleaned pixel.
BinWindow SweepBins(const CleanedEvent& event)
{
    BinWindow sweep = {event.riseTimeBin[event.triggeredPixelID], event.peakTimeBin[event.triggeredPixelID]};
    for (int pixelID : event.cleanedPixels) {
        sweep.first = std::min(sweep.first, event.riseTimeBin[pixelID]);
        sweep.last  = std::max(sweep.last,  event.peakTimeBin[pixelID]);
    }
    sweep.first = std::max(0, sweep.first - BinsBeforeFirstRise);
    sweep.last  = std::min((int)event.traces[event.triggeredPixelID].size() - 1, sweep.last + BinsAfterLastPeak);
    return sweep;
}

// Top of the left colour scale: the brightest cleaned pixel in any swept bin, so a colour means the same PE on
// every frame. The sweep holds every cleaned pixel's peak bin, so this covers the cleaned image frame too.
float LargestCleanedPE(const CleanedEvent& event, const BinWindow& sweep)
{
    const PixelSignals signals = event.Signals();
    float largestPE = 1.0;
    for (int pixelID : event.cleanedPixels) {
        for (int bin = sweep.first; bin <= sweep.last; bin++) {
            const float pe = signals.PEAtBin(pixelID, bin);
            if (std::isfinite(pe)) largestPE = std::max(largestPE, pe);
        }
    }
    return largestPE;
}

// Cleaned pixels whose own peak bin is bin
std::vector<int> PixelsPeakingAt(const CleanedEvent& event, int bin)
{
    std::vector<int> peaking;
    for (int pixelID : event.cleanedPixels) {
        if (event.peakTimeBin[pixelID] == bin) peaking.push_back(pixelID);
    }
    return peaking;
}

// "time bin 236 (triggered pixel's peak +3 bins = +30 ns)", sims also with the CARE sample number.
// snapshotBin is the triggered pixel's peak bin.
std::string TimeBinText(int bin, int snapshotBin)
{
    std::string text = Form("time bin %d   (triggered pixel's peak %+d bins = %+.0f ns)", bin, bin - snapshotBin,
                            (bin - snapshotBin) * NanosecondsPerTimeBin);
    if (whatData == "sim") text += Form("   CARE sample %d", bin - SimCareTraceStart);
    return text;
}

// One line per cleaned pixel: where its pulse is and how bright, and a check that the right camera (own peak bin)
// and the left camera (PE per bin) agree: an unsaturated pixel's brightest swept bin is its peak bin, unless its
// pulse is brightest outside the cleaning's peak search window.
void PrintCleanedPixelTimeline(const CleanedEvent& event, const BinWindow& sweep)
{
    const PixelSignals signals = event.Signals();
    cout << "Cleaned pixels (" << event.cleanedPixels.size() << "), frames run over bins " << sweep.first << "-" << sweep.last
         << ", snapshot bin " << event.snapshotBin << ", triggered pixel " << event.triggeredPixelID << ":" << endl;
    std::vector<int> brightestElsewhere;
    for (int pixelID : event.cleanedPixels) {
        int brightestBin = sweep.first;
        for (int bin = sweep.first; bin <= sweep.last; bin++) {
            if (signals.PEAtBin(pixelID, bin) > signals.PEAtBin(pixelID, brightestBin)) brightestBin = bin;
        }
        const IUtilities::SatSpan& span = event.saturationSpans[pixelID];
        cout << "  pixel " << std::setw(3) << pixelID << "  rise " << event.riseTimeBin[pixelID]
             << "  peak " << event.peakTimeBin[pixelID] << " (" << Form("%.1f", signals.PeakPE(pixelID)) << " PE)"
             << "  snapshot " << Form("%.1f", event.snapshotPE[pixelID]) << " PE"
             << "  brightest frame bin " << brightestBin;
        if (span.count > 0) cout << "  saturated " << span.first << "-" << span.last;
        cout << endl;
        if (span.count == 0 && brightestBin != event.peakTimeBin[pixelID]) brightestElsewhere.push_back(pixelID);
    }
    cout << "  Check: unsaturated cleaned pixels whose brightest frame is not their peak bin:";
    if (brightestElsewhere.empty()) cout << " none";
    for (int pixelID : brightestElsewhere) cout << " " << pixelID;
    cout << endl;
}


// ---- Drawing ----

// Left camera: every cleaned pixel holds its PE (NoSignalFillPE when it has none, so it is still painted), every
// other pixel 0, which COLZ leaves white like the cleaning's panel 3.
void FillCleanedCamera(TH2F* camera, const CleanedEvent& event, const std::vector<float>& pePerPixel)
{
    camera->Reset();
    for (int pixelID : event.cleanedPixels) {
        int nx, ny;
        CameraBin(pixelID, &nx, &ny);
        const float pe = pePerPixel[pixelID];
        camera->SetBinContent(nx + 1, ny + 1, (std::isfinite(pe) && pe > NoSignalFillPE) ? pe : NoSignalFillPE);
    }
}

// Outline inside one pixel, inset camera bins in from its edges: a black line under the coloured one, so it
// reads on any palette colour.
void DrawPixelOutline(int pixelID, Color_t color, int lineWidth, double inset)
{
    int nx, ny;
    CameraBin(pixelID, &nx, &ny);
    const double x1 = nx - 0.5 + inset, x2 = nx + 0.5 - inset;
    const double y1 = ny - 0.5 + inset, y2 = ny + 0.5 - inset;

    TBox outline; // DrawBox draws a copy that the pad's next Clear deletes
    outline.SetFillStyle(0);
    if (color != kBlack) {
        outline.SetLineColor(kBlack);
        outline.SetLineWidth(lineWidth + 2);
        outline.DrawBox(x1, y1, x2, y2);
    }
    outline.SetLineColor(color);
    outline.SetLineWidth(lineWidth);
    outline.DrawBox(x1, y1, x2, y2);
}

// Each cleaned pixel's PE on it: white on the dark end of kBird, black on the bright end
void DrawPENumbers(const CleanedEvent& event, const std::vector<float>& pePerPixel, float maxPE)
{
    TLatex number;
    number.SetTextAlign(22);
    number.SetTextSize(0.022);
    for (int pixelID : event.cleanedPixels) {
        int nx, ny;
        CameraBin(pixelID, &nx, &ny);
        const float pe = std::isfinite(pePerPixel[pixelID]) ? pePerPixel[pixelID] : 0;
        number.SetTextColor(pe > 0.55 * maxPE ? kBlack : kWhite);
        number.DrawLatex(nx, ny, Form("%.0f", pe));
    }
}

// Left pad: the cleaned pixels' PE on the fixed colour scale, MUSIC boundaries and horizon like the cleaning's
// panel 3, the triggered pixel (black) and the pixels peaking in this bin (white) outlined, a dot in the corner
// of each saturated pixel.
void DrawPEPad(TH2F* camera, const CleanedEvent& event, const std::vector<float>& pePerPixel, float maxPE,
               const std::vector<int>& peakingNow)
{
    FillCleanedCamera(camera, event, pePerPixel);
    camera->Draw("colz");
    plottools->DrawMUSICBoundaries();
    DrawEventHorizon(camera, kBlack);

    DrawPixelOutline(event.triggeredPixelID, kBlack, TriggeredOutlineWidth, TriggeredOutlineInset);
    for (int pixelID : peakingNow) DrawPixelOutline(pixelID, PeakingNowColor, PeakingNowOutlineWidth, PeakingNowOutlineInset);
    if (ShowPENumbers) DrawPENumbers(event, pePerPixel, maxPE);

    TMarker saturatedDot;
    saturatedDot.SetMarkerStyle(kFullCircle);
    saturatedDot.SetMarkerSize(0.6);
    saturatedDot.SetMarkerColor(kBlack);
    for (int pixelID : event.cleanedPixels) {
        if (event.saturationSpans[pixelID].count == 0) continue;
        int nx, ny;
        CameraBin(pixelID, &nx, &ny);
        saturatedDot.DrawMarker(nx + 0.3, ny + 0.3);
    }
}

// A white bar (on a black one) across the right camera's colour bar at the time bin shown, so the frame's time
// can be read off the same scale as the squares.
void MarkTimeBinOnColourBar(TH2F* peakTimeMap, int bin)
{
    gPad->Update(); // paints the map, which makes its colour bar
    TPaletteAxis* palette = (TPaletteAxis*)peakTimeMap->GetListOfFunctions()->FindObject("palette");
    const double lowest = peakTimeMap->GetMinimum(), highest = peakTimeMap->GetMaximum();
    if (!palette || bin < lowest || bin > highest) return;

    auto userX = [](double ndc) { return gPad->GetX1() + ndc * (gPad->GetX2() - gPad->GetX1()); };
    auto userY = [](double ndc) { return gPad->GetY1() + ndc * (gPad->GetY2() - gPad->GetY1()); };
    const double barWidth = palette->GetX2NDC() - palette->GetX1NDC();
    const double y = userY(palette->GetY1NDC() + (bin - lowest) / (highest - lowest) * (palette->GetY2NDC() - palette->GetY1NDC()));
    const double x1 = userX(palette->GetX1NDC() - 0.3 * barWidth), x2 = userX(palette->GetX2NDC() + 0.3 * barWidth);

    TLine mark; // DrawLine draws a copy that the pad's next Clear deletes
    mark.SetLineColor(kBlack);
    mark.SetLineWidth(7);
    mark.DrawLine(x1, y, x2, y);
    mark.SetLineColor(kWhite);
    mark.SetLineWidth(3);
    mark.DrawLine(x1, y, x2, y);
}

// Right pad: the cleaning's peak time map of the cleaned pixels (PeakTime<EV>: numbers, green-to-purple colours,
// triggered pixel outlined in black, time gradient arrow), plus the pixels peaking in this bin outlined in white
// and the bin marked on the colour bar.
void DrawPeakTimePad(TH2F* peakTimeMap, const CleanedEvent& event, const TimeGradientFit& gradient,
                     const std::vector<int>& peakingNow, int shownBin)
{
    peakTimeMap->Draw("colz text");
    AttachTimingPalette(peakTimeMap->GetContour());
    DrawEventHorizon(peakTimeMap, kBlack);
    DrawPixelOutline(event.triggeredPixelID, kBlack, TriggeredOutlineWidth, TriggeredOutlineInset);
    for (int pixelID : peakingNow) DrawPixelOutline(pixelID, PeakingNowColor, PeakingNowOutlineWidth, PeakingNowOutlineInset);
    DrawTimeGradientArrow(gradient);
    if (shownBin >= 0) MarkTimeBinOnColourBar(peakTimeMap, shownBin);
}

TPad* headerPad = 0;
TPad* leftPad = 0;
TPad* rightPad = 0;
TPad* legendPad = 0;

// The lines above and below the two cameras
void DrawFrameText(const EventLabel& label, const std::string& timeLine, const std::string& leftTitle,
                   const std::string& rightTitle, const std::string& settingsLine, float maxPE)
{
    headerPad->cd();
    TLatex line;
    line.SetNDC();
    line.SetTextAlign(22);
    line.SetTextSize(0.14);
    line.DrawLatex(0.5, 0.85, label.text.c_str());
    line.SetTextFont(62);
    line.SetTextSize(0.21);
    line.DrawLatex(0.5, 0.60, timeLine.c_str());
    line.SetTextFont(42);
    line.SetTextSize(0.13);
    line.DrawLatex(0.5, 0.37, settingsLine.c_str());
    line.SetTextSize(0.16);
    line.DrawLatex(0.25, 0.11, leftTitle.c_str());
    line.DrawLatex(0.75, 0.11, rightTitle.c_str());

    // legend: the pad spans the canvas width but is short, so a square sample is narrower than it is tall in
    // pad units, by the pad's aspect ratio
    legendPad->cd();
    const double sampleHalfHeight = 0.13;
    const double sampleHalfWidth  = sampleHalfHeight * legendPad->GetWh() * legendPad->GetHNDC()
                                  / (legendPad->GetWw() * legendPad->GetWNDC());
    auto drawSample = [&](double x, double y, Color_t color, int lineWidth) {
        TBox sample;
        sample.SetFillStyle(0);
        if (color != kBlack) {
            sample.SetLineColor(kBlack);
            sample.SetLineWidth(lineWidth + 2);
            sample.DrawBox(x - sampleHalfWidth, y - sampleHalfHeight, x + sampleHalfWidth, y + sampleHalfHeight);
        }
        sample.SetLineColor(color);
        sample.SetLineWidth(lineWidth);
        sample.DrawBox(x - sampleHalfWidth, y - sampleHalfHeight, x + sampleHalfWidth, y + sampleHalfHeight);
    };
    line.SetTextAlign(12);
    line.SetTextSize(0.27);
    const double firstLineY = 0.70, secondLineY = 0.25;
    drawSample(0.02, firstLineY, PeakingNowColor, PeakingNowOutlineWidth);
    line.DrawLatex(0.03, firstLineY, "pixel peaks in this time bin (the white bar on the time colour bar marks the bin)");
    drawSample(0.45, firstLineY, kBlack, TriggeredOutlineWidth);
    line.DrawLatex(0.46, firstLineY, "triggered pixel");
    TMarker saturatedDot;
    saturatedDot.SetMarkerStyle(kFullCircle);
    saturatedDot.SetMarkerSize(0.6);
    saturatedDot.DrawMarker(0.56, firstLineY);
    line.DrawLatex(0.567, firstLineY, "saturated pixel (shows its saturation level, as in the cleaning PDF)");
    line.DrawLatex(0.012, secondLineY, Form("White squares are not in the cleaned image. The PE colour scale is fixed at 0-%.0f PE"
                                            " for the whole gif, so a pixel goes dark as its pulse falls.", maxPE));
}

void MakeCleanedPixelTimingGif(const CleanedEvent& event, const EventLabel& label, const std::string& gifPath)
{
    const PixelSignals signals = event.Signals();
    const BinWindow sweep = SweepBins(event);
    const float maxPE = LargestCleanedPE(event, sweep);
    if (PrintPixelTimeline) PrintCleanedPixelTimeline(event, sweep);

    // Left camera: same axes and titles as the cleaning's panels, colour scale fixed for the whole gif
    TH2F peCamera("cleanedPE", "", 16, -0.5, 15.5, 16, -0.5, 15.5);
    peCamera.SetDirectory(0);
    peCamera.SetStats(0);
    peCamera.SetXTitle("Pixel Bin along x axis of Camera");
    peCamera.SetYTitle(CameraYAxisTitle());
    peCamera.SetZTitle("PE in this time bin");
    peCamera.SetMinimum(0);
    peCamera.SetMaximum(maxPE);

    // Right camera: the cleaning's own peak time map of the cleaned pixels
    const TimeSpan peakSpan = TimingMapSpan(event.peakTimeBin, event.cleanedPixels, "Cleaned-pixel peak time map");
    TH2F* peakTimeMap = FillPeakTimeMap(cev, label.fileTitle, event.peakTimeBin, event.triggeredPixelID,
                                        event.cleanedPixels, peakSpan, "cleanedPeakTime", "Cleaned pixels");
    peakTimeMap->SetTitle("");
    peakTimeMap->SetMarkerSize(1.0);   // TEXT numbers at 0.02 x this; smaller than the cleaning's 1.3 so outlines miss them
    peakTimeMap->SetMarkerColor(kWhite);
    const TimeGradientFit gradient = FitTimeGradient(TimedPixels(event.cleanedPixels, signals));

    for (TH2F* camera : {&peCamera, peakTimeMap}) {
        camera->GetXaxis()->SetTickLength(0.01);
        camera->GetYaxis()->SetTickLength(0.01);
        camera->GetXaxis()->SetTitleSize(0.04);
        camera->GetYaxis()->SetTitleSize(0.04);
        camera->GetZaxis()->SetTitleSize(0.04);
        camera->GetXaxis()->SetLabelSize(0.035);
        camera->GetYaxis()->SetLabelSize(0.035);
        camera->GetZaxis()->SetLabelSize(0.035);
        camera->GetXaxis()->SetTitleOffset(1.1);
        camera->GetYaxis()->SetTitleOffset(1.25);
        camera->GetZaxis()->SetTitleOffset(1.35);
    }
    // left pad paints first, so it sets its own palette; the right pad's map switches to the timing palette and back
    TExec birdPalette("birdPalette", "gStyle->SetPalette(kBird);");

    std::vector<int> saturatedCleaned;
    for (int pixelID : event.cleanedPixels) {
        if (event.saturationSpans[pixelID].count > 0) saturatedCleaned.push_back(pixelID);
    }
    const std::string settingsLine = Form("Time walk %d PE then %d PE, window #pm%d bins, %d%% rise bins; %zu cleaned pixels,"
                                          " peak bins %d-%d; saturated pixels: %zu cleaned (%s)",
                                          SeedThresholdPE, ExtensionThresholdPE, TimeWalkWindowHalfWidth, RiseFractionPercent,
                                          event.cleanedPixels.size(), peakSpan.first, peakSpan.last, saturatedCleaned.size(),
                                          SaturatedPixelModelName().c_str());
    const std::string rightTitle = "Own peak time bin of each cleaned pixel";

    // Frame 0 is the cleaned image (bin -1 in the list), then one frame per time bin
    std::vector<int> frameBins = {-1};
    for (int bin = sweep.first; bin <= sweep.last; bin++) frameBins.push_back(bin);
    const int totalDelayCs = CleanedImageFrameDelay + (int)(frameBins.size() - 2) * TimeBinFrameDelay + LastFrameDelay;
    cout << "Gif: " << frameBins.size() << " frames (cleaned image + bins " << sweep.first << "-" << sweep.last << "), "
         << Form("%.1f", totalDelayCs / 100.0) << " s, PE colour scale 0-" << Form("%.1f", maxPE) << " PE" << endl;

    gSystem->Unlink(gifPath.c_str()); // a rerun would otherwise add its frames to the old gif
    for (std::size_t f = 0; f < frameBins.size(); f++) {
        // The cleaned image frame has no one time bin: every pixel is shown at its own peak, like panel 3 of the
        // cleaning PDF (DrawPeakAmplitudeDisplay, PixelSignals::PeakPE), so nothing is outlined or marked as "now".
        const bool cleanedImageFrame = (frameBins[f] < 0);
        const int bin = frameBins[f];

        std::vector<float> pePerPixel(MaxNofChannels, 0.0);
        std::string leftTitle, timeLine;
        if (cleanedImageFrame) {
            for (int pixelID : event.cleanedPixels) pePerPixel[pixelID] = signals.PeakPE(pixelID);
            leftTitle = "Cleaned image (panel 3): PE at each pixel's own peak time bin";
            timeLine = Form("Cleaned image: each pixel at its own peak time bin (bins %d-%d)", peakSpan.first, peakSpan.last);
        } else {
            for (int pixelID : event.cleanedPixels) pePerPixel[pixelID] = signals.PEAtBin(pixelID, bin);
            leftTitle = Form("PE of the cleaned pixels at time bin %d", bin);
            timeLine = TimeBinText(bin, event.snapshotBin);
        }
        const std::vector<int> peakingNow = cleanedImageFrame ? std::vector<int>() : PixelsPeakingAt(event, bin);
        peCamera.SetZTitle(cleanedImageFrame ? "PE at the pixel's own peak" : "PE in this time bin");

        if (PrintPixelTimeline) {
            float summedPE = 0;
            for (int pixelID : event.cleanedPixels) summedPE += std::isfinite(pePerPixel[pixelID]) ? pePerPixel[pixelID] : 0;
            cout << "  frame " << std::setw(2) << f;
            if (cleanedImageFrame) cout << "  cleaned image, own peaks";
            else                   cout << "  time bin " << bin;
            cout << ": cleaned pixels sum " << Form("%7.1f", summedPE) << " PE, peaking now:";
            if (peakingNow.empty()) cout << " none";
            for (int pixelID : peakingNow) cout << " " << pixelID;
            cout << endl;
        }

        leftPad->cd();
        leftPad->Clear();
        birdPalette.Draw();
        DrawPEPad(&peCamera, event, pePerPixel, maxPE, peakingNow);
        rightPad->cd();
        rightPad->Clear();
        DrawPeakTimePad(peakTimeMap, event, gradient, peakingNow, bin);
        headerPad->Clear();
        legendPad->Clear();
        DrawFrameText(label, timeLine, leftTitle, rightTitle, settingsLine, maxPE);

        // "gif+N" adds a frame shown for N cs
        const bool lastFrame = (f == frameBins.size() - 1);
        const int delayCs = cleanedImageFrame ? CleanedImageFrameDelay : (lastFrame ? LastFrameDelay : TimeBinFrameDelay);
        gifCanvas->Modified();
        gifCanvas->Update();
        gifCanvas->Print(Form("%s+%d", gifPath.c_str(), delayCs));
    }
    // "gif++" adds one more copy of the last frame and makes the gif loop for ever. ROOT 6.30 reads "gif++N" as
    // both the frame's delay and the number of loops (gif++150 stops after 150), and gives "gif++" a 0 cs delay,
    // so the last frame's real delay is set on the print above and this copy only adds the loop.
    gifCanvas->Print(Form("%s++", gifPath.c_str()));
    // both cameras go out of scope here, so take them off the pads first
    for (TPad* pad : {headerPad, leftPad, rightPad, legendPad}) pad->Clear();
    delete peakTimeMap;
    cout << "Wrote " << gifPath << endl;
}


// Reads one event of one file, measures it and runs the walk the way TimeWalkCleaning does, and makes the gif.
void MakeGifForRequest(const GifRequest& request)
{
    cout << "file path: " << request.filePath << endl;
    TFile* inputFile = TFile::Open(request.filePath.c_str());
    if (!inputFile || inputFile->IsZombie()) {
        cerr << "Error opening file: " << request.filePath << endl;
        return;
    }
    tree = (TTree*)inputFile->Get("Test");
    if (!tree || request.testEntry < 0 || request.testEntry >= tree->GetEntries()) {
        cerr << "Error: event " << request.testEntry << " is not in the Test tree"
             << (tree ? Form(" (%lld entries)", tree->GetEntries()) : " (no Test tree)") << endl;
        inputFile->Close();
        return;
    }

    // The cleaning's globals for this file: data type, event branch, SiPM gains for data
    TTree* simTree = (TTree*)inputFile->Get("Sim");
    whatData = simTree ? "sim" : "Data";
    cout << "Data type: " << (simTree ? "simulation (Sim tree found)" : "demonstrator data (no Sim tree)")
         << ", peak search window " << PeakSearchFirstBin() << "-" << PeakSearchEndBin() - 1 << endl;
    ev = new IEvent();
    SetBranches(ev);
    if (!simTree) {
        sipmInfo = new ISiPM();
        tree->SetBranchAddress("SiPM", &sipmInfo);
    }

    // Event label and horizon, as the cleaning sets them
    EventLabel label;
    double tiltDeg = 0.0;
    std::string tiltSource = "SEvent";
    if (simTree) {
        SEvent* simEvent = new SEvent();
        simTree->SetBranchAddress("GrOptics", &simEvent);
        const std::vector<Long64_t> simEntryForTestEntry = MatchTestToSimEntries(tree, simTree, simEvent);
        label.fileTitle = "noSimTruth";
        if (request.testEntry < (Long64_t)simEntryForTestEntry.size()) {
            simTree->GetEntry(simEntryForTestEntry[request.testEntry]);
            label.fileTitle   = simEvent->GetSumRun();
            label.eventNumber = simEvent->GetSimEventNumber();
            label.night       = simEvent->GetDate();
            tiltDeg           = simEvent->GetTilt();
        }
        if (tiltDeg == 0.0) {
            tiltDeg = TiltFromPath(request.filePath);
            tiltSource = "Tilt_ folder name";
        }
        label.text = Form("Run %s   E# %d (Test entry %lld)   tilt %.1f deg", label.fileTitle.c_str(), label.eventNumber,
                          request.testEntry, tiltDeg);
        simTree->ResetBranchAddresses();
        delete simEvent;
    } else {
        // the same N# / F# / E# the cleaning PDF titles carry
        const std::string fileName = request.filePath.substr(request.filePath.find_last_of('/') + 1);
        label.night       = extractYYYYMMDD(request.filePath);
        label.fileTitle   = fileName.substr(fileName.find("T") + 1, 5);
        label.eventNumber = (int)request.testEntry;
        label.text = Form("N# %d   F# %s   E# %lld      %s", label.night, label.fileTitle.c_str(), request.testEntry, fileName.c_str());
    }
    cout << label.text << endl;
    cout << "Horizon: " << SetEventHorizon(simTree != nullptr, tiltDeg, tiltSource, label.night) << endl;

    cev = new CEvent();
    cev->SetEventDate(label.night);
    cev->SetFilename(label.fileTitle);
    cev->SetEventNumber(label.eventNumber);

    CleanedEvent event;
    if (MeasureCleanedEvent(request.testEntry, label.night, event)) {
        std::vector<float> ownPeakPE(MaxNofChannels, 0.0);
        for (int pixelID : event.cleanedPixels) ownPeakPE[pixelID] = event.Signals().PeakPE(pixelID);
        cout << "Triggered pixel " << event.triggeredPixelID << " (MUSIC " << event.triggeredMUSICID << "), snapshot bin "
             << event.snapshotBin << ", " << event.cleanedPixels.size() << " cleaned pixels, size "
             << Form("%.2f", SummedPE(event.cleanedPixels, event.snapshotPE)) << " PE at the snapshot bin (EventInfo CleanedSize), "
             << Form("%.2f", SummedPE(event.cleanedPixels, ownPeakPE)) << " PE at each pixel's own peak (the gif's first frame)" << endl;
        cout << "(The cleaning's cuts are not rerun here: the gif shows the walk's panel-3 pixels whether or not the"
                " event is kept. Kept events are flag 5 in the cleaning's EventInfo.)" << endl;
        const std::string gifPath = Form("%s%s_E%lld_tw_%d_rf_%d_sm_%d.gif", gifDir.c_str(), request.output.c_str(),
                                         request.testEntry, TimeWalkWindowHalfWidth, RiseFractionPercent, UseSaturatedPixelModel);
        MakeCleanedPixelTimingGif(event, label, gifPath);
    }

    tree->ResetBranchAddresses();
    inputFile->Close();
    delete inputFile;
    tree = 0;
    delete ev;
    ev = 0;
    delete sipmInfo;
    sipmInfo = 0;
    delete cev;
    cev = 0;
}


int main(int argc, char **argv){
    if(argc < 3){
        cout << "Too few arguments; please include the gif list file and mount flag" << endl;
        cout << "  ./MakeCleanedPixelTimingGif /DataAnalysis/MakeThingsPretty/CleanedPixelTimingGifs/CleanedPixelTimingGifs.txt /cedar/" << endl;
        return 1;
    }

    std::string ListPath = argv[1];
    std::string mount = argv[2];
    if (mount == "y"){
        mnt = "/mnt/";
    } else if (mount != "n"){
        mnt = mount;
    }
    gifDir               = Form("%sDataAnalysis/MakeThingsPretty/CleanedPixelTimingGifs/Gifs/", mnt.c_str());
    CalibrationFactorDir = Form("%sDataAnalysis/flasher_calibration/Output/", mnt.c_str());
    neighborDir          = Form("%sDataAnalysis/event_cleaning/TimeWalkCleaning/neighbors/", mnt.c_str());
    saturatedModelDir    = Form("%sDataAnalysis/event_cleaning/TimeWalkCleaning/SaturatedPixelPE/", mnt.c_str());
    gSystem->mkdir(gifDir.c_str(), true);
    cout << "Gifs go to: " << gifDir << endl;

    // RISE_FRACTION, TIME_WINDOW and SATURATED_MODEL work as they do for the cleaning's run_script.sh
    if (!ReadRunSettingsFromEnvironment()) return 1;
    PrintTimeWalkSettings();
    kTemplatePath = saturatedModelDir + "TrinityDemonstrator_AGET_pulse_2025-12.txt";
    if (UseSaturatedPixelModel && ModelTemplate() == nullptr) {
        cout << "Saturated pixel model: cannot load the pulse template " << kTemplatePath << ", stopping" << endl;
        return 1;
    }

    util = new IUtilities();
    plottools = new IPlotTools();

    std::vector<std::string> listLines = util->readFileToVectorString(Form("%s%s", mnt.c_str(), ListPath.c_str()));
    if (listLines.size() < 2){
        cout << "The gif list needs a header line and at least one row: " << mnt << ListPath << endl;
        return 1;
    }
    auto rows = splitCSVLines(listLines);

    gErrorIgnoreLevel = kWarning; // ROOT prints an Info line for every gif frame otherwise
    gStyle->SetPalette(kBird);
    gifCanvas = new TCanvas("CleanedPixelTiming", "Cleaned pixel timing", 1400, 820);
    headerPad = new TPad("headerPad", "", 0.0, 0.85, 1.0, 1.0);
    leftPad   = new TPad("leftPad",   "", 0.0, 0.08, 0.5, 0.85);
    rightPad  = new TPad("rightPad",  "", 0.5, 0.08, 1.0, 0.85);
    legendPad = new TPad("legendPad", "", 0.0, 0.0,  1.0, 0.08);
    for (TPad* pad : {headerPad, leftPad, rightPad, legendPad}) {
        gifCanvas->cd();
        pad->Draw();
    }
    for (TPad* pad : {leftPad, rightPad}) {
        pad->SetLeftMargin(0.13);
        pad->SetRightMargin(0.19);
        pad->SetTopMargin(0.03);
        pad->SetBottomMargin(0.11);
    }

    for (int i = 1; i < (int)rows.size(); i++){ // row 0 is the header
        if (rows[i].size() < 3){
            if (!listLines[i].empty()) cerr << "Error: row needs Output,File,Event: " << listLines[i] << endl;
            continue;
        }
        GifRequest request;
        request.output    = rows[i][0];
        request.filePath  = rows[i][1];
        request.testEntry = std::atoll(rows[i][2].c_str());

        cout << "======== " << request.output << " ========" << endl;
        MakeGifForRequest(request);
    }

    cout << "Completed!" << endl;
}
