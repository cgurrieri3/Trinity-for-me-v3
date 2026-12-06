#ifndef CAMERAORIENTATION_H
#define CAMERAORIENTATION_H

#include <IPlotTools.h>

// ---- Camera orientation: sky up, ground down ----
// The optics invert the view, so the raw camera layout (IPlotTools::FindBin) has the sky at the
// BOTTOM and the ground at the TOP, for merged data and for sims (_tdem) alike. The cleaning turns
// the picture the right way up before any analysis: the pixel at raw bin (nx, ny) is placed at
// (15 - nx, 15 - ny), a 180 degree rotation, the same both-axes flip PlotCamera and MakeEventGif draw
// with. Every image, Hillas/PCA parameter, COG, camera position and summary plot the cleaning makes,
// and the images stored in EventInfo, are then sky up.
// Pixel IDs, MUSICs, SIABs, neighbour lists and the flasher calibration stay in the hardware
// numbering; only where a pixel sits on the picture changes. A 180 degree turn keeps every
// neighbour a neighbour and lands every MUSIC and SIAB box on another box.
// false keeps the raw sky-down layout (the behaviour before 2026-10-26). Goes into the file names as _su_.
const bool ImagesSkyUp = true;

// Camera bin of a pixel, 0-15 in x and y (histogram bin = value + 1), sky up when ImagesSkyUp.
// Use it instead of IPlotTools::FindBin wherever a pixel is put on, or read off, a camera picture.
inline void CameraBin(int pixelID, int* nx, int* ny)
{
    IPlotTools::FindBin(pixelID, nx, ny);
    if (!ImagesSkyUp) return;
    const int lastBin = 15;
    *nx = lastBin - *nx;
    *ny = lastBin - *ny;
}

// y axis title of every camera picture and camera-row plot, so a saved one says which way up it is
inline const char* CameraYAxisTitle()
{
    return ImagesSkyUp ? "Pixel Bin along y axis of Camera (sky up)" : "Pixel Bin along y axis of Camera";
}

#endif
