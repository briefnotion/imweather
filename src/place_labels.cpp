#include "place_labels.h"

#include <algorithm>

namespace imw {

namespace {

struct Rect {
    double left, top, right, bottom;
};

bool overlaps(const Rect& a, const Rect& b) { return a.left < b.right && a.right > b.left && a.top < b.bottom && a.bottom > b.top; }

}  // namespace

uint32_t min_population_for(double km_across) {
    if (km_across >= 4000) return 3000000;
    if (km_across >= 2000) return 1500000;
    if (km_across >= 1000) return 600000;
    if (km_across >= 500) return 250000;
    if (km_across >= 250) return 100000;
    if (km_across >= 120) return 40000;
    if (km_across >= 60) return 15000;
    return 0;
}

void PlaceLabels::update(const View& view, const TextWidth& width_of, double line_height) {
    const double probe = width_of("Mmmm");                    // (a change of font changes this)
    if (have_ && cols_ == view.cols() && rows_ == view.rows() && zoom_ == view.zoom_km() &&
        aspect_ == view.cell_aspect() && heading_ == view.heading() && centre_.lat == view.centre().lat &&
        centre_.lon == view.centre().lon && line_height_ == line_height && width_probe_ == probe)
        return;
    have_ = true;
    cols_ = view.cols(); rows_ = view.rows();
    zoom_ = view.zoom_km(); aspect_ = view.cell_aspect(); heading_ = view.heading(); centre_ = view.centre();
    line_height_ = line_height; width_probe_ = probe;
    labels_.clear();

    // the places that are big enough and on the screen, the biggest first
    const uint32_t threshold = min_population_for(zoom_);
    struct Candidate { const MapPlace* place; double x, y; };
    std::vector<Candidate> candidates;
    for (const MapPlace& place : map_.places) {
        if (place.population < threshold) continue;
        double x, y;
        view.to_cell(GeoPoint{place.lat / MAP_UNITS_PER_DEGREE, place.lon / MAP_UNITS_PER_DEGREE}, x, y);
        if (x < 0 || y < 0 || x >= cols_ || y >= rows_) continue;
        candidates.push_back({&place, x, y});
    }
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& a, const Candidate& b) { return a.place->population > b.place->population; });

    // place them: the dot, then the name to its right (or left), a margin round each
    std::vector<Rect> taken;
    auto fits = [&](const Rect& r) {
        if (r.left < 0 || r.top < 0 || r.right > cols_ || r.bottom > rows_) return false;
        const Rect grown{r.left - LABEL_MARGIN, r.top - LABEL_MARGIN, r.right + LABEL_MARGIN, r.bottom + LABEL_MARGIN};
        return std::none_of(taken.begin(), taken.end(), [&](const Rect& t) { return overlaps(t, grown); });
    };
    const double half = line_height / 2;
    const size_t most = std::max<size_t>(5, (size_t)((double)cols_ * rows_ / 19000));
    for (const Candidate& c : candidates) {
        if (labels_.size() >= most) break;
        std::string name = c.place->name.substr(0, MAX_NAME_LENGTH);
        const double w = width_of(name);
        const double dot = 3;                                                          // the dot's radius, as far as the rectangle goes
        const Rect right{c.x - dot, c.y - half, c.x + LABEL_DOT_GAP + w, c.y + half};
        const Rect left{c.x - LABEL_DOT_GAP - w, c.y - half, c.x + dot, c.y + half};
        double text_x;
        Rect used;
        if (fits(right)) { text_x = c.x + LABEL_DOT_GAP; used = right; }
        else if (fits(left)) { text_x = c.x - LABEL_DOT_GAP - w; used = left; }
        else continue;
        taken.push_back(used);
        PlaceLabel label;
        label.x = c.x; label.y = c.y; label.text_x = text_x; label.text_w = w;
        label.text = std::move(name);
        label.population = c.place->population;
        labels_.push_back(std::move(label));
    }
}

}  // namespace imw
