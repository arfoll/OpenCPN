/***************************************************************************
 *   Copyright (C) 2026 by OpenCPN contributors                            *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, see <https://www.gnu.org/licenses/>. *
 **************************************************************************/

/**
 * Modern UI design tokens shared by the chart HUD, drawers and chrome.
 *
 * Keep visual constants in one place so spacing, corner radii, colour roles
 * and typography stay consistent across the GL overlay widgets and the wx
 * based panels.
 */

#ifndef UI_THEME_H_
#define UI_THEME_H_

#include <wx/colour.h>
#include <wx/font.h>

#include "color_types.h"

namespace ui_theme {

// 4 px based spacing scale (logical pixels; scaled at draw time).
constexpr int kSpaceXs = 4;
constexpr int kSpaceSm = 8;
constexpr int kSpaceMd = 12;
constexpr int kSpaceLg = 16;
constexpr int kSpaceXl = 24;

constexpr int kRadiusSm = 6;
constexpr int kRadiusMd = 12;
constexpr int kRadiusLg = 18;

// Dark glass HUD palette used over the chart.
struct HudPalette {
  wxColour background;
  wxColour elevated;
  wxColour border;
  wxColour hover;
  wxColour pressed;
  wxColour accent;
  wxColour text;
  wxColour textMuted;
  int opacity;
};

// Dialog / side-sheet palette derived from the active chart colour scheme.
struct SheetPalette {
  wxColour background;
  wxColour card;
  wxColour cardBorder;
  wxColour text;
  wxColour textMuted;
  wxColour accent;
  wxColour selected;
  wxColour divider;
  wxColour input;
};

struct ChartBarPalette {
  wxColour vector;
  wxColour vectorSelected;
  wxColour raster;
  wxColour rasterSelected;
  wxColour tile;
  wxColour tileSelected;
  wxColour cm93;
  wxColour cm93Selected;
  wxColour unavailable;
};

inline bool IsDusk(ColorScheme cs) {
  return cs == GLOBAL_COLOR_SCHEME_DUSK ||
         cs == GLOBAL_COLOR_SCHEME_NIGHT_HICON;
}

inline bool IsNight(ColorScheme cs) { return cs == GLOBAL_COLOR_SCHEME_NIGHT; }

inline HudPalette GetHudPalette(ColorScheme cs) {
  if (IsNight(cs)) {
    return {wxColour(10, 11, 12, 244), wxColour(22, 22, 21, 248),
            wxColour(46, 40, 33), wxColour(34, 31, 27),
            wxColour(80, 48, 26), wxColour(176, 98, 54),
            wxColour(192, 180, 158), wxColour(126, 116, 100), 242};
  }
  if (IsDusk(cs)) {
    return {wxColour(20, 24, 27, 236), wxColour(34, 38, 40, 242),
            wxColour(68, 66, 57), wxColour(50, 54, 55),
            wxColour(120, 86, 44), wxColour(222, 162, 86),
            wxColour(234, 230, 218), wxColour(162, 158, 142), 234};
  }
  return {wxColour(22, 31, 38, 230), wxColour(34, 47, 57, 240),
          wxColour(64, 82, 94), wxColour(54, 74, 88),
          wxColour(34, 108, 122), wxColour(56, 190, 204),
          wxColour(246, 250, 251), wxColour(174, 192, 202), 230};
}

inline SheetPalette GetSheetPalette(ColorScheme cs) {
  if (IsNight(cs)) {
    return {wxColour(28, 29, 29), wxColour(40, 41, 41),
            wxColour(58, 55, 50), wxColour(178, 170, 152),
            wxColour(120, 114, 104), wxColour(154, 88, 50),
            wxColour(74, 56, 40), wxColour(58, 55, 50),
            wxColour(20, 21, 21)};
  }
  if (IsDusk(cs)) {
    return {wxColour(62, 66, 66), wxColour(78, 82, 82),
            wxColour(102, 104, 100), wxColour(226, 226, 216),
            wxColour(170, 170, 158), wxColour(208, 148, 78),
            wxColour(98, 88, 70), wxColour(102, 104, 100),
            wxColour(50, 54, 54)};
  }
  return {wxColour(243, 246, 248), wxColour(255, 255, 255),
          wxColour(216, 224, 230), wxColour(22, 32, 39),
          wxColour(91, 108, 119), wxColour(13, 116, 140),
          wxColour(222, 241, 245), wxColour(216, 224, 230),
          wxColour(255, 255, 255)};
}

inline ChartBarPalette GetChartBarPalette(ColorScheme cs) {
  if (IsNight(cs)) {
    return {wxColour(20, 66, 58), wxColour(34, 98, 86),
            wxColour(22, 50, 88), wxColour(36, 78, 130),
            wxColour(54, 38, 86), wxColour(76, 58, 126),
            wxColour(74, 50, 14), wxColour(116, 80, 24),
            wxColour(46, 50, 54)};
  }
  if (IsDusk(cs)) {
    return {wxColour(26, 84, 74), wxColour(40, 126, 110),
            wxColour(28, 62, 108), wxColour(44, 96, 158),
            wxColour(68, 48, 106), wxColour(94, 72, 154),
            wxColour(96, 64, 18), wxColour(146, 98, 30),
            wxColour(80, 88, 94)};
  }
  return {wxColour(34, 116, 103), wxColour(52, 168, 148),
          wxColour(34, 84, 148), wxColour(56, 132, 214),
          wxColour(93, 67, 148), wxColour(128, 100, 214),
          wxColour(128, 86, 24), wxColour(196, 134, 42),
          wxColour(120, 132, 140)};
}

inline wxFont MakeUIFont(const wxFont& base, double scale = 1.0,
                         bool bold = false) {
  wxFont f = base;
  int sz = base.GetPointSize();
  if (scale != 1.0) sz = wxMax(1, static_cast<int>(sz * scale + 0.5));
  f.SetPointSize(sz);
  if (bold && f.GetWeight() < wxFONTWEIGHT_BOLD)
    f.SetWeight(wxFONTWEIGHT_BOLD);
  return f;
}

}  // namespace ui_theme

#endif  // UI_THEME_H_
