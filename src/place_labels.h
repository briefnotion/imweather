// PlaceLabels: which city names to show for a view, and where. A zoomed-out view shows only the biggest cities, and each step
// closer adds smaller ones; the biggest are placed first, and a name that would run into one already placed (or off the screen)
// is left out, so names never overlap. Each shows a dot at the place and its name beside it, on the right or, if there is no
// room, on the left. Worked out again only when the view changes.
//
// Nothing here draws or knows about fonts: the caller says how wide a name is (it is the window's own font that knows), and the
// positions are in pixels of the view.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "basemap.h"
#include "view.h"

namespace imw {

struct PlaceLabel {
    double x = 0, y = 0;           // the dot, the middle of it
    double text_x = 0;             // where the name starts (its left edge); its middle is at y
    double text_w = 0;             // how wide the name is
    std::string text;
    uint32_t population = 0;
};

// The smallest city shown at a zoom (km across the screen).
uint32_t min_population_for(double km_across);

constexpr int MAX_NAME_LENGTH = 24;
constexpr double LABEL_DOT_GAP = 7;            // from the dot's middle to the name, pixels
constexpr double LABEL_MARGIN = 3;             // blank round each label, pixels

// How wide a name is, in pixels.
using TextWidth = std::function<double(const std::string&)>;

class PlaceLabels {
public:
    explicit PlaceLabels(const BaseMap& map) : map_(map) {}

    // line_height is the height of a name's text. The same view, font and sizes give the same labels (and nothing is worked out).
    void update(const View& view, const TextWidth& width_of, double line_height);
    const std::vector<PlaceLabel>& labels() const { return labels_; }

private:
    const BaseMap& map_;
    std::vector<PlaceLabel> labels_;
    bool have_ = false;
    int cols_ = 0, rows_ = 0;
    GeoPoint centre_;
    double zoom_ = 0, aspect_ = 0, heading_ = 0, line_height_ = 0, width_probe_ = 0;
};

}  // namespace imw
