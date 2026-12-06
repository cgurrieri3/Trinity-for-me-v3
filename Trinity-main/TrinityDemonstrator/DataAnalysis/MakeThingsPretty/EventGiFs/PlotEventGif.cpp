#include "PlotEventGif.h"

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

// Only simulation files carry the "Sim" (GrOptics / SEvent) truth tree.
bool FileHasSimTree(TFile* f){
    TTree *simTree = (TTree*)f->Get("Sim");
    return simTree != nullptr;
}

// Test entries carry no event identifier, so each one is matched to its Sim (truth) entry from the
// layout of the file, the same rule EventCleaning uses:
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
    cout << "Sim entries: " << simTree->GetEntries()
         << "  triggered: " << triggeredSimEntries.size()
         << "  Test entries: " << nTest << endl;

    std::vector<Long64_t> simEntryForTestEntry;
    if ((Long64_t)triggeredSimEntries.size() == nTest){
        cout << "Sim layout: Test holds triggered showers only -> Test entry k = k-th triggered Sim entry" << endl;
        simEntryForTestEntry = triggeredSimEntries;
    } else if (simTree->GetEntries() == nTest){
        cout << "Sim layout: Test holds every thrown shower -> Test entry k = Sim entry k" << endl;
        for (Long64_t testEntry = 0; testEntry < nTest; testEntry++) simEntryForTestEntry.push_back(testEntry);
    } else {
        cout << "WARNING: Test entries match neither Sim layout; the gifs get no run name or trigger flag" << endl;
    }
    return simEntryForTestEntry;
}

// The Test entries to make gifs of. A number is used as given. "all" means every event that triggered:
// every Test entry for data, and for sims only the entries whose Sim truth is flagged triggered
// (a parallel-layout sim file also holds the showers that never triggered, and their traces are flat).
std::vector<Long64_t> EventsToAnimate(const GifRequest& request, TTree* testTree, TTree* simTree,
                                      SEvent* simEvent, const std::vector<Long64_t>& simEntryForTestEntry){
    std::vector<Long64_t> events;
    if (request.event != "all"){
        events.push_back(std::atoll(request.event.c_str()));
        return events;
    }

    for (Long64_t testEntry = 0; testEntry < testTree->GetEntries(); testEntry++){
        if (simTree && testEntry < (Long64_t)simEntryForTestEntry.size()){
            simTree->GetEntry(simEntryForTestEntry[testEntry]);
            if (!simEvent->GetTriggered()) continue;
        }
        events.push_back(testEntry);
    }
    return events;
}

// The night's flasher calibration. Newer files name the histogram by bias voltage (CamFlasher44),
// 2025 files have a single CamFlasher. Returns nullptr when the night has no usable file.
TH2F* LoadFlasherCalibration(int night){
    std::string flasherPath = Form("%s%d_FlasherCalibration_Factor.root", CalibrationFactorDir.c_str(), night);
    TFile *flasherFile = TFile::Open(flasherPath.c_str());
    if (!flasherFile || flasherFile->IsZombie()){
        cerr << "Error: could not open flasher calibration " << flasherPath << endl;
        return nullptr;
    }

    std::string histName = Form("CamFlasher%d", FlasherBiasVoltage);
    TH2F *flasher = (TH2F*)flasherFile->Get(histName.c_str());
    if (!flasher){
        histName = "CamFlasher";
        flasher = (TH2F*)flasherFile->Get(histName.c_str());
    }
    if (!flasher){
        cerr << "Error: no CamFlasher" << FlasherBiasVoltage << " or CamFlasher histogram in " << flasherPath << endl;
        flasherFile->Close();
        return nullptr;
    }

    flasher->SetDirectory(0);
    flasherFile->Close();
    cout << "Flasher calibration: " << flasherPath << " (" << histName << ")" << endl;
    return flasher;
}

// One factor per pixel that turns ADC into PE: 1 / (flasher factor x SiPM gain), the same as
// CEvent::SetAmplitudeValuesTimeBin. Pixels without a finite factor (NaN flasher nights, zero gain) get 0.
std::vector<float> DataCalibrationFactors(TH2F* flasher, const std::vector<double>& gain){
    std::vector<float> factors(MaxNofChannels, 0.0);
    if ((int)gain.size() < MaxNofChannels){
        cerr << "Error: the SiPM branch has " << gain.size() << " gains, expected " << MaxNofChannels << endl;
        return factors;
    }

    int pixelsWithoutCalibration = 0;
    for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++){
        int nx, ny;
        IPlotTools::FindBin(pixelID, &nx, &ny);
        const double factor = 1.0 / (flasher->GetBinContent(nx + 1, ny + 1) * gain[pixelID]);
        if (!std::isfinite(factor)){
            pixelsWithoutCalibration++;
            continue;
        }
        factors[pixelID] = factor;
    }

    if (pixelsWithoutCalibration > 0){
        cout << "WARNING: " << pixelsWithoutCalibration << " pixels have no finite calibration factor"
             << " (NaN flasher bin or zero gain) and are drawn as 0 PE" << endl;
    }
    return factors;
}

