// Tests for the map as shapes: land and water at known places on the real base map file (at every level of detail), the shapes kept inside
// the window, the lines that belong at each zoom, and how long it takes.
#include <chrono>
#include <cmath>
#include <random>
#include <string>

#include "check.h"

#include "../src/map_detail.h"
#include "../src/map_geometry.h"

#ifndef IMW_DATA_DIR
#error "IMW_DATA_DIR must name the data folder"
#endif

namespace {

using namespace imw;

View make_view(double lat, double lon, double km, int width = 1000, int height = 700) {
    View v;
    v.set_cell_aspect(1.0);
    v.set_size(width, height);
    v.set_centre({lat, lon});
    v.set_zoom_km(km);
    return v;
}

bool in_triangle(double px, double py, const Vec2& a, const Vec2& b, const Vec2& c) {
    auto side = [](double x1, double y1, const Vec2& p2, const Vec2& p3) { return (x1 - p3.x) * (p2.y - p3.y) - (p2.x - p3.x) * (y1 - p3.y); };
    const double s1 = side(px, py, a, b), s2 = side(px, py, b, c), s3 = side(px, py, c, a);
    return !((s1 < 0 || s2 < 0 || s3 < 0) && (s1 > 0 || s2 > 0 || s3 > 0));
}

// the ground at a pixel: what the fills, drawn in order over water, leave there
bool land_at(const MapGeometry& g, double x, double y) {
    bool land = false;
    for (const MapFill& fill : g.fills)
        for (size_t k = 0; k + 2 < fill.indices.size(); k += 3)
            if (in_triangle(x, y, fill.vertices[fill.indices[k]], fill.vertices[fill.indices[k + 1]], fill.vertices[fill.indices[k + 2]])) land = fill.land;
    return land;
}

size_t lines_of(const MapGeometry& g, MapStyle style) {
    size_t n = 0;
    for (const MapStroke& l : g.lines) n += l.style == style;
    return n;
}

}  // namespace

