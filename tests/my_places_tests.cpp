// Tests for your own places: reading typed coordinates, the file they are kept in, the draft for saving and
// changing one, and finding them with the go-to box.
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "check.h"

#include "../src/coords.h"
#include "../src/goto_search.h"
#include "../src/my_places.h"
#include "../src/commands.h"
#include "../src/place_draft.h"

namespace {

using imw::GeoPoint;
using imw::MyPlace;

imw::View make_view(double lat, double lon, double km) {
    imw::View view;
    view.set_centre({lat, lon});
    view.set_zoom_km(km);
    view.set_size(100, 30);
    return view;
}

std::string slurp(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

void coordinate_tests() {
    std::string why;
    GeoPoint p;
    // every way of writing the same place
    for (const char* text : {"37.69, -97.34", "37.69 -97.34", "37.69,-97.34", "  37.69 ,  -97.34  ", "+37.69, -97.34",
                             "37.69N 97.34W", "37.69n, 97.34w", "N37.69 W97.34", "N 37.69, W 97.34", "97.34W 37.69N",
                             "W97.34, N37.69", "37.69 N 97.34 W", "37.69N97.34W", "37.69, 97.34W", "37.69N, -97.34"}) {
        p = GeoPoint{0, 0};
        const bool ok = imw::parse_lat_lon(text, p, why);
        CHECK(ok);
        if (!ok) std::printf("  refused '%s': %s\n", text, why.c_str());
        CHECK_NEAR(p.lat, 37.69, 1e-9);
        CHECK_NEAR(p.lon, -97.34, 1e-9);
    }
    CHECK(imw::parse_lat_lon("33.9S 151.2E", p, why) && p.lat == -33.9 && p.lon == 151.2);
    CHECK(imw::parse_lat_lon("-33.9 151.2", p, why) && p.lat == -33.9 && p.lon == 151.2);
    CHECK(imw::parse_lat_lon("90 180", p, why) && p.lat == 90 && p.lon == 180);
    CHECK(imw::parse_lat_lon(".5 -.5", p, why) && p.lat == 0.5 && p.lon == -0.5);
    // refused, with a reason, and the result left alone
    for (const char* text : {"", "37.69", "37.69,", "37.69, -97.34, 5", "37,69 -97,34", "-97.34W 37.69N", "37.69N -97.34W",
                             "37.69N 97.34N", "97E 37W", "91 0", "0 181", "-90.5 0", "37..7 97", "abc", "N W", "37.69-97.34",
                             "37.69 -97.34x", "1e5 2", "- 37 97", "nan 5"}) {
        p = GeoPoint{1, 2};
        why.clear();
        const bool ok = imw::parse_lat_lon(text, p, why);
        CHECK(!ok);
        if (ok) std::printf("  accepted '%s' as %f %f\n", text, p.lat, p.lon);
        CHECK(!why.empty() && p.lat == 1 && p.lon == 2);
    }
    // one at a time, for the card's fields
    double v = 0;
    CHECK(imw::parse_degrees("37.5", true, v, why) && v == 37.5);
    CHECK(imw::parse_degrees("37.5S", true, v, why) && v == -37.5);
    CHECK(imw::parse_degrees(" W97.25 ", false, v, why) && v == -97.25);
    CHECK(imw::parse_degrees("-97.25", false, v, why) && v == -97.25);
    CHECK(!imw::parse_degrees("97.25W", true, v, why) && !imw::parse_degrees("37N", false, v, why));
    CHECK(!imw::parse_degrees("91", true, v, why) && imw::parse_degrees("91", false, v, why));
    CHECK(!imw::parse_degrees("", true, v, why) && !imw::parse_degrees("37 40", true, v, why) && !imw::parse_degrees("-30N", true, v, why));
    // what counts as the start of coordinates, and what is still a name
    for (const char* text : {"3", "-9", "+1", ".5", "N30", "n 30", "W-9", "  30"}) CHECK(imw::looks_like_coordinates(text));
    for (const char* text : {"", "n", "ne", "new york", "Wichita", "south bend", "E", "west 5th"}) CHECK(!imw::looks_like_coordinates(text));
    // noise never gets through as something out of range
    std::mt19937 rng(5);
    const std::string letters = "0123456789 .,-+NSEWx";
    for (int i = 0; i < 20000; i++) {
        std::string text;
        for (int n = (int)(rng() % 20); n > 0; n--) text += letters[rng() % letters.size()];
        GeoPoint q{0, 0};
        if (imw::parse_lat_lon(text, q, why)) CHECK(std::fabs(q.lat) <= 90 && std::fabs(q.lon) <= 180);
    }
}

void store_tests(const std::string& folder) {
    CHECK(imw::places_path("built-in defaults") == "places.json");
    CHECK(imw::places_path("settings.json") == "places.json");
    CHECK(imw::places_path("/a/b/settings.json") == "/a/b/places.json");
    CHECK(imw::places_path("dir/mine.json") == "dir/places.json");

    const std::string path = folder + "/places.json";
    std::remove(path.c_str());
    std::string why;
    {
        imw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().empty() && why.empty());        // no file: no places, no problem
        CHECK(places.add({"Home", {37.5, -97.25}, 42}, why));
        CHECK(places.add({"Work \"two\"", {-33.9, 151.2}, 500}, why));
        CHECK(places.all().size() == 2);
        CHECK(!places.replace(2, {"x", {0, 0}, 1}, why) && !places.replace(-1, {"x", {0, 0}, 1}, why) && !places.remove(2, why));
    }
    {
        imw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().size() == 2);
        if (places.all().size() == 2) {
            const MyPlace& home = places.all()[0];
            CHECK(home.name == "Home" && home.at.lat == 37.5 && home.at.lon == -97.25 && home.zoom_km == 42);
            CHECK(places.all()[1].name == "Work \"two\"");
        }
        CHECK(places.replace(0, {"House", {38, -98}, 60}, why));
        CHECK(places.remove(1, why));
    }
    {
        imw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().size() == 1 && places.all()[0].name == "House" && places.all()[0].zoom_km == 60);
        CHECK(slurp(path + ".tmp").empty());
    }
    // a file that cannot be read in full is never written over
    const std::string good = R"({"name":"Kept","lat":1,"lon":2})";
    const std::string damaged[] = {"not json", "[1,2]", "{\"places\":5}", "{\"places\":[" + good + ",{\"name\":\"no lat\",\"lon\":3}]}",
                                   "{\"places\":[" + good + ",{\"name\":\"far\",\"lat\":99,\"lon\":3}]}",
                                   "{\"places\":[" + good + ",{\"name\":7,\"lat\":1,\"lon\":3}]}",
                                   "{\"places\":[" + good + ",{\"name\":\"z\",\"lat\":1,\"lon\":3,\"zoom_km\":\"a\"}]}"};
    for (const std::string& text : damaged) {
        std::ofstream(path) << text;
        imw::MyPlaces places;
        why.clear();
        CHECK(!places.load(path, why) && !why.empty());
        std::string error;
        CHECK(!places.add({"New", {1, 1}, 10}, error) && !error.empty());
        CHECK(slurp(path) == text);                                                  // untouched
        if (!places.all().empty()) CHECK(places.all().size() == 1 && places.all()[0].name == "Kept");   // what could be read is shown
        if (!places.all().empty()) CHECK(!places.remove(0, error) && places.all().size() == 1);
    }
    // a zoom out of range is brought inside it; none at all is the default
    std::ofstream(path) << R"({"places":[{"name":"a","lat":1,"lon":2,"zoom_km":1e9},{"name":"b","lat":1,"lon":2}]})";
    {
        imw::MyPlaces places;
        CHECK(places.load(path, why) && places.all().size() == 2);
        CHECK(places.all()[0].zoom_km == imw::MAX_KM_ACROSS && places.all()[1].zoom_km == 80);
    }
    // a file that cannot be written: nothing changes
    {
        std::ofstream(folder + "/blocker") << "a file, where a folder would have to be";
        imw::MyPlaces places;
        CHECK(places.load(folder + "/blocker/places.json", why));
        CHECK(!places.add({"a", {1, 1}, 10}, why) && places.all().empty());
        std::remove((folder + "/blocker").c_str());
        imw::MyPlaces never_loaded;
        CHECK(!never_loaded.add({"a", {1, 1}, 10}, why));
    }
    // a folder that is not there yet is made when the first place is saved
    {
        imw::MyPlaces places;
        const std::string deep = folder + "/new/config/places.json";
        CHECK(places.load(deep, why) && places.add({"First", {1, 2}, 30}, why));
        imw::MyPlaces again;
        CHECK(again.load(deep, why) && again.all().size() == 1 && again.all()[0].name == "First");
        std::remove(deep.c_str());
        rmdir((folder + "/new/config").c_str());
        rmdir((folder + "/new").c_str());
    }
    // the terminal version's file is read when there is none of our own, and is never written
    {
        const std::string theirs = folder + "/theirs.json", ours = folder + "/ours.json";
        std::ofstream(theirs) << R"({"places":[{"name":"Old friend","lat":3,"lon":4,"zoom_km":25}]})";
        const std::string before = slurp(theirs);
        imw::MyPlaces places;
        CHECK(places.load(ours, why, theirs) && places.all().size() == 1 && places.all()[0].name == "Old friend");
        CHECK(places.add({"New", {5, 6}, 10}, why));
        CHECK(slurp(theirs) == before);                                              // theirs is as it was
        imw::MyPlaces next;
        CHECK(next.load(ours, why, theirs) && next.all().size() == 2);               // ours now, with both
        CHECK(places.remove(0, why) && places.remove(0, why));
        imw::MyPlaces none;
        CHECK(none.load(ours, why, theirs) && none.all().empty());                   // a file of our own, even an empty one, is not replaced by theirs
        std::remove(theirs.c_str());
        std::remove(ours.c_str());
    }
    std::remove(path.c_str());
}

