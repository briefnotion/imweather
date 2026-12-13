// MapGeometry: the base map for a view, as shapes in pixels that something else can draw: the land and its lakes as triangles to fill,
// and the coast, borders, rivers and roads as lines. Everything is cut to the window and has the points taken out that no pixel
// could show, so a window of any zoom holds about as much, and it is the same for the window of a program inside imterm (which has
// to send every point) as for a window of its own. It does not draw anything.
//
// The land is one colour on a ground of water: the window is cleared to water, the land polygons are filled (the holes of a polygon
// are water again: the lakes of a continent), and the lakes are filled over them (and the islands in them, which are holes of the lake
// polygons, are land again): ring by ring, the colour changes with the depth, as with the even-odd rule.
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "basemap.h"
#include "geometry.h"
#include "view.h"

namespace imw {

enum class MapStyle { River, Road, Highway, Coast, State, Country };

constexpr double MAP_TOLERANCE_PIXELS = 0.7;      // a point that is nearer than this to the line without it is not kept
constexpr double MAP_CLIP_MARGIN = 4;             // pixels past the window that shapes are kept (so nothing shows at the edge)

constexpr size_t MAX_FILL_VERTICES = 60000;       // a fill is a mesh, and a mesh of an ImGui draw list takes indices of 16 bits

struct MapFill {
    bool land = true;                             // filled with the colour of land, else of water
    std::vector<Vec2> vertices;
    std::vector<uint32_t> indices;                // three to a triangle, into vertices
};

struct MapStroke {
    MapStyle style = MapStyle::Coast;
    std::vector<Vec2> points;
};

struct MapGeometry {
    int detail = -1;                              // the level of the base map used, -1 for none
    std::vector<MapFill> fills;                   // in the order they are to be drawn
    std::vector<MapStroke> lines;                   // in the order they are to be drawn: the lowest first (rivers, roads ... countries)

    size_t vertex_count() const;
    size_t point_count() const;
};

// The map for the view (whose units are pixels). With no base map, or none that covers the view, there is nothing in it.
//
// With reduce_outside (the default) a point of a line or outline is not even projected when it and the points either side of it lie beyond the
// same side of the window (a long coast far off screen costs nothing; only for a map turned by a quarter turn or none): the shapes that come of it are the same. It is off only for the tests, which
// compare the two.
MapGeometry build_map_geometry(const BaseMap& map, const View& view, double tolerance = MAP_TOLERANCE_PIXELS, bool reduce_outside = true);

}  // namespace imw
