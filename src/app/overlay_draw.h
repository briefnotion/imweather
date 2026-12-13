// What is drawn over the map besides the rain: the grid, the names of cities, your saved places and the scale bar. The grid and the names
// are worked out when the view changes and drawn from that every frame.
#pragma once

#include <vector>

#include "app/view_key.h"
#include "basemap.h"
#include "grid_lines.h"
#include "imgui.h"
#include "my_places.h"
#include "place_labels.h"
#include "view.h"

namespace imw {

class Overlays {
public:
    explicit Overlays(const BaseMap& map) : labels_(map) {}

    // Make the grid again if the view is another one (and the names, which know when they are out of date themselves).
    void update(const View& view, bool want_grid, bool want_names);

    void draw_grid(ImDrawList* list) const;
    // Your saved places (a ring and the name, at every zoom) and then the cities' names, not those that would run into one of your places.
    void draw_names(ImDrawList* list, const View& view, const std::vector<MyPlace>& mine, bool cities) const;
    // The scale bar, in the gap between two x positions along the bottom (the cards at either end), centred in it.
    void draw_scale(ImDrawList* list, const View& view, float gap_left, float gap_right) const;

    size_t city_labels() const { return labels_.labels().size(); }
    const GridLines& grid() const { return grid_; }

private:
    GridLines grid_;
    ViewKey grid_key_;
    bool have_grid_ = false;
    PlaceLabels labels_;
};

}  // namespace imw