float MeanOfSamples(const std::vector<Int_t>& trace, int firstSample, int nSamples){
    double sum = 0.0;
    for (int sample = firstSample; sample < firstSample + nSamples; sample++){
        sum += trace[sample];
    }
    return sum / nSamples;
}

// Every pixel's PE at one time bin. The pulse goes down from the pedestal, and a sample above the
// pedestal reads as 0, the same convention as EventCleaning's AmplitudeAtBin.
std::vector<float> CameraAtTimeBin(const std::vector<std::vector<Int_t>>& traces, const std::vector<float>& pedestals,
                                   const std::vector<float>& calibrationFactors, int timeBin){
    std::vector<float> pePerPixel(MaxNofChannels, 0.0);
    for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++){
        const float amplitudeADC = pedestals[pixelID] - traces[pixelID][timeBin];
        if (amplitudeADC > 0) pePerPixel[pixelID] = amplitudeADC * calibrationFactors[pixelID];
    }
    return pePerPixel;
}

// Puts every pixel's PE in its camera bin. The unflipped bin is (nx + 1, ny + 1), the layout
// EventCleaning draws, which is sky down and ground up for data and sims (_tdem) alike. Both are
// flipped in both camera axes, as in the CreateCameraImageFromHist stills (makeSkyTopHistogram there),
// which puts the sky on top.
void FillCamera(TH2F* camera, const std::vector<float>& pePerPixel){
    const int nBins = camera->GetNbinsX();
    for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++){
        int nx, ny;
        IPlotTools::FindBin(pixelID, &nx, &ny);
        // the mirror of bin b is nBins + 1 - b
        camera->SetBinContent(nBins - nx, nBins - ny, pePerPixel[pixelID]);
    }
}

// Tilt from the Tilt_<angle> folder in a sim file's path, e.g. .../CARE/Tilt_90.000000/x_tdem.root
// -> 90. Returns 0 when the path has no Tilt_ folder.
double TiltFromPath(const std::string& path){
    std::string::size_type tiltPos = path.find("Tilt_");
    if (tiltPos == std::string::npos) return 0.0;
    return std::atof(path.c_str() + tiltPos + 5); // atof stops at the '/' after the number
}

// Camera y (rows 0-15, frame -0.5 to 15.5) the sim horizon falls on in the drawn, flipped camera
// (sky on top), the same formula as EventCleaning's HorizonRow. The axis looks (90 - tilt) deg above
// the horizon, so the horizon sits that far below the centre.
double HorizonRow(double tiltDeg){
    return kCameraCentre - (90.0 - tiltDeg) / kDegPerPixel;
}

// Sky/ground boundary for data, as drawn in CreateCameraImageFromHist. Sofia's commissioning-paper
// note gives the horizon by camera-row ratios:
// - Oct. 2024 through Sept. 2025: 12 ground rows and 4 sky rows -> line at y=11.5
// - Oct. 2025 onwards:             9 ground rows and 7 sky rows -> line at y=8.5
double DataSkyGroundLineY(int night){
    const int newHorizonRatioDate = 20251001;
    const double yMin = -0.5;
    const double oldGroundSkyBoundary = yMin + 12.0;
    const double newGroundSkyBoundary = yMin + 9.0;
    return (night >= newHorizonRatioDate) ? newGroundSkyBoundary : oldGroundSkyBoundary;
}

