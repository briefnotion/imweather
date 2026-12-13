#include "map_geometry.h"

#include <algorithm>
#include <cmath>

#include "map_detail.h"

namespace imw {

namespace {

bool overlaps(const GeoBox& a, const GeoBox& b) {
    return a.south <= b.north && a.north >= b.south && a.west <= b.east && a.east >= b.west;
}

Vec2 project(const View& view, int32_t lon_units, int32_t lat_units) {
    Vec2 p;
    view.to_cell(GeoPoint{lat_units / MAP_UNITS_PER_DEGREE, lon_units / MAP_UNITS_PER_DEGREE}, p.x, p.y);
    return p;
}

// A segment of a polygon's outline that only lies along the edge of the area the layer covers is not a coast: it is where the file
// was cut (the world's own edges, the date line and the poles, are the edges of the coarsest layer). Within 2 units (2e-5 degrees).
bool along_cut_edge(int32_t lon0, int32_t lat0, int32_t lon1, int32_t lat1, const GeoBox& coverage) {
    const double units = MAP_UNITS_PER_DEGREE;
    auto near = [](double a, double b) { return std::fabs(a - b) <= 2.0; };
    const double w = coverage.west * units, e = coverage.east * units, s = coverage.south * units, n = coverage.north * units;
    if (near(lon0, w) && near(lon1, w)) return true;
    if (near(lon0, e) && near(lon1, e)) return true;
    if (near(lat0, s) && near(lat1, s)) return true;
    if (near(lat0, n) && near(lat1, n)) return true;
    return false;
}

// Which sides of the area a point lies beyond (bits): west, east, south, north.
int sides_of(int32_t lon, int32_t lat, const GeoBox& area_units) {
    return (lon < area_units.west ? 1 : 0) | (lon > area_units.east ? 2 : 0) | (lat < area_units.south ? 4 : 0) | (lat > area_units.north ? 8 : 0);
}

// Is the map turned by a quarter turn or none? Only then are the sides of the window the sides of a box of latitudes and longitudes (see mark_kept).
bool turned_square(double heading) {
    const double rest = std::fmod(std::fabs(heading), 90.0);
    return rest < 1e-9 || rest > 90.0 - 1e-9;
}

class Builder {
public:
    Builder(const View& view, double tolerance, MapGeometry& out, bool reduce)
        : view_(view), tolerance_(tolerance), out_(out), reduce_(reduce && turned_square(view.heading())),
          box_{-MAP_CLIP_MARGIN, -MAP_CLIP_MARGIN, view.cols() + MAP_CLIP_MARGIN, view.rows() + MAP_CLIP_MARGIN},
          screen_(view.box(0.05)) {
        units_ = GeoBox{screen_.south * MAP_UNITS_PER_DEGREE, screen_.west * MAP_UNITS_PER_DEGREE, screen_.north * MAP_UNITS_PER_DEGREE,
                        screen_.east * MAP_UNITS_PER_DEGREE};
    }

    // Polygons of a layer, filled: ring 0 in the colour of the layer, the holes in the other colour (and rings in them in the first again).
    void fill_polygons(const MapLayer& layer, bool land) {
        for (const MapPolygon& polygon : layer.polygons) {
            if (!overlaps(polygon.box, screen_)) continue;
            for (size_t r = 0; r < polygon.rings.size(); r++) {
                const std::vector<int32_t>& ring = polygon.rings[r];
                const size_t n = ring.size() / 2;
                if (n < 3) continue;
                points_.clear();
                mark_kept(ring, true);
                for (size_t i = 0; i < n; i++)
                    if (keep_[i]) points_.push_back(project(view_, ring[2 * i], ring[2 * i + 1]));
                std::vector<Vec2> simple = simplify_closed(points_, tolerance_);
                if (simple.size() < 3) continue;
                std::vector<Vec2> cut = clip_polygon(simple, box_);
                if (cut.size() < 3) continue;
                add_fill(cut, (r % 2 == 0) == land);
            }
        }
    }

    // The outlines of polygons (their rings), except where the file was cut.
    void outlines(const MapLayer& layer, MapStyle style) {
        for (const MapPolygon& polygon : layer.polygons) {
            if (!overlaps(polygon.box, screen_)) continue;
            for (const std::vector<int32_t>& ring : polygon.rings) {
                const size_t n = ring.size() / 2;
                if (n < 3) continue;
                mark_kept(ring, true);
                // the ring is cut into runs at the places where the file was cut, then each run is a line
                std::vector<Vec2> chain;
                for (size_t i = 0; i <= n; i++) {                                    // point i, and the segment to it from point i-1 (the last closes the ring)
                    const size_t b = i % n;
                    if (i > 0) {
                        const size_t a = i - 1;
                        if (along_cut_edge(ring[2 * a], ring[2 * a + 1], ring[2 * b], ring[2 * b + 1], layer.coverage)) {
                            add_line(style, chain);
                            chain.clear();
                        }
                    }
                    if (keep_[b]) chain.push_back(project(view_, ring[2 * b], ring[2 * b + 1]));
                }
                add_line(style, chain);
            }
        }
    }

