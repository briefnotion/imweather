// Flat geometry the map is made of: clipping lines and polygons to the window, taking out points that no pixel can show, and cutting a
// polygon into triangles (which is all ImGui can fill: it only fills convex shapes). Nothing here draws, so it is tested on its own.
// Positions are in pixels of the view.
#pragma once

#include <cstdint>
#include <vector>

namespace imw {

struct Vec2 {
    double x = 0, y = 0;
};

struct Rect {
    double left = 0, top = 0, right = 0, bottom = 0;
};

// The pieces of an open line inside the rectangle (a line that leaves it and comes back is two pieces). Only pieces of two points or
// more are added to out. Points that are not finite break the line.
void clip_polyline(const std::vector<Vec2>& line, const Rect& box, std::vector<std::vector<Vec2>>& out);

// A closed polygon cut to the rectangle (Sutherland-Hodgman). The result can have edges that run along the rectangle's border,
// twice, where the polygon was cut into pieces that are one polygon again: triangulate() copes with that. Empty if nothing is inside.
std::vector<Vec2> clip_polygon(const std::vector<Vec2>& polygon, const Rect& box);

// Douglas-Peucker: fewer points, none further than tolerance from the line made of those kept. The ends stay.
std::vector<Vec2> simplify_open(const std::vector<Vec2>& line, double tolerance);
// The same for a closed polygon (no repeated end point). Comes back empty if fewer than 3 points are left.
std::vector<Vec2> simplify_closed(const std::vector<Vec2>& ring, double tolerance);

// The polygon's area, positive when its points go clockwise on the screen (y down).
double polygon_area(const std::vector<Vec2>& polygon);

// Cut a simple polygon into triangles (ear clipping): three indices into polygon for each triangle, appended to out (offset is
// added to each index, for a mesh made of several polygons). Either way round will do. Collinear points and edges that run back on
// themselves are allowed. False if nothing came of it (fewer than 3 points, or no area).
bool triangulate(const std::vector<Vec2>& polygon, std::vector<uint32_t>& out, uint32_t offset = 0);

}  // namespace imw
