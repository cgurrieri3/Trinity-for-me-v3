// =====================================================================================
//  floorruncolours.h  (crosstalkremoval, new 2026-11-04)
//
//  One colour per floor run = the saturated source's samples at the ADC floor (raw <= 1 ADC; scan's saturation.txt
//  column floor_run_samples, pixeloverlays.C's nFloor). Shared by paircorrelation.C (FLOORRUNS) and pixeloverlays.C
//  (COLOURBY 1, 256-panel correlation plot). Your request 2026-11-04: "for the correlation plots add color based on how
//  many railed bins there are".
//  Ordinal one-hue green ramp (saturated stays green, as in the grey + light green plots), light = 1 sample, dark = 4
//  or more. Checked (OKLab, scratch script): lightness falls step by step, L = 0.746, 0.648, 0.508, 0.367 (steps >= 0.098);
//  hue 143-144 deg throughout; contrast on white 2.1, 3.1, 5.4, 10.1 : 1 (lightest >= 2:1, so it shows on the page).
// =====================================================================================
#ifndef FLOORRUNCOLOURS_H
#define FLOORRUNCOLOURS_H
#include <TColor.h>
#include <algorithm>

const int kFloorRunColours = 4;                                  // runs >= 4 share the darkest colour
inline int FloorRunColour(int nFloor){
  static const char* hex[kFloorRunColours] = {"#6fc46f", "#3ea83e", "#1f7a1f", "#0b4d0b"};
  return TColor::GetColor(hex[std::max(1, std::min(kFloorRunColours, nFloor)) - 1]);
}
#endif
