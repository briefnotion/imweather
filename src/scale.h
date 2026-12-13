// The scale: a bar along the bottom of the map with the distance it stands for in miles ("├────────┤ 10 mi"), so the map
// can be measured by eye. The bar's length is a round number of miles (1, 2 or 5 times a power of ten), the longest that
// fits in the room given. The distance is the ground distance along a row at the centre of the view (a column is the same
// width on the ground whether or not the map is turned).
#pragma once

#include <string>

#include "view.h"

namespace imw {

constexpr double KM_PER_MILE = 1.609344;
constexpr double MILES_PER_KM = 1.0 / KM_PER_MILE;
constexpr double SCALE_MAX_PIXELS = 220;          // the bar is never longer than this, nor a quarter of the window's width
constexpr double SCALE_MIN_PIXELS = 24;           // and not shorter than this (with less room there is no scale)

struct ScaleBar {
    double miles = 0;                             // 0 = no scale (the window is too small, or the view is nothing)
    double pixels = 0;                            // how many pixels along the screen the miles take, not a whole number
    std::string label;                            // "10 mi", "0.5 mi"
};

// The bar for a view (whose units are pixels), no longer than max_pixels (and never more than a quarter of the width).
ScaleBar scale_bar(const View& view, double max_pixels = SCALE_MAX_PIXELS);

}  // namespace imw