    void lines(const MapLayer& layer, MapStyle style) {
        for (const imw::MapLine& line : layer.lines) {
            if (!overlaps(line.box, screen_)) continue;
            const size_t n = line.points.size() / 2;
            points_.clear();
            mark_kept(line.points, false);
            for (size_t i = 0; i < n; i++)
                if (keep_[i]) points_.push_back(project(view_, line.points[2 * i], line.points[2 * i + 1]));
            add_line(style, points_);
        }
    }

private:
    // Which points of a ring or a line are worth projecting (keep_). A run of points that all lie beyond the same side of the window can be
    // replaced by a line from its first point to its last: the outline between them lies out there as well, and nothing that is cut to the
    // window can show it. So the points inside a run go, side by side (a run is found among the points the other sides left). The ends of a
    // line are never dropped. (This is so only because the window's sides are the box's: with the map turned at some other angle a run that is
    // beyond a side of the box need not be beyond a side of the window, and the line between its ends could cut across the window. Then nothing is
    // dropped.)
    void mark_kept(const std::vector<int32_t>& coordinates, bool closed) {
        const size_t n = coordinates.size() / 2;
        keep_.assign(n, 1);
        if (!reduce_ || n < 3) return;
        side_.resize(n);
        for (size_t i = 0; i < n; i++) side_[i] = (unsigned char)sides_of(coordinates[2 * i], coordinates[2 * i + 1], units_);
        for (const unsigned char bit : {1, 2, 4, 8}) {
            order_.clear();
            for (size_t i = 0; i < n; i++)
                if (keep_[i]) order_.push_back(i);
            const size_t m = order_.size();
            if (m < 3) continue;
            size_t start = 0;                                  // a ring is walked from a point that is not beyond this side, so that no run wraps round
            if (closed) {
                while (start < m && (side_[order_[start]] & bit)) start++;
                if (start == m) continue;
            }
            size_t count = 0;
            while (count < m) {
                if (!(side_[order_[(start + count) % m]] & bit)) { count++; continue; }
                const size_t run_start = count;
                while (count < m && (side_[order_[(start + count) % m]] & bit)) count++;
                for (size_t k = run_start + 1; k + 1 < count; k++) keep_[order_[(start + k) % m]] = 0;
            }
        }
    }

    void add_line(MapStyle style, const std::vector<Vec2>& chain) {
        if (chain.size() < 2) return;
        const std::vector<Vec2> simple = simplify_open(chain, tolerance_);
        pieces_.clear();
        clip_polyline(simple, box_, pieces_);
        for (std::vector<Vec2>& piece : pieces_) out_.lines.push_back({style, std::move(piece)});
    }

    void add_fill(const std::vector<Vec2>& polygon, bool land) {
        if (out_.fills.empty() || out_.fills.back().land != land || out_.fills.back().vertices.size() + polygon.size() > MAX_FILL_VERTICES) {
            out_.fills.emplace_back();
            out_.fills.back().land = land;
        }
        MapFill& fill = out_.fills.back();
        const uint32_t offset = (uint32_t)fill.vertices.size();
        if (triangulate(polygon, fill.indices, offset)) fill.vertices.insert(fill.vertices.end(), polygon.begin(), polygon.end());
    }

    const View& view_;
    double tolerance_;
    MapGeometry& out_;
    bool reduce_;
    Rect box_;
    GeoBox screen_;
    GeoBox units_;                                    // screen_ in the units the map's coordinates are in
    std::vector<char> keep_;
    std::vector<unsigned char> side_;
    std::vector<size_t> order_;
    std::vector<Vec2> points_;
    std::vector<std::vector<Vec2>> pieces_;
};

}  // namespace

size_t MapGeometry::vertex_count() const {
    size_t n = 0;
    for (const MapFill& f : fills) n += f.vertices.size();
    return n;
}

size_t MapGeometry::point_count() const {
    size_t n = 0;
    for (const MapStroke& l : lines) n += l.points.size();
    return n;
}

MapGeometry build_map_geometry(const BaseMap& map, const View& view, double tolerance, bool reduce_outside) {
    MapGeometry out;
    if (view.cols() <= 0 || view.rows() <= 0) return out;
    out.detail = choose_detail(map, view);
    if (out.detail < 0) return out;                                   // no map for this view
    Builder b(view, tolerance, out, reduce_outside);
    if (const MapLayer* layer = find_layer(map, LayerKind::Land, out.detail)) b.fill_polygons(*layer, true);
    if (const MapLayer* layer = find_layer(map, LayerKind::Lake, out.detail)) b.fill_polygons(*layer, false);

    // lowest first, so what is drawn later is on top: rivers, roads, highways, the coast, state borders, country borders
    if (const MapLayer* layer = find_layer(map, LayerKind::River, out.detail)) b.lines(*layer, MapStyle::River);
    if (view.zoom_km() < ROADS_BELOW_KM)
        if (const MapLayer* layer = find_layer(map, LayerKind::Road, DETAIL_LEVELS - 1)) b.lines(*layer, MapStyle::Road);
    if (view.zoom_km() < HIGHWAYS_BELOW_KM)
        if (const MapLayer* layer = find_layer(map, LayerKind::Highway, DETAIL_LEVELS - 1)) b.lines(*layer, MapStyle::Highway);
    if (const MapLayer* layer = find_layer(map, LayerKind::Land, out.detail)) b.outlines(*layer, MapStyle::Coast);
    if (const MapLayer* layer = find_layer(map, LayerKind::Lake, out.detail)) b.outlines(*layer, MapStyle::Coast);
    if (const MapLayer* layer = find_layer(map, LayerKind::State, out.detail)) b.lines(*layer, MapStyle::State);
    if (const MapLayer* layer = find_layer(map, LayerKind::Country, out.detail)) b.lines(*layer, MapStyle::Country);
    return out;
}

}  // namespace imw
