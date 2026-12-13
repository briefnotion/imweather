// The colours of the rain: one colour for each strength (the weather scale: pale blue, green, yellow, orange, red,
// magenta), the colour of each of the four bands (see rain_contours.h), and the tint a strength gives the map under it.
#pragma once

#include <cstdint>

#include "rain_contours.h"

namespace imw {

// How one strength looks.
struct RainLook {
    double brightness;        // 0..1, how strong it is (fainter echoes are drawn fainter)
    int r, g, b;
};

RainLook rain_look(int dbz);

// The colour of a band's contour line.
struct BandColour {
    uint8_t r, g, b;
};
BandColour band_colour(int band);

constexpr double FAINTEST_DBZ = 5, STRONGEST_DBZ = 60;      // the ends of the scale the key to the rain shows

}  // namespace imw