void draft_tests() {
    const imw::View view = make_view(37.123456, -97.5, 64);
    MyPlace made;
    imw::PlaceDraft::Field bad = imw::PlaceDraft::NAME;
    std::string why;
    {
        imw::PlaceDraft draft = imw::new_place_draft(view);
        CHECK(draft.editing == -1 && draft.name.empty());
        CHECK(draft.lat == "37.12346" && draft.lon == "-97.50000");                    // filled in with the middle of the map
        CHECK(!imw::draft_to_place(draft, made, bad, why) && bad == imw::PlaceDraft::NAME && !why.empty());   // no name: does not save
        draft.name = "  Camp q  ";
        CHECK(imw::draft_to_place(draft, made, bad, why));
        CHECK(made.name == "Camp q" && made.zoom_km == 64);
        CHECK_NEAR(made.at.lat, 37.12346, 1e-9);
        CHECK_NEAR(made.at.lon, -97.5, 1e-9);
    }
    {
        imw::PlaceDraft draft = imw::new_place_draft(view);
        draft.name = "x";
        draft.lat = "12.5S";
        draft.lon = "200";
        CHECK(!imw::draft_to_place(draft, made, bad, why) && bad == imw::PlaceDraft::LON && !why.empty());   // taken to the field that is wrong
        draft.lon = "100E";
        CHECK(imw::draft_to_place(draft, made, bad, why));
        CHECK(made.at.lat == -12.5 && made.at.lon == 100);
        draft.lat = "abc";
        CHECK(!imw::draft_to_place(draft, made, bad, why) && bad == imw::PlaceDraft::LAT);
        draft.lat = "-97.5W";                                                          // a longitude where a latitude goes
        CHECK(!imw::draft_to_place(draft, made, bad, why) && bad == imw::PlaceDraft::LAT);
    }
    {
        imw::PlaceDraft draft = imw::edit_place_draft({"Old", {1.5, -2.5}, 999}, 3);
        CHECK(draft.editing == 3 && draft.name == "Old" && draft.lat == "1.50000" && draft.lon == "-2.50000");
        CHECK(imw::draft_to_place(draft, made, bad, why));
        CHECK(made.name == "Old" && made.zoom_km == 999);                              // keeps its zoom
    }
    {   // m asks for the window
        imw::View v = view;
        imw::UiState ui;
        CHECK(imw::command_for_key('m') == imw::Command::SavePlace && imw::command_for_key('M') == imw::Command::SavePlace);
        imw::apply_command(imw::Command::SavePlace, v, ui);
        CHECK(ui.want_save);
    }
}