// The CreateCameraImageFromHist Sky/Ground line at camera y = skyGroundLineY, for data and sims alike.
// A horizon outside the frame (more than ~2 deg from tilt 90) draws nothing, and a label that would
// fall off the frame is left out.
void DrawSkyGroundLine(double skyGroundLineY){
    const double frameLow = -0.5, frameHigh = 15.5;
    if (skyGroundLineY <= frameLow || skyGroundLineY >= frameHigh) return;

    TLine *l = new TLine(frameLow, skyGroundLineY, frameHigh, skyGroundLineY);
    l->SetLineWidth(6);
    l->SetLineColor(kGray);
    l->Draw();

    const double skyLabelY    = skyGroundLineY + 0.75;
    const double groundLabelY = skyGroundLineY - 0.6;

    if (skyLabelY < frameHigh){
        TText *t1 = new TText(13.1, skyLabelY, "Sky");
        t1->SetTextAlign(22);
        t1->SetTextSize(0.05);
        t1->SetTextColor(kGray);
        t1->Draw();
    }

    if (groundLabelY > frameLow){
        TText *t2 = new TText(13.1, groundLabelY, "Ground");
        t2->SetTextAlign(22);
        t2->SetTextSize(0.05);
        t2->SetTextColor(kGray);
        t2->Draw();
    }
}

// GIF delays are whole centiseconds, and 24 fps is 4.17 cs per frame. Each frame gets the delay that
// keeps the running total on the 24 fps clock (4, 4, 4, 5, 4, ...), so the gif plays at 24 fps on average.
int FrameDelayCentiseconds(int frame){
    const int frameStart = TMath::Nint(100.0 * frame / FramesPerSecond);
    const int frameEnd   = TMath::Nint(100.0 * (frame + 1) / FramesPerSecond);
    return frameEnd - frameStart;
}

// <Output>_<input file name without .root>_E<event>.gif, so a gif names its list row, its file and its event.
std::string GifFileName(const std::string& output, const std::string& filePath, Long64_t testEntry){
    std::string fileStem = filePath.substr(filePath.find_last_of('/') + 1);
    const std::string rootExtension = ".root";
    if (fileStem.size() > rootExtension.size() &&
        fileStem.compare(fileStem.size() - rootExtension.size(), rootExtension.size(), rootExtension) == 0){
        fileStem.erase(fileStem.size() - rootExtension.size());
    }
    return Form("%s_%s_E%lld.gif", output.c_str(), fileStem.c_str(), testEntry);
}

// Sim truth, the same four numbers EventCleaning writes in the middle of its 2x2 event display
// (ClusterCleaning/EventCleaning.cpp, simInfo), with the same formulas and wording.
void SimTruthLines(SEvent* simEvent, GifLabels& labels){
    // the telescope position is stored relative to the emergence point, so its length is the distance to it
    const double emergenceDistance = util->GetEmergenceDistance(simEvent->GetTelescope_Xpos(),
                                                                simEvent->GetTelescope_Ypos(),
                                                                simEvent->GetTelescope_Zpos());
    // elevation above the local horizon, 90 deg minus the polar angle (radians)
    const double emergenceAngle = util->GetEmergenceAngle(simEvent->GetPolarAngle());
    // the shower start (= tau decay point) is in the same emergence-point frame as the telescope
    const double decayDx = simEvent->GetTelescope_Xpos() - simEvent->GetShowerStartX();
    const double decayDy = simEvent->GetTelescope_Ypos() - simEvent->GetShowerStartY();
    const double decayDz = simEvent->GetTelescope_Zpos() - simEvent->GetShowerStartZ();
    const double decayDistance = std::sqrt(decayDx*decayDx + decayDy*decayDy + decayDz*decayDz);

    labels.infoLine1 = Form("Neutrino Energy: %.3g GeV   Emergence Angle: %.3g deg",
                            simEvent->GetNeutrinoEnergy(), emergenceAngle);
    labels.infoLine2 = Form("Distance to Emergence Point: %.3g m   Distance to Decay Point: %.3g m",
                            emergenceDistance, decayDistance);

    if (PrintEventInfoDiagnostics){
        cout << "Sim truth on the gif: neutrino energy " << simEvent->GetNeutrinoEnergy() << " GeV, azimuth "
             << simEvent->GetAzimuthAngle() << " -> emergence angle " << emergenceAngle << " deg, telescope ("
             << simEvent->GetTelescope_Xpos() << ", " << simEvent->GetTelescope_Ypos() << ", "
             << simEvent->GetTelescope_Zpos() << ") m -> " << emergenceDistance << " m, shower start ("
             << simEvent->GetShowerStartX() << ", " << simEvent->GetShowerStartY() << ", "
             << simEvent->GetShowerStartZ() << ") m -> decay point " << decayDistance << " m" << endl;
    }
}