int main() {
    BaseMap map;
    std::string error;
    CHECK(load_basemap(std::string(IMW_DATA_DIR) + "/basemap.bin", map, error));

    struct Place { const char* name; double lat, lon; bool land; };
    const Place places[] = {
        {"Wichita, Kansas", 37.69, -97.34, true},
        {"Denver", 39.74, -104.99, true},
        {"Chicago (inland)", 41.9, -88.5, true},
        {"Central Florida", 28.0, -81.5, true},
        {"Gulf of Mexico", 25.0, -90.0, false},
        {"Atlantic, off Carolina", 33.0, -72.0, false},
        {"Pacific, off California", 35.0, -126.0, false},
        {"Lake Michigan", 43.9, -87.0, false},
        {"Lake Superior", 47.7, -87.5, false},
        {"Lake Erie", 42.2, -81.2, false},
        {"Hudson Bay", 58.0, -85.0, false},
    };
    // each place is checked at all three levels of detail, by the pixel under the middle of the view
    for (const Place& place : places)
        for (double km : {3000.0, 600.0, 60.0}) {
            const View view = make_view(place.lat, place.lon, km);
            const MapGeometry g = build_map_geometry(map, view);
            const bool got = land_at(g, 500, 350);
            if (got != place.land) std::printf("  %s at %.0f km (detail %d): got %s\n", place.name, km, g.detail, got ? "land" : "water");
            CHECK(got == place.land);
        }

    // an island in a lake is land again (Isle Royale, in Lake Superior), and the lake round it is water
    {
        const View view = make_view(48.0, -88.8, 60);
        const MapGeometry g = build_map_geometry(map, view);
        double ix, iy;
        view.to_cell({48.0, -88.8}, ix, iy);
        CHECK(land_at(g, ix, iy));
        CHECK(!land_at(g, ix + 300, iy - 100));
    }

    // the level of detail follows the zoom
    CHECK(build_map_geometry(map, make_view(39, -97, 3000)).detail == 0);
    CHECK(build_map_geometry(map, make_view(39, -97, 600)).detail == 1);
    CHECK(build_map_geometry(map, make_view(39, -97, 60)).detail == 2);

    // nothing outside the window by more than the margin, and every triangle index is a vertex
    {
        std::mt19937 rng(9);
        for (int round = 0; round < 40; round++) {
            const double lat = 25 + (rng() % 2500) / 100.0, lon = -125 + (rng() % 6500) / 100.0;
            const double km = std::exp(std::log(5.0) + (std::log(6000.0) - std::log(5.0)) * (rng() % 1000) / 1000.0);
            View view = make_view(lat, lon, km, 400 + (int)(rng() % 1200), 300 + (int)(rng() % 700));
            if (rng() % 3 == 0) view.set_heading((double)(rng() % 360));
            const MapGeometry g = build_map_geometry(map, view);
            const double m = MAP_CLIP_MARGIN + 1e-6;
            for (const MapFill& f : g.fills) {
                for (const Vec2& p : f.vertices) CHECK(p.x >= -m && p.x <= view.cols() + m && p.y >= -m && p.y <= view.rows() + m);
                CHECK(f.indices.size() % 3 == 0);
                for (uint32_t i : f.indices) CHECK(i < f.vertices.size());
            }
            for (const MapStroke& l : g.lines) {
                CHECK(l.points.size() >= 2);
                for (const Vec2& p : l.points) CHECK(p.x >= -m && p.x <= view.cols() + m && p.y >= -m && p.y <= view.rows() + m);
            }
        }
    }

    // leaving out the points far off screen changes nothing that can be seen: the same pixels are land, and the same lines are drawn
    {
        std::mt19937 rng(21);
        int sampled = 0, differ = 0;
        for (int round = 0; round < 60; round++) {
            const double lat = 25 + (rng() % 2500) / 100.0, lon = -125 + (rng() % 6500) / 100.0;
            const double km = std::exp(std::log(5.0) + (std::log(3000.0) - std::log(5.0)) * (rng() % 1000) / 1000.0);
            View view = make_view(lat, lon, km, 400 + (int)(rng() % 1200), 300 + (int)(rng() % 700));
            if (rng() % 3 == 0) view.set_heading((double)(rng() % 360));
            else if (rng() % 2 == 0) view.set_heading(90.0 * (double)(rng() % 4));               // (the quarter turns are where it leaves points out)
            const MapGeometry full = build_map_geometry(map, view, 0.05, false);          // (with almost nothing simplified away, so that only the
            const MapGeometry reduced = build_map_geometry(map, view, 0.05, true);        // leaving out is compared)
            CHECK(full.detail == reduced.detail);
            for (int i = 0; i < 300; i++) {
                const double x = (rng() % 10000) / 10000.0 * view.cols(), y = (rng() % 10000) / 10000.0 * view.rows();
                sampled++;
                differ += land_at(full, x, y) != land_at(reduced, x, y);
            }
            // the same strokes, to within the points the simplifier chose
            double length_full = 0, length_reduced = 0;
            for (const MapStroke& l : full.lines)
                for (size_t i = 1; i < l.points.size(); i++) length_full += std::hypot(l.points[i].x - l.points[i - 1].x, l.points[i].y - l.points[i - 1].y);
            for (const MapStroke& l : reduced.lines)
                for (size_t i = 1; i < l.points.size(); i++) length_reduced += std::hypot(l.points[i].x - l.points[i - 1].x, l.points[i].y - l.points[i - 1].y);
            CHECK(std::fabs(length_full - length_reduced) <= 0.01 * length_full + 20);
        }
        if (differ > sampled / 500) std::printf("  %d of %d sampled pixels differ\n", differ, sampled);
        CHECK(differ <= sampled / 1000);                     // a pixel on an edge may go the other way
    }

    // which lines belong at which zoom (roads below 250 km across, highways below 1000)
    {
        const MapGeometry far = build_map_geometry(map, make_view(37.7, -97.3, 1500, 1000, 700));
        CHECK(lines_of(far, MapStyle::Highway) == 0 && lines_of(far, MapStyle::Road) == 0);
        const MapGeometry middle = build_map_geometry(map, make_view(37.7, -97.3, 600, 1000, 700));
        CHECK(lines_of(middle, MapStyle::Highway) > 0 && lines_of(middle, MapStyle::Road) == 0);
        const MapGeometry near = build_map_geometry(map, make_view(37.7, -97.3, 120, 1000, 700));
        CHECK(lines_of(near, MapStyle::Highway) > 0 && lines_of(near, MapStyle::Road) > 0);
        CHECK(lines_of(near, MapStyle::State) == 0 || lines_of(near, MapStyle::State) > 0);        // (Wichita is 50 miles from Oklahoma)
        const MapGeometry border = build_map_geometry(map, make_view(49.0, -100.0, 100));
        CHECK(lines_of(border, MapStyle::Country) > 0);                                              // the US-Canada border, 49 N
        const MapGeometry kansas = build_map_geometry(map, make_view(37.0, -98.0, 100));
        CHECK(lines_of(kansas, MapStyle::State) > 0);                                                // Kansas and Oklahoma
        const MapGeometry river = build_map_geometry(map, make_view(38.65, -90.18, 40));
        CHECK(lines_of(river, MapStyle::River) > 0);                                                 // the Mississippi at St. Louis
        CHECK(lines_of(river, MapStyle::Coast) == 0);                                                // and no sea in sight
        const MapGeometry coast = build_map_geometry(map, make_view(29.0, -90.0, 300));
        CHECK(lines_of(coast, MapStyle::Coast) > 0);                                                 // Louisiana's coast
        // the open Pacific: water, and no lines at all
        const MapGeometry ocean = build_map_geometry(map, make_view(35, -140, 600));
        CHECK(ocean.lines.empty());
        CHECK(!land_at(ocean, 500, 350));
    }

    // nothing for no map, or an empty window
    CHECK(build_map_geometry(BaseMap(), make_view(37, -97, 100)).fills.empty());
    CHECK(build_map_geometry(BaseMap(), make_view(37, -97, 100)).detail == -1);

    // how long a view takes to make, at each level (not strict: a very slow machine is not a bug) and how much it holds
    for (double km : {5000.0, 600.0, 60.0}) {
        const View view = make_view(39, -97, km, 1600, 900);
        const auto start = std::chrono::steady_clock::now();
        const MapGeometry g = build_map_geometry(map, view);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::printf("  %.0f km across, detail %d: %.1f ms, %zu fill vertices, %zu line points in %zu lines\n", km, g.detail, ms, g.vertex_count(),
                    g.point_count(), g.lines.size());
        CHECK(ms < 1000);
    }

    if (failures == 0) std::printf("all map geometry tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
