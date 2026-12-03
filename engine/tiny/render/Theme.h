#pragma once
#include "raylib.h"

namespace tiny::theme {

// Validated dark palette (contrast and color-blindness): 8 hues in a FIXED ORDER.
// A series always keeps its color (assigned at creation), never recycled.
inline constexpr Color kSeries[8] = {
    {0x33, 0x8c, 0xed, 255}, // blue
    {0xe7, 0x66, 0x24, 255}, // orange
    {0x00, 0xa8, 0x88, 255}, // aqua
    {0xd2, 0x8e, 0x05, 255}, // yellow
    {0xe2, 0x4d, 0x8b, 255}, // magenta
    {0x0a, 0xac, 0x23, 255}, // green
    {0x98, 0x87, 0xef, 255}, // violet
    {0xeb, 0x62, 0x63, 255}, // red
};
// Beyond 8 series: neutral gray (identity comes from the legend / the plot title).
inline constexpr Color kSeriesOverflow{0x9c, 0x9c, 0x9c, 255};

inline Color series(const int slot) { return slot >= 0 && slot < 8 ? kSeries[slot] : kSeriesOverflow; }

inline constexpr Color kSurface{0x19, 0x19, 0x19, 240};
inline constexpr Color kSurfaceRaised{0x24, 0x24, 0x24, 245};
inline constexpr Color kGrid{0x38, 0x38, 0x38, 255};
inline constexpr Color kAxis{0x55, 0x55, 0x55, 255};
inline constexpr Color kText{0xef, 0xef, 0xef, 255};
inline constexpr Color kTextMuted{0x9c, 0x9c, 0x9c, 255};

// Status colors (reserved, always paired with a text label).
inline constexpr Color kGood{0x0a, 0xac, 0x23, 255};
inline constexpr Color kWarning{0xfb, 0xb3, 0x15, 255};
inline constexpr Color kCritical{0xdc, 0x3c, 0x3d, 255};

} // namespace tiny::theme