// "YYYY-MM-DD hh:mm:ss.mmm UTC" from tb_time. Integer division keeps every tick (a double holding
// tb_time would lose about 32 of them).
std::string EventTimeUTC(ULong64_t tbTime){
    const time_t seconds = (time_t)(tbTime / kTicksPerSecond);
    const ULong64_t ticksPerMillisecond = kTicksPerSecond / 1000;
    const int milliseconds = (int)((tbTime % kTicksPerSecond) / ticksPerMillisecond);

    struct tm utc;
    gmtime_r(&seconds, &utc);
    char dateAndTime[32];
    std::strftime(dateAndTime, sizeof(dateAndTime), "%Y-%m-%d %H:%M:%S", &utc);
    return Form("%s.%03d UTC", dateAndTime, milliseconds);
}

// Run start from a merged data file name, e.g. Merged_CoBo0_AsAd0_2025-02-25T03:29:58.499_0000.root,
// in Unix seconds (UTC). Returns -1 when the name has no such time stamp.
double RunStartFromFileName(const std::string& fileName){
    for (size_t pos = 0; pos < fileName.size(); pos++){
        int year, month, day, hour, minute;
        double second;
        if (std::sscanf(fileName.c_str() + pos, "%4d-%2d-%2dT%2d:%2d:%lf",
                        &year, &month, &day, &hour, &minute, &second) == 6){
            struct tm utc = {};
            utc.tm_year = year - 1900;
            utc.tm_mon  = month - 1;
            utc.tm_mday = day;
            utc.tm_hour = hour;
            utc.tm_min  = minute;
            return (double)timegm(&utc) + second;
        }
    }
    return -1.0;
}

// Door position from the event's HV bias and current, with the file database's operation-mode rule
// (see DoorRuleNormalBias in PlotEventGif.h). The bias is the average over the HV channels and the
// current the largest of them, both rounded to 0.1 as the database does.
std::string DoorStatus(const std::vector<float>& hv, const std::vector<float>& hvc){
    if (hv.empty() || hvc.empty()) return "Door unknown: no HV bias or current stored for this event";

    double biasSum = 0.0;
    for (float bias : hv) biasSum += bias;
    const double bias    = std::round(10.0 * biasSum / hv.size()) / 10.0;
    const double current = std::round(10.0 * *std::max_element(hvc.begin(), hvc.end())) / 10.0;
    auto sameBias = [](double a, double b){ return std::fabs(a - b) < 0.05; };

    if (sameBias(bias, DoorRuleNormalBias)){
        if (current > DoorOpenAboveCurrent){
            return Form("Door open: largest HV current %.1f mA > %.1f mA at %.1f V bias",
                        current, DoorOpenAboveCurrent, bias);
        }
        return Form("Door closed: largest HV current %.1f mA <= %.1f mA at %.1f V bias",
                    current, DoorOpenAboveCurrent, bias);
    }
    if (sameBias(bias, DoorRuleExtMoonBias) && current >= ExtMoonOpenFromCurrent){
        return Form("Door open (extended moon): largest HV current %.1f mA >= %.1f mA at %.1f V bias",
                    current, ExtMoonOpenFromCurrent, bias);
    }
    return Form("Door unknown: %.1f V bias, largest HV current %.1f mA (no database rule for this)",
                bias, current);
}

// Sets the canvas margins so the camera frame is a square in screen pixels, and returns where it sits.
// ROOT's real canvas can be smaller than the one asked for (in batch it is 4 px narrower and 28 px
// shorter), so the margins come from GetWw/GetWh. Spare width is split left and right, spare height
// goes under the frame.
FrameNDC SetSquareFrameMargins(TCanvas* c){
    const int width  = c->GetWw();
    const int height = c->GetWh();
    const int side = std::min(width - FrameLeftPx - FrameRightPx, height - FrameTopPx - FrameBottomPx);
    const int leftPx = FrameLeftPx + (width - FrameLeftPx - FrameRightPx - side) / 2;
    const int topPx  = FrameTopPx;

    FrameNDC frame;
    frame.left   = (double)leftPx / width;
    frame.right  = (double)(leftPx + side) / width;
    frame.top    = 1.0 - (double)topPx / height;
    frame.bottom = 1.0 - (double)(topPx + side) / height;

    c->SetLeftMargin(frame.left);
    c->SetRightMargin(1.0 - frame.right);
    c->SetTopMargin(1.0 - frame.top);
    c->SetBottomMargin(frame.bottom);

    if (PrintEventInfoDiagnostics){
        cout << "Canvas " << width << " x " << height << " px, camera frame " << side << " x " << side
             << " px from the left " << leftPx << " px and the top " << topPx << " px" << endl;
    }
    return frame;
}

