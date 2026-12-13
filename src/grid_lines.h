// The grid: lines of latitude and longitude over the map (g), with their numbers down the left edge and along the bottom. The lines are
// a round number of degrees apart (1, 2 or 5 times a power of ten) and at least GRID_MIN_PIXELS apart. Nothing here draws: it works out
// lines of positions in pixels, and where the labels go.
#pragma once

#include <string>
#include <vector>

#include "cell_point.h"
#include "view.h"

namespace imw {

constexpr double GRID_MIN_PIXELS = 96;               // the lines are not nearer than this (about)
constexpr double GRID_LABEL_MARGIN = 6;              // a label is this far in from the edge of the window
constexpr double GRID_LABEL_KEEP_OUT = 24;           // and a line within this of a corner is not labelled

struct GridLabel {
    double x = 0, y = 0;                             // where the line crosses the edge (the left edge for latitudes, the bottom edge for longitudes)
    std::string text;                                // "47.5N", "122W"
    bool latitude = true;
};

struct GridLines {
    double step = 0;                                 // degrees between lines
    std::vector<std::vector<CellPoint>> lines;       // each in short steps, so that it bends with the map when it is turned
    std::vector<bool> latitude;                      // for each line: is it a line of latitude (else of longitude)?
    std::vector<GridLabel> labels;
};

// The degrees between lines for a view (it does not change when the map is turned).
double grid_step(const View& view);

GridLines make_grid(const View& view);

// 47.5 -> "47.5N", -122 -> "122W" (decimals after the point).
std::string degrees_text(double value, char positive, char negative, int decimals);

}  // namespace imw
