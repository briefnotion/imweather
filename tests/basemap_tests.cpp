// Tests for the base map: its file format, the ring simplifier, the level of detail for a zoom,
// and the real map file in data/.
#include <algorithm>
#include <chrono>
#include <random>
#include <string>

#include "check.h"

#include "../src/basemap.h"
#include "../src/map_detail.h"

#ifndef IMW_DATA_DIR
#error "IMW_DATA_DIR must name the data folder"
#endif

namespace {

using imw::BaseMap;
using imw::GeoBox;
using imw::GeoPoint;
using imw::LayerKind;
using imw::MapLayer;
using imw::MapPolygon;

std::vector<int32_t> square(double south, double west, double north, double east) {
    auto u = [](double d) { return (int32_t)std::lround(d * imw::MAP_UNITS_PER_DEGREE); };
    return {u(west), u(south), u(east), u(south), u(east), u(north), u(west), u(north)};
}

MapPolygon polygon_of(std::vector<std::vector<int32_t>> rings) {
    MapPolygon p;
    p.rings = std::move(rings);
    const std::vector<int32_t>& o = p.rings[0];
    double south = 90, north = -90, west = 180, east = -180;
    for (size_t i = 0; i < o.size(); i += 2) {
        west = std::min(west, o[i] / imw::MAP_UNITS_PER_DEGREE); east = std::max(east, o[i] / imw::MAP_UNITS_PER_DEGREE);
        south = std::min(south, o[i + 1] / imw::MAP_UNITS_PER_DEGREE); north = std::max(north, o[i + 1] / imw::MAP_UNITS_PER_DEGREE);
    }
    p.box = {south, west, north, east};
    return p;
}

std::vector<int32_t> line_of(std::vector<std::pair<double, double>> lon_lat) {
    std::vector<int32_t> pts;
    for (auto& p : lon_lat) {
        pts.push_back((int32_t)std::lround(p.first * imw::MAP_UNITS_PER_DEGREE));
        pts.push_back((int32_t)std::lround(p.second * imw::MAP_UNITS_PER_DEGREE));
    }
    return pts;
}

imw::MapLine map_line(std::vector<std::pair<double, double>> lon_lat) {
    imw::MapLine l;
    l.points = line_of(lon_lat);
    double south = 90, north = -90, west = 180, east = -180;
    for (auto& p : lon_lat) {
        west = std::min(west, p.first); east = std::max(east, p.first);
        south = std::min(south, p.second); north = std::max(north, p.second);
    }
    l.box = {south, west, north, east};
    return l;
}

MapLayer lines_of(LayerKind kind, int detail, GeoBox coverage, std::vector<imw::MapLine> lines) {
    MapLayer l;
    l.kind = kind; l.detail = detail; l.coverage = coverage; l.lines = std::move(lines);
    return l;
}

MapLayer layer_of(LayerKind kind, int detail, GeoBox coverage, std::vector<MapPolygon> polygons) {
    MapLayer l;
    l.kind = kind; l.detail = detail; l.coverage = coverage; l.polygons = std::move(polygons);
    return l;
}

const GeoBox WORLD{-90, -180, 90, 180};

imw::View make_view(double lat, double lon, double km, int cols = 100, int rows = 40) {
    imw::View v;
    v.set_cell_aspect(2.0);
    v.set_centre({lat, lon});
    v.set_zoom_km(km);
    v.set_size(cols, rows);
    return v;
}

// ---- the file

void file_tests() {
    BaseMap map;
    map.layers.push_back(layer_of(LayerKind::Land, 0, WORLD, {polygon_of({square(10, 20, 30, 40), square(15, 25, 20, 30)})}));
    map.layers.push_back(layer_of(LayerKind::Lake, 2, GeoBox{5, -170, 75, -50}, {polygon_of({square(-1.5, -2.5, 3.25, 4.75)})}));
    map.layers.push_back(lines_of(LayerKind::River, 1, WORLD, {map_line({{0, 0}, {1.5, 2.25}, {3, 1}}), map_line({{-5, -5}, {-6, -7}})}));
    map.layers.push_back(lines_of(LayerKind::Country, 2, WORLD, {}));
    map.layers.push_back(lines_of(LayerKind::Highway, 2, GeoBox{5, -170, 75, -50}, {map_line({{-100, 40}, {-99, 41}})}));
    map.layers.push_back(lines_of(LayerKind::Road, 2, GeoBox{5, -170, 75, -50}, {}));
    map.places.push_back({-9712345, 3769000, 389965, "Wichita"});
    map.places.push_back({-12233000, 4760000, 737015, "Seattle"});
    map.places.push_back({100, -200, 0, ""});
    const std::string bytes = imw::write_basemap(map);

    BaseMap back;
    std::string error;
    CHECK(imw::read_basemap((const uint8_t*)bytes.data(), bytes.size(), back, error));
    CHECK(back.layers.size() == 6);
    CHECK(back.layers[4].kind == LayerKind::Highway && back.layers[4].lines.size() == 1);
    CHECK(back.layers[5].kind == LayerKind::Road && back.layers[5].lines.empty());
    CHECK(back.layers[2].kind == LayerKind::River && back.layers[2].lines.size() == 2);
    CHECK(back.layers[2].lines[0].points == map.layers[2].lines[0].points);
    CHECK_NEAR(back.layers[2].lines[0].box.north, 2.25, 1e-9);
    CHECK(back.layers[3].kind == LayerKind::Country && back.layers[3].lines.empty());
    CHECK(back.places.size() == 3);
    CHECK(back.places[0].name == "Wichita" && back.places[0].lon == -9712345 && back.places[0].lat == 3769000);
    CHECK(back.places[1].population == 737015 && back.places[2].name.empty() && back.places[2].lat == -200);
    CHECK(back.layers[0].kind == LayerKind::Land && back.layers[0].detail == 0);
    CHECK(back.layers[1].kind == LayerKind::Lake && back.layers[1].detail == 2);
    CHECK_NEAR(back.layers[1].coverage.west, -170, 1e-9);
    CHECK(back.layers[0].polygons[0].rings.size() == 2);
    CHECK(back.layers[0].polygons[0].rings[1] == map.layers[0].polygons[0].rings[1]);
    CHECK_NEAR(back.layers[1].polygons[0].box.south, -1.5, 1e-9);
    CHECK(imw::write_basemap(back) == bytes);                    // and writes the same bytes again

    // every shortened file is refused; a wrong signature too
    for (size_t length = 0; length < bytes.size(); length++) {
        BaseMap m;
        CHECK(!imw::read_basemap((const uint8_t*)bytes.data(), length, m, error));
        CHECK(m.layers.empty());
    }
    std::string wrong = bytes;
    wrong[0] = 'X';
    CHECK(!imw::read_basemap((const uint8_t*)wrong.data(), wrong.size(), back, error) && error.find("not a base map") != std::string::npos);

    // damaged files never crash (counts that cannot be true are refused before any memory is used)
    std::mt19937 rng(11);
    int refused = 0;
    for (int round = 0; round < 5000; round++) {
        std::string damaged = bytes;
        for (int k = 0; k < 1 + (int)(rng() % 3); k++) damaged[8 + rng() % (damaged.size() - 8)] = (char)(rng() % 256);
        BaseMap m;
        if (!imw::read_basemap((const uint8_t*)damaged.data(), damaged.size(), m, error)) refused++;
    }
    CHECK(refused > 500);
    std::string huge = bytes;                                    // a polygon count of four billion
    for (int i = 0; i < 4; i++) huge[8 + 4 + 4 + 16 + i] = (char)0xFF;
    CHECK(!imw::read_basemap((const uint8_t*)huge.data(), huge.size(), back, error));

    CHECK(!imw::load_basemap("/no/such/file.bin", back, error) && error.find("cannot open") != std::string::npos);
    CHECK(imw::find_basemap_file("/no/such/file.bin").empty());
}

void simplify_tests() {
    // a square with extra points along its sides loses them
    std::vector<int32_t> ring;
    auto add = [&](double lon, double lat) {
        ring.push_back((int32_t)std::lround(lon * imw::MAP_UNITS_PER_DEGREE));
        ring.push_back((int32_t)std::lround(lat * imw::MAP_UNITS_PER_DEGREE));
    };
    for (int i = 0; i < 10; i++) add(i, 0);
    for (int i = 0; i < 10; i++) add(10, i);
    for (int i = 10; i > 0; i--) add(i, 10);
    for (int i = 10; i > 0; i--) add(0, i);
    const std::vector<int32_t> simple = imw::simplify_ring(ring, 0.01);
    CHECK(simple.size() == 8);
    // with no tolerance nothing changes; too small a ring is dropped
    CHECK(imw::simplify_ring(ring, 0) == ring);
    CHECK(imw::simplify_ring({0, 0, 5, 5}, 0.1).empty());

    // a wavy circle: no removed point is further than the tolerance from the simplified outline
    std::vector<int32_t> wavy;
    for (int i = 0; i < 720; i++) {
        const double a = i * 3.14159265358979 / 360, r = 5 + 0.05 * std::sin(i * 0.7);
        wavy.push_back((int32_t)std::lround(r * std::cos(a) * imw::MAP_UNITS_PER_DEGREE));
        wavy.push_back((int32_t)std::lround(r * std::sin(a) * imw::MAP_UNITS_PER_DEGREE));
    }
    const double tolerance = 0.02;
    const std::vector<int32_t> fewer = imw::simplify_ring(wavy, tolerance);
    CHECK(fewer.size() < wavy.size() / 2 && fewer.size() >= 12);
    const size_t m = fewer.size() / 2;
    double worst = 0;
    for (size_t i = 0; i < wavy.size(); i += 2) {
        double best = 1e18;
        for (size_t k = 0; k < m; k++) {                         // distance to each segment of the result
            const double ax = fewer[2 * k], ay = fewer[2 * k + 1], bx = fewer[2 * ((k + 1) % m)], by = fewer[2 * ((k + 1) % m) + 1];
            const double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
            double t = l2 == 0 ? 0 : ((wavy[i] - ax) * dx + (wavy[i + 1] - ay) * dy) / l2;
            t = std::min(std::max(t, 0.0), 1.0);
            best = std::min(best, std::hypot(wavy[i] - (ax + t * dx), wavy[i + 1] - (ay + t * dy)));
        }
        worst = std::max(worst, best);
    }
    CHECK(worst <= tolerance * imw::MAP_UNITS_PER_DEGREE * 1.001);
}

void simplify_line_tests() {
    // a straight line with many points keeps only its two ends
    std::vector<std::pair<double, double>> straight;
    for (int i = 0; i <= 50; i++) straight.push_back({i * 0.1, i * 0.05});
    const std::vector<int32_t> two = imw::simplify_line(line_of(straight), 0.001);
    CHECK(two.size() == 4);
    CHECK(two[0] == 0 && two[2] == (int32_t)std::lround(5.0 * imw::MAP_UNITS_PER_DEGREE));
    // a bend is kept
    const std::vector<int32_t> bent = imw::simplify_line(line_of({{0, 0}, {1, 0}, {2, 0}, {3, 0}, {3, 1}, {3, 2}, {3, 3}}), 0.01);
    CHECK(bent.size() == 6);                                  // the two ends and the corner
    // with no tolerance nothing changes; fewer than two points is nothing
    CHECK(imw::simplify_line(line_of({{0, 0}, {1, 1}, {2, 0}}), 0) == line_of({{0, 0}, {1, 1}, {2, 0}}));
    CHECK(imw::simplify_line(line_of({{0, 0}}), 0.1).empty());
    // no point of a wavy line is further from the result than the tolerance, and the ends stay
    std::vector<std::pair<double, double>> wavy;
    for (int i = 0; i <= 400; i++) wavy.push_back({i * 0.02, std::sin(i * 0.05) * 0.5 + 0.01 * std::sin(i * 1.3)});
    const double tolerance = 0.03;
    const std::vector<int32_t> fewer = imw::simplify_line(line_of(wavy), tolerance);
    const std::vector<int32_t> original = line_of(wavy);
    CHECK(fewer.size() < original.size() / 2 && fewer.size() >= 8);
    CHECK(fewer[0] == original[0] && fewer[fewer.size() - 2] == original[original.size() - 2]);
    double worst = 0;
    for (size_t i = 0; i < original.size(); i += 2) {
        double best = 1e18;
        for (size_t k = 0; k + 3 < fewer.size(); k += 2) {
            const double ax = fewer[k], ay = fewer[k + 1], bx = fewer[k + 2], by = fewer[k + 3];
            const double dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
            double t = l2 == 0 ? 0 : ((original[i] - ax) * dx + (original[i + 1] - ay) * dy) / l2;
            t = std::min(std::max(t, 0.0), 1.0);
            best = std::min(best, std::hypot(original[i] - (ax + t * dx), original[i + 1] - (ay + t * dy)));
        }
        worst = std::max(worst, best);
    }
    CHECK(worst <= tolerance * imw::MAP_UNITS_PER_DEGREE * 1.001);
}

// ---- the level of detail

void detail_tests() {
    // three levels; the finest covers only a box
    BaseMap map;
    const GeoBox fine_box{20, -130, 55, -60};
    map.layers.push_back(layer_of(LayerKind::Land, 0, WORLD, {polygon_of({square(-1, -1, 1, 1)})}));
    map.layers.push_back(layer_of(LayerKind::Land, 1, WORLD, {polygon_of({square(-1, -1, 1, 1)})}));
    map.layers.push_back(layer_of(LayerKind::Land, 2, fine_box, {polygon_of({square(30, -100, 31, -99)})}));
    // zoom picks the level
    CHECK(imw::choose_detail(map, make_view(35, -95, 3000)) == 0);
    CHECK(imw::choose_detail(map, make_view(35, -95, 1500)) == 0);       // at the limit: still the coarse level
    CHECK(imw::choose_detail(map, make_view(35, -95, 1499)) == 1);
    CHECK(imw::choose_detail(map, make_view(35, -95, 300)) == 1);
    CHECK(imw::choose_detail(map, make_view(35, -95, 199)) == 2);
    CHECK(imw::choose_detail(map, make_view(35, -95, 5)) == 2);
    // outside the fine layer's area a close view falls back to the next level
    CHECK(imw::choose_detail(map, make_view(-20, 100, 20)) == 1);
    CHECK(imw::choose_detail(map, make_view(56, -95, 20)) == 1);       // a view that is partly outside
    CHECK(imw::choose_detail(map, make_view(55.1, -95, 400)) == 1);
    // no land layers at all
    BaseMap none;
    none.layers.push_back(layer_of(LayerKind::Lake, 2, WORLD, {}));
    CHECK(imw::choose_detail(none, make_view(35, -95, 20)) == -1);
}

// ---- real places on the real file

void real_tests() {
    BaseMap map;
    std::string error;
    const std::string path = imw::find_basemap_file(std::string(IMW_DATA_DIR) + "/basemap.bin");
    CHECK(!path.empty());
    if (path.empty() || !imw::load_basemap(path, map, error)) { std::printf("  %s\n", error.c_str()); CHECK(false); return; }
    CHECK(map.places.size() > 2000);                            // cities too
    CHECK(map.layers.size() == 17);                          // five layers at each of three levels, and two kinds of road

    // the level in use follows the zoom
    CHECK(imw::choose_detail(map, make_view(39, -97, 3000)) == 0);
    CHECK(imw::choose_detail(map, make_view(39, -97, 600)) == 1);
    CHECK(imw::choose_detail(map, make_view(39, -97, 60)) == 2);
    CHECK(imw::choose_detail(map, make_view(50, 10, 60)) == 1);        // Europe: the fine level covers North America only
}

}  // namespace

int main() {
    file_tests();
    simplify_tests();
    simplify_line_tests();
    detail_tests();
    real_tests();
    if (failures == 0) std::printf("all base map tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures;
}