// Measures the drawn camera frame in screen pixels. The 16 camera pixels across and the 16 up have to
// cover the same number of screen pixels for the camera pixels to be square.
void CheckFrameIsSquare(){
    const int widthPx  = gPad->XtoAbsPixel(15.5) - gPad->XtoAbsPixel(-0.5);
    const int heightPx = gPad->YtoAbsPixel(-0.5) - gPad->YtoAbsPixel(15.5); // screen y grows downwards
    cout << "Drawn camera frame: " << widthPx << " x " << heightPx << " px, one camera pixel "
         << Form("%.2f x %.2f", widthPx / kCameraNPix, heightPx / kCameraNPix) << " px";
    if (std::abs(widthPx - heightPx) > 1) cout << "   WARNING: the camera pixels are not square";
    cout << endl;
}

// Draws one event once, then steps through the time bins, refilling the camera and the time bin label
// and adding each frame to the gif. The colour scale is fixed over the whole gif so frames compare.
// The camera is flipped in both axes (FillCamera) for data and sims, so the sky is on top.
// skyGroundLineY: camera y of the Sky/Ground line; nothing is drawn when it is outside the frame.
// labels: file name, event line and the two event information lines written above the camera.
void MakeEventGif(const std::vector<std::vector<float>>& frames, int firstTimeBin, const std::string& gifPath,
                  const GifLabels& labels, double skyGroundLineY){
    // brightest pixel over the whole gif sets the top of the colour scale
    float maxPE = 0.0;
    int maxPixel = -1, maxTimeBin = -1;
    for (int frame = 0; frame < (int)frames.size(); frame++){
        for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++){
            if (frames[frame][pixelID] > maxPE){
                maxPE = frames[frame][pixelID];
                maxPixel = pixelID;
                maxTimeBin = firstTimeBin + frame;
            }
        }
    }
    cout << "Brightest pixel in the gif: " << maxPixel << " at " << maxPE << " PE in time bin " << maxTimeBin << endl;
    if (PrintEventInfoDiagnostics && maxPixel >= 0){
        int nx, ny;
        IPlotTools::FindBin(maxPixel, &nx, &ny);
        cout << "  flip check: pixel " << maxPixel << " is camera (x, y) = (" << nx << ", " << ny
             << ") unflipped, drawn at (" << 15 - nx << ", " << 15 - ny << ") after the both-axes flip" << endl;
    }
    if (maxPE < 1.0){
        cout << "WARNING: nothing reaches 1 PE in time bins " << firstTimeBin << "-" << firstTimeBin + (int)frames.size() - 1
             << "; this event has no signal in the window" << endl;
        maxPE = 1.0;
    }

    canvas->Clear();
    canvas->cd();
    const FrameNDC frame = SetSquareFrameMargins(canvas); // square camera pixels, room on top for 4 lines

    // same axes and colour scale floor as the CreateCameraImageFromHist stills
    TH2F camera("camera", ";Pixels along camera x axis;Pixels along camera y axis;PE", 16, -0.5, 15.5, 16, -0.5, 15.5);
    camera.SetDirectory(0);
    camera.SetStats(0);
    camera.GetXaxis()->SetLabelSize(0.03);
    camera.GetYaxis()->SetLabelSize(0.03);
    camera.GetXaxis()->SetTitleOffset(1.1);
    camera.GetYaxis()->SetTitleOffset(1.0);
    camera.GetZaxis()->SetTitleOffset(1.4);
    camera.SetMinimum(-1);
    camera.SetMaximum(maxPE);
    FillCamera(&camera, frames[0]);
    camera.Draw("COLZ");
    canvas->Update();

    // palette as tall as the camera frame, a small gap to its right
    const double paletteGapNDC   = 10.0 / canvas->GetWw();
    const double paletteWidthNDC = 40.0 / canvas->GetWw();
    TPaletteAxis* palette = (TPaletteAxis*)camera.GetListOfFunctions()->FindObject("palette");
    if (palette) {
        palette->SetX1NDC(frame.right + paletteGapNDC);
        palette->SetX2NDC(frame.right + paletteGapNDC + paletteWidthNDC);
        palette->SetY1NDC(frame.bottom);
        palette->SetY2NDC(frame.top);
    }
    canvas->Modified();
    canvas->Update();
    if (PrintEventInfoDiagnostics) CheckFrameIsSquare();

    DrawSkyGroundLine(skyGroundLineY);
    plottools->DrawSIABBoundaries();

    // the four lines above the camera, centred over the frame; y is a line's centre in px from the top
    const double labelX = 0.5 * (frame.left + frame.right);
    auto labelY = [](double pxFromTop){ return 1.0 - pxFromTop / canvas->GetWh(); };

    TLatex fileLabel(labelX, labelY(28), labels.fileName.c_str());
    fileLabel.SetNDC();
    fileLabel.SetTextAlign(22);
    fileLabel.SetTextSize(0.025);
    fileLabel.Draw();

    TLatex timeBinLabel(labelX, labelY(66), "");
    timeBinLabel.SetNDC();
    timeBinLabel.SetTextAlign(22);
    timeBinLabel.SetTextSize(0.03);
    timeBinLabel.Draw();

    TLatex infoLabel1(labelX, labelY(106), labels.infoLine1.c_str());
    infoLabel1.SetNDC();
    infoLabel1.SetTextAlign(22);
    infoLabel1.SetTextSize(0.025);
    infoLabel1.Draw();

    TLatex infoLabel2(labelX, labelY(141), labels.infoLine2.c_str());
    infoLabel2.SetNDC();
    infoLabel2.SetTextAlign(22);
    infoLabel2.SetTextSize(0.025);
    infoLabel2.Draw();

    gSystem->Unlink(gifPath.c_str()); // a rerun would otherwise add its frames to the old gif

    for (int frame = 0; frame < (int)frames.size(); frame++){
        const int timeBin = firstTimeBin + frame;
        FillCamera(&camera, frames[frame]);
        timeBinLabel.SetTitle(Form("%s   Time bin %d", labels.eventText.c_str(), timeBin));
        canvas->Modified();
        canvas->Update();

        if (PrintFrameDiagnostics){
            int brightestPixel = std::max_element(frames[frame].begin(), frames[frame].end()) - frames[frame].begin();
            float cameraSum = 0.0;
            for (float pe : frames[frame]) cameraSum += pe;
            cout << "  Time bin " << timeBin << ": brightest pixel " << brightestPixel
                 << " at " << Form("%.1f", frames[frame][brightestPixel]) << " PE, camera sum "
                 << Form("%.1f", cameraSum) << " PE" << endl;
        }

        // "gif+N" adds a frame shown for N cs; "gif++N" adds the last frame and makes the gif loop
        const bool lastFrame = (frame == (int)frames.size() - 1);
        canvas->Print(Form("%s%s%d", gifPath.c_str(), lastFrame ? "++" : "+", FrameDelayCentiseconds(frame)));
    }

    canvas->Clear(); // the camera and labels go out of scope here, so take them off the canvas first
    cout << "Wrote " << frames.size() << " frames to " << gifPath << endl;
}