void search_tests(const imw::BaseMap& map) {
    const std::vector<MyPlace> mine = {{"Zed camp", {10, 20}, 33}, {"Wichita house", {37.5, -97.5}, 12},
                                       {"Aunt", {-5, 6}, 700}, {"The Wichita spot", {1, 1}, 5}};
    auto names = [&](const std::string& typed) {
        std::string out;
        for (const imw::Suggestion& s : imw::suggestions(map, &mine, typed)) out += s.name + (s.mine >= 0 ? "*" : "") + "|";
        return out;
    };
    CHECK(names("") == "Aunt*|The Wichita spot*|Wichita house*|Zed camp*|");          // nothing typed: all yours, by the alphabet
    const std::string wich = names("wich");
    CHECK(wich.rfind("Wichita house*|The Wichita spot*|Wichita|", 0) == 0);           // yours first, a start before a middle
    CHECK(imw::suggestions(map, &mine, "wich").size() <= imw::MAX_SUGGESTIONS);
    CHECK(imw::suggestions(map, &mine, "a").size() == imw::MAX_SUGGESTIONS);
    CHECK(names("37.5").empty() && names("-9").empty());
    CHECK(imw::suggestions(map, nullptr, "").empty());
    std::vector<MyPlace> many;
    for (int i = 0; i < 10; i++) many.push_back({std::string("p") + (char)('a' + i), {(double)i, 0}, 50});
    CHECK(imw::suggestions(map, &many, "").size() == 10);                             // none of yours is ever left out
}

}  // namespace

int main() {
    imw::BaseMap map;
    std::string problem;
    CHECK(imw::load_basemap(std::string(IMW_DATA_DIR) + "/basemap.bin", map, problem));
    char folder[] = "/tmp/vtw_places_XXXXXX";
    const bool made = mkdtemp(folder) != nullptr;
    CHECK(made);
    coordinate_tests();
    if (made) store_tests(folder);
    draft_tests();
    search_tests(map);
    if (made) rmdir(folder);
    if (failures == 0) std::printf("all place tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
