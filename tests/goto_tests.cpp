// Tests for the go-to box: matching city names and going to the one chosen, or to typed coordinates.
#include <algorithm>
#include <cctype>
#include <random>
#include <string>
#include <vector>

#include "check.h"

#include "../src/goto_search.h"

#ifndef IMW_DATA_DIR
#error "IMW_DATA_DIR must name the data folder"
#endif

namespace {

imw::View make_view(double lat, double lon, double km) {
    imw::View view;
    view.set_centre({lat, lon});
    view.set_zoom_km(km);
    view.set_size(100, 30);
    return view;
}

void match_tests(const imw::BaseMap& map) {
    auto names = [&](const std::string& typed) {
        std::vector<std::string> out;
        for (const imw::MapPlace* p : imw::match_places(map, typed)) out.push_back(p->name);
        return out;
    };
    CHECK(names("wichita").size() >= 1 && names("wichita")[0] == "Wichita");
    CHECK(names("WICHITA")[0] == "Wichita");                         // case does not matter
    CHECK(names("  wichita  ")[0] == "Wichita");                     // nor spaces round it
    CHECK(names("Wich")[0] == "Wichita");                            // a start is enough
    CHECK(names("new york")[0] == "New York");
    CHECK(names("").empty() && names("   ").empty());
    CHECK(names("zzzzqqq").empty());
    // starting with it comes before merely containing it, and the biggest comes first
    {
        const std::vector<std::string> n = names("sea");
        CHECK(!n.empty() && n[0] == "Seattle");
        const std::vector<const imw::MapPlace*> m = imw::match_places(map, "ton");
        bool seen_containing = false;
        uint32_t last_start = 0xFFFFFFFF, last_contain = 0xFFFFFFFF;
        for (const imw::MapPlace* p : m) {
            const bool starts = p->name.size() >= 3 && (p->name[0] | 32) == 't' && (p->name[1] | 32) == 'o' && (p->name[2] | 32) == 'n';
            if (!starts) seen_containing = true;
            CHECK(!(starts && seen_containing));                     // no start-match after a contains-match
            if (starts) { CHECK(p->population <= last_start); last_start = p->population; }
            else { CHECK(p->population <= last_contain); last_contain = p->population; }
        }
    }
    // whenever some name starts with what was typed, the first match is one of those
    for (const char* typed : {"ton", "san", "mon", "port", "lake", "el "}) {
        bool any_starts = false;
        const std::string t = typed;
        for (const imw::MapPlace& p : map.places) {
            std::string low = p.name;
            for (char& c : low) c = (char)std::tolower((unsigned char)c);
            if (low.compare(0, t.size(), t) == 0) any_starts = true;
        }
        const std::vector<const imw::MapPlace*> m = imw::match_places(map, t);
        CHECK(!any_starts || (!m.empty() && m[0]->name.size() >= t.size() && [&] {
            std::string low = m[0]->name;
            for (char& c : low) c = (char)std::tolower((unsigned char)c);
            return low.compare(0, t.size(), t) == 0;
        }()));
    }
    // several places of one name are all there, with the biggest first
    {
        const std::vector<const imw::MapPlace*> m = imw::match_places(map, "portland");
        CHECK(m.size() >= 2);
        if (m.size() >= 2) CHECK(m[0]->population >= m[1]->population);
    }
    CHECK(imw::match_places(map, "a", 3).size() == 3);
    CHECK(imw::match_places(map, "a").size() == imw::MAX_SUGGESTIONS);
}

void goto_tests(const imw::BaseMap& map) {
    auto go = [&](imw::View& view, const std::string& typed, int choose = 0) {
        const std::vector<imw::Suggestion> found = imw::suggestions(map, nullptr, typed);
        std::string why;
        const imw::Suggestion* chosen = (int)found.size() > choose ? &found[(size_t)choose] : nullptr;
        return imw::goto_place(view, typed, chosen, why);
    };
    // the best match
    {
        imw::View view = make_view(40, -100, 80);
        CHECK(!go(view, "Wichitax"));                                // no match: nothing to go to, and the view is left alone
        CHECK(view.centre().lat == 40);
        CHECK(go(view, "Wichita"));
        CHECK_NEAR(view.centre().lat, 37.69, 0.1);
        CHECK_NEAR(view.centre().lon, -97.34, 0.1);
        CHECK_NEAR(view.zoom_km(), 80, 1e-9);                         // a close view keeps its zoom
        std::string why;
        CHECK(!imw::goto_place(view, "", nullptr, why) && !why.empty());
    }
    // from far out a jump zooms in
    {
        imw::View view = make_view(40, -100, 3000);
        CHECK(go(view, "denver"));
        CHECK_NEAR(view.centre().lat, 39.7, 0.2);
        CHECK_NEAR(view.zoom_km(), imw::ZOOM_ON_JUMP_KM, 1e-9);
    }
    // the choice among several of one name
    {
        imw::View view = make_view(40, -100, 80);
        const auto m = imw::match_places(map, "portland");
        CHECK(m.size() >= 2);
        CHECK(go(view, "portland", 1));
        CHECK_NEAR(view.centre().lat, m[1]->lat / imw::MAP_UNITS_PER_DEGREE, 0.01);
        CHECK_NEAR(view.centre().lon, m[1]->lon / imw::MAP_UNITS_PER_DEGREE, 0.01);
    }
    // coordinates, and one of yours with its own zoom
    {
        imw::View view = make_view(40, -100, 80);
        std::string why;
        CHECK(!imw::goto_place(view, "37.5, ", nullptr, why) && !why.empty() && view.centre().lat == 40);   // not finished
        CHECK(imw::goto_place(view, "37.5, 97.25W", nullptr, why) && why.empty());
        CHECK_NEAR(view.centre().lat, 37.5, 1e-9);
        CHECK_NEAR(view.centre().lon, -97.25, 1e-9);
        const imw::Suggestion mine{"Aunt", {-5, 6}, 0, 700};
        CHECK(imw::goto_place(view, "aunt", &mine, why));
        CHECK(view.centre().lat == -5 && view.centre().lon == 6 && view.zoom_km() == 700);
    }
}

}  // namespace

int main() {
    imw::BaseMap map;
    std::string error;
    CHECK(imw::load_basemap(std::string(IMW_DATA_DIR) + "/basemap.bin", map, error));
    match_tests(map);
    goto_tests(map);
    if (failures == 0) std::printf("all go-to tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures;
}