// Every gif one row of the list asks for: opens the file, decides sim or data from the Sim tree,
// sets up the matching pedestal and calibration, and makes one gif per event.
void MakeGifsForRequest(const GifRequest& request){
    cout << "file path: " << request.filePath << endl;
    TFile *f = TFile::Open(request.filePath.c_str());
    if (!f || f->IsZombie()){
        cerr << "Error opening file: " << request.filePath << endl;
        return;
    }

    TTree *testTree = (TTree*)f->Get("Test");
    if (!testTree){
        cerr << "Error: no Test tree in " << request.filePath << endl;
        f->Close();
        return;
    }

    const bool isSim = FileHasSimTree(f);
    cout << "Data type: " << (isSim ? "simulation (Sim tree found)" : "demonstrator data (no Sim tree)") << endl;

    IEvent *ev = new IEvent();
    testTree->SetBranchAddress("Events", &ev);

    // data: SiPM gains per event and the night's flasher calibration
    const int night = extractYYYYMMDD(request.filePath);
    ISiPM *sipmInfo = nullptr;
    TH2F *flasher = nullptr;
    if (!isSim){
        cout << "Night: " << night << endl;
        sipmInfo = new ISiPM();
        testTree->SetBranchAddress("SiPM", &sipmInfo);
        flasher = LoadFlasherCalibration(night);
        if (!flasher){
            f->Close();
            return;
        }
    }

    // sims: the truth tree gives each event's run name and trigger flag
    TTree *simTree = nullptr;
    SEvent *simEvent = nullptr;
    std::vector<Long64_t> simEntryForTestEntry;
    if (isSim){
        simTree = (TTree*)f->Get("Sim");
        simEvent = new SEvent();
        simTree->SetBranchAddress("GrOptics", &simEvent);
        simEntryForTestEntry = MatchTestToSimEntries(testTree, simTree, simEvent);
    }

    const int firstTimeBin = (request.firstTimeBin >= 0) ? request.firstTimeBin : (isSim ? SimFirstTimeBin : DataFirstTimeBin);
    const int lastTimeBin  = (request.lastTimeBin  >= 0) ? request.lastTimeBin  : (isSim ? SimLastTimeBin  : DataLastTimeBin);
    cout << "Time bins: " << firstTimeBin << "-" << lastTimeBin << " at " << FramesPerSecond << " fps" << endl;

    std::string fileName = request.filePath.substr(request.filePath.find_last_of('/') + 1);

    std::vector<Long64_t> events = EventsToAnimate(request, testTree, simTree, simEvent, simEntryForTestEntry);
    cout << "Events to animate: " << events.size() << endl;

    for (Long64_t testEntry : events){
        cout << "---- Event " << testEntry << " ----" << endl;
        if (testEntry < 0 || testEntry >= testTree->GetEntries()){
            cerr << "Error: event " << testEntry << " is not in the Test tree (" << testTree->GetEntries() << " entries)" << endl;
            continue;
        }
        testTree->GetEntry(testEntry);

        std::vector<std::vector<Int_t>> traces(MaxNofChannels);
        for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++){
            traces[pixelID] = ev->GetSignalValue(pixelID);
        }
        if (firstTimeBin < 0 || lastTimeBin < firstTimeBin || lastTimeBin >= (int)traces[0].size()){
            cerr << "Error: time bins " << firstTimeBin << "-" << lastTimeBin << " do not fit in a "
                 << traces[0].size() << "-sample trace" << endl;
            break;
        }

        std::vector<float> pedestals(MaxNofChannels);
        std::vector<float> calibrationFactors(MaxNofChannels);
        for (int pixelID = 0; pixelID < MaxNofChannels; pixelID++){
            if (isSim){
                pedestals[pixelID] = MeanOfSamples(traces[pixelID], SimPedestalStart, SimPedestalSamples);
                calibrationFactors[pixelID] = 1.0 / SimADCtoPE;
            } else {
                pedestals[pixelID] = MeanOfSamples(traces[pixelID], DataPedestalStart, DataPedestalSamples);
            }
        }
        if (!isSim) calibrationFactors = DataCalibrationFactors(flasher, sipmInfo->GetGain());

        // labels: the file name on top, the run (sims) or night (data) with the event number below it,
        // then two lines of event information: the sim truth, or the data event time and door status.
        // Sky/Ground line: data by the night's row ratio, sims by the tilt (the SEvent's own, or the
        // Tilt_ folder for sims converted before PlotCamera stored it, which read back 0).
        GifLabels labels;
        labels.fileName  = fileName;
        labels.eventText = Form("Night %d   Event %lld", night, testEntry);
        double skyGroundLineY = DataSkyGroundLineY(night);
        if (isSim){
            std::string run = "unknown run";
            double tiltDeg = TiltFromPath(request.filePath);
            std::string tiltSource = "Tilt_ folder name";
            labels.infoLine1 = "No Sim truth matched to this Test entry";
            labels.infoLine2 = "";
            if (testEntry < (Long64_t)simEntryForTestEntry.size()){
                simTree->GetEntry(simEntryForTestEntry[testEntry]);
                run = simEvent->GetSumRun();
                cout << "Sim truth: run " << run << ", sim event " << simEvent->GetSimEventNumber()
                     << ", triggered " << simEvent->GetTriggered() << endl;
                SimTruthLines(simEvent, labels);
                if (simEvent->GetTilt() != 0){
                    tiltDeg = simEvent->GetTilt();
                    tiltSource = "SEvent";
                }
            }
            labels.eventText = Form("Run %s   Event %lld", run.c_str(), testEntry);

            skyGroundLineY = HorizonRow(tiltDeg);
            if (tiltDeg == 0.0){
                cout << "WARNING: no tilt in the SEvent or the file path, no horizon drawn" << endl;
            } else {
                cout << "Horizon: tilt " << tiltDeg << " deg (from " << tiltSource << "), camera y "
                     << Form("%.2f", skyGroundLineY) << " of -0.5 to 15.5";
                if (skyGroundLineY <= -0.5)      cout << ", below the frame: whole image is sky, no line";
                else if (skyGroundLineY >= 15.5) cout << ", above the frame: whole image is ground, no line";
                cout << endl;
            }
        } else {
            cout << "Sky/Ground line at camera y " << skyGroundLineY << " (night " << night << ")" << endl;

            const ULong64_t tbTime = ev->GetTBTime();
            labels.infoLine1 = (tbTime == 0) ? "Event time: no time stamp stored"
                                             : "Event time: " + EventTimeUTC(tbTime);
            labels.infoLine2 = DoorStatus(ev->Gethv(), ev->Gethvc());

            if (PrintEventInfoDiagnostics){
                cout << "Data info on the gif: tb_time " << tbTime << " ticks -> " << labels.infoLine1 << endl;
                const double runStart = RunStartFromFileName(fileName);
                if (runStart > 0 && tbTime != 0){
                    const double secondsIntoRun = (double)(tbTime / kTicksPerSecond) - runStart
                                                + (double)(tbTime % kTicksPerSecond) / kTicksPerSecond;
                    cout << "  " << Form("%.1f", secondsIntoRun) << " s after the run start in the file name";
                    if (secondsIntoRun < 0 || secondsIntoRun > kMaxRunOffsetSec){
                        cout << "   WARNING: outside 0-" << kMaxRunOffsetSec << " s, this tb_time may be garbled";
                    }
                    cout << endl;
                }
                cout << "  HV bias (V):";
                for (float bias : ev->Gethv()) cout << " " << bias;
                cout << "   HV current (mA):";
                for (float current : ev->Gethvc()) cout << " " << current;
                cout << endl << "  " << labels.infoLine2 << endl;
            }
        }

        std::vector<std::vector<float>> frames;
        for (int timeBin = firstTimeBin; timeBin <= lastTimeBin; timeBin++){
            frames.push_back(CameraAtTimeBin(traces, pedestals, calibrationFactors, timeBin));
        }

        std::string gifPath = outDir + GifFileName(request.output, request.filePath, testEntry);
        MakeEventGif(frames, firstTimeBin, gifPath, labels, skyGroundLineY);
    }

    delete flasher;
    f->Close();
}

