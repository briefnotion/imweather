// Drawing the map's shapes (see map_geometry.h) into an ImGui draw list. The shapes are turned into what the draw list takes once, when
// they are made, and drawn from that every frame.
#pragma once

#include <vector>

#include "imgui.h"
#include "map_geometry.h"

namespace imw {

class MapDraw {
public:
    // Take a new set of shapes (the old ones go).
    void set(const MapGeometry& geometry);
    // Fill the water (the whole of the area), then the land, then the lakes.
    void draw_ground(ImDrawList* list, ImVec2 origin) const;
    // The coast, borders, rivers and roads.
    void draw_lines(ImDrawList* list, ImVec2 origin) const;

    size_t vertices() const { return vertex_count_; }
    size_t line_points() const { return point_count_; }

private:
    struct Fill {
        bool land;
        std::vector<ImVec2> vertices;
        std::vector<unsigned int> indices;
    };
    struct Line {
        ImU32 colour = 0;
        float thickness = 1;
        std::vector<ImVec2> points;
    };
    std::vector<Fill> fills_;
    std::vector<Line> lines_;
    size_t vertex_count_ = 0, point_count_ = 0;
};

}  // namespace imw
