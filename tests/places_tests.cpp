// Tests for choosing and placing city names: which cities each zoom shows, names that never overlap or leave the window, the left
// side when there is no room on the right, and real cities on the real map file. A font of 8 x 16 pixels a letter stands in.
#include <algorithm>
#include <random>
#include <string>

#include "check.h"

#include "../src/place_labels.h"

#ifndef IMW_DATA_DIR
#error "IMW_DATA_DIR must name the data folder"
#endif

namespace {

using imw::BaseMap;
using imw::GeoPoint;
using imw::MapPlace;
using imw::PlaceLabel;
using imw::PlaceLabels;

constexpr double LETTER_W = 8, LINE_H = 16;

double width_of(const std::string& s) { return LETTER_W * (double)s.size(); }

imw::View make_view(double lat, double lon, double km, int width = 1000, int height = 700) {
    imw::View v;
    v.set_cell_aspect(1.0);
    v.set_centre({lat, lon});
    v.set_zoom_km(km);
    v.set_size(width, height);
    return v;
}

void update(PlaceLabels& labels, const imw::View& view) { labels.update(view, width_of, LINE_H); }

// a place at a pixel of a view
MapPlace place_at(const imw::View& view, double x, double y, uint32_t population, const std::string& name) {
    const GeoPoint p = view.at(x, y);
    MapPlace m;
    m.lon = (int32_t)std::lround(p.lon * imw::MAP_UNITS_PER_DEGREE);
    m.lat = (int32_t)std::lround(p.lat * imw::MAP_UNITS_PER_DEGREE);
    m.population = population;
    m.name = name;
    return m;
}

const PlaceLabel* find(const PlaceLabels& labels, const std::string& name) {
    for (const PlaceLabel& l : labels.labels()) if (l.text == name) return &l;
    return nullptr;
}

// the pixels a label takes: its dot and its name
void span(const PlaceLabel& l, double& from, double& to) {
    from = std::min(l.x, l.text_x);
    to = std::max(l.x, l.text_x + l.text_w);
}

void threshold_tests() {
    // closer views show smaller cities, never fewer
    uint32_t before = 0xFFFFFFFF;
    for (double km = 8000; km >= 1; km /= 1.2) {
        const uint32_t now = imw::min_population_for(km);
        CHECK(now <= before);
        before = now;
    }
    CHECK(imw::min_population_for(5000) == 3000000);
    CHECK(imw::min_population_for(300) == 100000);
    CHECK(imw::min_population_for(10) == 0);
}

void placing_tests() {
    const imw::View view = make_view(40, -100, 80);                  // the threshold here is 15 000
    BaseMap map;
    map.places.push_back(place_at(view, 300, 100, 2000000, "Bigtown"));
    map.places.push_back(place_at(view, 600, 500, 30000, "Smalltown"));
    map.places.push_back(place_at(view, 100, 600, 5000, "Tinyville"));         // too small for this zoom
    MapPlace off = place_at(view, 0, 0, 9000000, "Offscreen");
    off.lon += (int32_t)(20 * imw::MAP_UNITS_PER_DEGREE);                    // far to the east, outside the window
    map.places.push_back(off);
    PlaceLabels labels(map);
    update(labels, view);

    CHECK(labels.labels().size() == 2);
    const PlaceLabel* big = find(labels, "Bigtown");
    const PlaceLabel* small = find(labels, "Smalltown");
    CHECK(big && small && !find(labels, "Tinyville") && !find(labels, "Offscreen"));
    CHECK_NEAR(big->x, 300, 0.05);                                       // (places are kept to 1e-5 degrees)
    CHECK_NEAR(big->y, 100, 0.05);
    CHECK(big->text_x > big->x && big->text_x - big->x < 12);                  // the name to the right of the dot, a gap between
    CHECK_NEAR(big->text_w, 7 * LETTER_W, 1e-9);
    CHECK(labels.labels()[0].text == "Bigtown");                              // the biggest first

    // a place that falls under the name of a bigger one on its line gets no name of its own (not
    // on the right, where it would run into it, and not on the left, where the dot is covered)
    BaseMap crowded;
    crowded.places.push_back(place_at(view, 410, 300, 100000, "Smaller"));
    crowded.places.push_back(place_at(view, 380, 300, 500000, "Larger"));
    PlaceLabels c(crowded);
    update(c, view);
    CHECK(c.labels().size() == 1 && c.labels()[0].text == "Larger");
    // on another line they both fit; and on the same line with room between them, the smaller goes on the left
    BaseMap apart;
    apart.places.push_back(place_at(view, 410, 330, 100000, "Smaller"));
    apart.places.push_back(place_at(view, 380, 300, 500000, "Larger"));
    PlaceLabels a(apart);
    update(a, view);
    CHECK(a.labels().size() == 2);
    BaseMap left;
    left.places.push_back(place_at(view, 250, 300, 100000, "Smaller"));
    left.places.push_back(place_at(view, 280, 300, 500000, "Larger"));
    PlaceLabels lf(left);
    update(lf, view);
    CHECK(lf.labels().size() == 2);
    CHECK(find(lf, "Smaller") && find(lf, "Smaller")->text_x + find(lf, "Smaller")->text_w < 250);        // to the left of its dot

    // near the right edge the name goes on the left of the dot
    BaseMap edge;
    edge.places.push_back(place_at(view, 960, 80, 400000, "Edgeville"));
    PlaceLabels e(edge);
    update(e, view);
    CHECK(e.labels().size() == 1);
    CHECK(e.labels()[0].text_x + e.labels()[0].text_w < 960 && e.labels()[0].text_x >= 0);
    // and when it fits on neither side it is left out
    BaseMap narrow;
    const imw::View small_view = make_view(40, -100, 80, 200, 100);
    narrow.places.push_back(place_at(small_view, 100, 50, 400000, "A very long town name indeed"));
    PlaceLabels n(narrow);
    update(n, small_view);
    CHECK(n.labels().empty());

    // names are cut to a sensible length
    BaseMap longname;
    longname.places.push_back(place_at(view, 200, 200, 400000, std::string(60, 'x')));
    PlaceLabels l(longname);
    update(l, view);
    CHECK(l.labels().size() == 1 && (int)l.labels()[0].text.size() == imw::MAX_NAME_LENGTH);

    // moving the view moves the labels, and the same view gives the same labels
    imw::View moved = view;
    moved.pan_cells(100, 0);
    update(labels, moved);
    CHECK(find(labels, "Bigtown") && std::fabs(find(labels, "Bigtown")->x - 200) < 1);
    update(labels, moved);
    CHECK(labels.labels().size() == 2);
}

void real_tests() {
    BaseMap map;
    std::string error;
    CHECK(imw::load_basemap(std::string(IMW_DATA_DIR) + "/basemap.bin", map, error));
    CHECK(map.places.size() > 2000);

    struct Case { const char* name; double lat, lon, km; };
    const Case cases[] = {
        {"Seattle", 47.6, -122.3, 100}, {"Wichita", 37.69, -97.34, 200}, {"Chicago", 41.9, -87.6, 1800},
        {"Denver", 39.74, -105.0, 600}, {"Houston", 29.76, -95.37, 300}, {"Miami", 25.77, -80.19, 150},
        {"Chicago", 39.0, -97.0, 4500}, {"Los Angeles", 34.05, -118.25, 400},
    };
    for (const Case& c : cases) {
        PlaceLabels labels(map);
        update(labels, make_view(c.lat, c.lon, c.km, 1000, 700));
        if (!find(labels, c.name)) std::printf("  %s not shown at %.0f km\n", c.name, c.km);
        CHECK(find(labels, c.name) != nullptr);
    }
    // a world view shows only the biggest cities
    {
        PlaceLabels labels(map);
        update(labels, make_view(39, -97, 6000, 1000, 700));
        CHECK(labels.labels().size() >= 3);
        for (const PlaceLabel& l : labels.labels()) CHECK(l.population >= 3000000);
    }
    // in any view: inside the window, names apart, biggest first, no more than the limit, plain ASCII
    std::mt19937 rng(2026);
    int shown = 0;
    for (int round = 0; round < 80; round++) {
        const double lat = 25 + (rng() % 2500) / 100.0, lon = -125 + (rng() % 6500) / 100.0;
        const double km = std::exp(std::log(5.0) + (std::log(6000.0) - std::log(5.0)) * (rng() % 1000) / 1000.0);
        const int width = 500 + (int)(rng() % 1200), height = 400 + (int)(rng() % 700);
        imw::View view = make_view(lat, lon, km, width, height);
        if (rng() % 4 == 0) view.set_heading((double)(rng() % 360));
        PlaceLabels labels(map);
        update(labels, view);
        const std::vector<PlaceLabel>& list = labels.labels();
        CHECK(list.size() <= std::max<size_t>(5, (size_t)((double)width * height / 19000)));
        shown += (int)list.size();
        for (size_t i = 0; i < list.size(); i++) {
            const PlaceLabel& l = list[i];
            double from, to;
            span(l, from, to);
            CHECK(l.y >= LINE_H / 2 && l.y <= height - LINE_H / 2 && from >= 0 && to <= width);
            CHECK(l.population >= imw::min_population_for(km));
            if (i > 0) CHECK(l.population <= list[i - 1].population);
            for (char ch : l.text) CHECK(ch >= 32 && ch < 127);
            for (size_t k = i + 1; k < list.size(); k++) {
                double f2, t2;
                span(list[k], f2, t2);
                const bool apart_across = t2 + 1 < from || f2 - 1 > to;
                const bool apart_down = std::fabs(list[k].y - l.y) >= LINE_H;
                CHECK(apart_across || apart_down);                       // no two names run into each other
            }
        }
    }
    std::printf("  %d names shown in 80 random views\n", shown);
    CHECK(shown > 100);
}

}  // namespace

int main() {
    threshold_tests();
    placing_tests();
    real_tests();
    if (failures == 0) std::printf("all place label tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures;
}