int main(int argc, char **argv){
    if(argc < 3){
        cout << "Too few arguments; please include the gif list file and mount flag" << endl;
        cout << "  ./MakeEventGif /DataAnalysis/MakeThingsPretty/EventGiFs/EventGifs.txt /cedar/" << endl;
        return 1;
    }

    std::string ListPath = argv[1];
    std::string mount = argv[2];

    if (mount == "y"){
        std::cout << "using mounted directory path" << std::endl;
        mnt = "/mnt/";
    } else if (mount == "n"){
        std::cout << "using default directory path" << std::endl;
        mnt = "";
    } else {
        std::cout << "using specific directory path: " << mount << std::endl;
        mnt = mount;
    }
    if (mnt != ""){
        outDir = Form("%sDataAnalysis/MakeThingsPretty/EventGiFs/Gifs/", mnt.c_str());
        CalibrationFactorDir = Form("%sDataAnalysis/flasher_calibration/Output/", mnt.c_str());
    }
    gSystem->mkdir(outDir.c_str(), true);
    cout << "Gifs go to: " << outDir << endl;

    util = new IUtilities();
    plottools = new IPlotTools();

    std::vector<std::string> listLines = util->readFileToVectorString(Form("%s%s", mnt.c_str(), ListPath.c_str()));
    if (listLines.size() < 2){
        cout << "The gif list needs a header line and at least one row: " << mnt << ListPath << endl;
        return 1;
    }
    auto rows = splitCSVLines(listLines);

    gErrorIgnoreLevel = kWarning; // ROOT prints an Info line for every gif frame otherwise

    canvas = new TCanvas("Display","Event Display",CanvasRequestWidth,CanvasRequestHeight);

    for (int i = 1; i < (int)rows.size(); i++){ // row 0 is the header
        if (rows[i].size() < 3){
            cerr << "Error: row needs Output,File,Event: " << listLines[i] << endl;
            continue;
        }

        GifRequest request;
        request.output   = rows[i][0];
        request.filePath = rows[i][1];
        request.event    = rows[i][2];
        if (rows[i].size() >= 5){
            request.firstTimeBin = std::atoi(rows[i][3].c_str());
            request.lastTimeBin  = std::atoi(rows[i][4].c_str());
        }

        cout << "======== " << request.output << " ========" << endl;
        MakeGifsForRequest(request);
    }

    cout << "Completed!" << endl;
}
