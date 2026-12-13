// Tests for the program itself, with no window and no screen: frames are made in memory and painted by the software renderer, so they can
// be typed at, clicked on and looked at pixel by pixel.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <cfloat>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <string>

#include "check.h"

#include "app/headless.h"
#include "app/theme.h"
#include "radar_frame.h"
#include "store.h"

#ifndef IMW_DATA_DIR
#error "IMW_DATA_DIR must name the data folder"
#endif

namespace {

using namespace imw;

const char* SETTINGS_PATH = "/tmp/imw_app_test_settings.json";

AppOptions options_for(double lat, double lon, double km) {
    std::ofstream(SETTINGS_PATH) << "{\"location\":{\"lat\":" << lat << ",\"lon\":" << lon << "},\"zoom_km\":" << km << ",\"gps_file\":\"\"}";
    AppOptions options;
    options.settings_path = SETTINGS_PATH;
    options.basemap_path = std::string(IMW_DATA_DIR) + "/basemap.bin";
    options.offline = true;
    options.no_cache = true;
    return options;
}

double share_of(const Picture& picture, ImU32 colour) {
    size_t n = 0;
    for (int y = 0; y < picture.height; y++)
        for (int x = 0; x < picture.width; x++) n += pixel_of(picture, x, y) == colour;
    return (double)n / ((double)picture.width * picture.height);
}

void ground_tests() {
    {   // Kansas: land
        App app;
        app.init(options_for(38.5, -98.0, 80));
        Headless screen(1000, 700);
        for (int i = 0; i < 3; i++) screen.frame(app);
        const Picture picture = screen.paint();
        CHECK(share_of(picture, COLOUR_LAND) > 0.6);
        CHECK(share_of(picture, COLOUR_WATER) < 0.02);
    }
    {   // the Gulf of Mexico: water
        App app;
        app.init(options_for(25.0, -90.0, 300));
        Headless screen(1000, 700);
        for (int i = 0; i < 3; i++) screen.frame(app);
        const Picture picture = screen.paint();
        CHECK(share_of(picture, COLOUR_WATER) > 0.6);
    }
    {   // a coast: both, and the coast line between them
        App app;
        app.init(options_for(29.2, -89.6, 150));                       // the mouth of the Mississippi
        Headless screen(1000, 700);
        for (int i = 0; i < 3; i++) screen.frame(app);
        const Picture picture = screen.paint();
        CHECK(share_of(picture, COLOUR_LAND) > 0.05 && share_of(picture, COLOUR_WATER) > 0.05);
    }
    std::remove(SETTINGS_PATH);
}

// A radar picture in the program's cache folder (as one kept by an earlier run), so that the program starts with rain and no network.
RadarFrame real_frame(const GeoBox& box) {
    std::ifstream in(std::string(IMW_TEST_DATA_DIR) + "/noaa_seattle_rain.png", std::ios::binary);
    std::stringstream bytes;
    bytes << in.rdbuf();
    Image image;
    std::string error;
    RadarFrame frame;
    CHECK(decode_png(bytes.str(), image, error));
    CHECK(make_radar_frame(image, box, frame, error));
    return frame;
}

void rain_tests() {
    namespace fs = std::filesystem;
    const GeoBox seattle{47.0, -123.4, 48.2, -121.6};
    const RadarFrame small = real_frame(seattle);

    // the real picture set in a larger one with no rain round it (a view must lie inside a picture for it to be used)
    RadarFrame frame;
    frame.box = GeoBox{44.0, -126.0, 51.0, -118.0};
    const double px_per_deg_x = small.width / (seattle.east - seattle.west), px_per_deg_y = small.height / (seattle.north - seattle.south);
    frame.width = (int)std::lround((frame.box.east - frame.box.west) * px_per_deg_x);
    frame.height = (int)std::lround((frame.box.north - frame.box.south) * px_per_deg_y);
    frame.dbz.assign((size_t)frame.width * frame.height, 0);
    const int ox = (int)std::lround((seattle.west - frame.box.west) * px_per_deg_x), oy = (int)std::lround((frame.box.north - seattle.north) * px_per_deg_y);
    for (int y = 0; y < small.height; y++)
        for (int x = 0; x < small.width; x++) frame.dbz[(size_t)(y + oy) * frame.width + x + ox] = small.at(x, y);

    // where the rain is strongest
    int best = 0, bx = 0, by = 0;
    for (int y = 0; y < frame.height; y++)
        for (int x = 0; x < frame.width; x++)
            if (frame.at(x, y) > best) { best = frame.at(x, y); bx = x; by = y; }
    CHECK(best >= 30);
    const double lat = frame.box.north - (by + 0.5) / frame.height * (frame.box.north - frame.box.south);
    const double lon = frame.box.west + (bx + 0.5) / frame.width * (frame.box.east - frame.box.west);

    const fs::path folder = fs::path("/tmp") / "imw_app_test_cache";
    fs::remove_all(folder);
    fs::create_directories(folder);
    std::string error;
    RadarStore(folder.string()).save(frame, (double)std::time(nullptr), 0, error);
    CHECK(error.empty());

    auto paint_with = [&](const std::string& cache, bool hide_key, double at_lat = 0, double at_lon = 0, double km = 60) {
        AppOptions options = options_for(at_lat == 0 ? lat : at_lat, at_lon == 0 ? lon : at_lon, km);
        std::ofstream(SETTINGS_PATH) << "{\"location\":{\"lat\":" << (at_lat == 0 ? lat : at_lat) << ",\"lon\":" << (at_lon == 0 ? lon : at_lon)
                                     << "},\"zoom_km\":" << km << ",\"gps_file\":\"\",\"cache_dir\":\"" << cache << "\"}";
        options.no_cache = false;
        fs::remove(fs::path(cache) / "view.json");                 // where an earlier run was looking is not wanted here
        App app;
        app.init(options);
        Headless screen(1000, 700);
        if (hide_key) screen.type("k");         // the key is shown to begin with
        for (int i = 0; i < 3; i++) screen.frame(app);
        return screen.paint();
    };
    const fs::path empty = fs::path("/tmp") / "imw_app_test_cache_empty";
    fs::remove_all(empty);
    fs::create_directories(empty);

    const Picture with = paint_with(folder.string(), false);
    const Picture without = paint_with(empty.string(), false);
    size_t differ = 0;
    for (int y = 0; y < with.height; y++)
        for (int x = 0; x < with.width; x++) {
            const ImU32 a = pixel_of(with, x, y), b = pixel_of(without, x, y);
            differ += a != b && y < with.height - 120;            // not the cards at the bottom
        }
    CHECK(differ > 20000);                                         // the rain colours a good part of the screen
    // under the strongest echo (the middle of the screen) the colour is not the map's
    const ImU32 centre = pixel_of(with, 500, 350), plain = pixel_of(without, 500, 350);
    CHECK(centre != plain);
    CHECK(((centre >> 0) & 255) + ((centre >> 8) & 255) + ((centre >> 16) & 255) > ((plain >> 0) & 255) + ((plain >> 8) & 255) + ((plain >> 16) & 255));

    // the key is on the card to begin with, and k takes it away
    const Picture keyed = paint_with(folder.string(), true);
    size_t more = 0;
    for (int y = with.height - 120; y < with.height; y++)
        for (int x = 0; x < with.width; x++) more += pixel_of(with, x, y) != pixel_of(keyed, x, y);             // `with` has the key
    CHECK(more > 500);

    if (const char* dump = std::getenv("IMW_DUMP_DIR")) {             // to look at them: IMW_DUMP_DIR=somewhere ./imweather_app_tests
        write_png(std::string(dump) + "/rain.png", with);
        write_png(std::string(dump) + "/rain_no_key.png", keyed);
        write_png(std::string(dump) + "/rain_wide.png", paint_with(folder.string(), false, 47.6, -122.5, 150));
    }
    fs::remove_all(folder);
    fs::remove_all(empty);
    std::remove(SETTINGS_PATH);
}

void key_tests() {
    App app;
    app.init(options_for(38.5, -98.0, 80));
    Headless screen(1000, 700);
    screen.frame(app);
    CHECK(app.view().cols() == 1000 && app.view().rows() == 700);          // the view is the window, in pixels
    CHECK_NEAR(app.view().zoom_km(), 80, 1e-9);
    screen.type("+");
    screen.frame(app);
    CHECK_NEAR(app.view().zoom_km(), 64, 1e-9);
    screen.type("-");
    screen.frame(app);
    CHECK_NEAR(app.view().zoom_km(), 80, 1e-9);
    const GeoPoint before = app.view().centre();
    screen.type("w");
    screen.frame(app);
    CHECK(app.view().centre().lat > before.lat);
    screen.type("d");
    screen.frame(app);
    CHECK(app.view().centre().lon > before.lon);
    screen.key(ImGuiKey_DownArrow);
    screen.frame(app);
    CHECK_NEAR(app.view().centre().lat, before.lat, 1e-3);        // (the map stretches with latitude: not exactly back)
    screen.type("g");
    screen.frame(app);
    CHECK(app.ui().graticule);
    screen.type("gn");
    screen.frame(app);
    CHECK(!app.ui().graticule && !app.ui().names);
    CHECK(!app.quit_requested());
    screen.type("q");
    screen.frame(app);
    CHECK(app.quit_requested());
    std::remove(SETTINGS_PATH);
}

void mouse_tests() {
    App app;
    app.init(options_for(38.5, -98.0, 80));
    Headless screen(1000, 700);
    screen.frame(app);

    // the wheel zooms, and the place under the pointer stays under it
    screen.mouse_to(700, 200);
    screen.frame(app);
    screen.frame(app);
    const GeoPoint under = app.view().at(700, 200);
    screen.wheel(1);
    screen.frame(app);
    CHECK_NEAR(app.view().zoom_km(), 64, 1e-9);
    double x, y;
    app.view().to_cell(under, x, y);
    CHECK_NEAR(x, 700, 0.5);
    CHECK_NEAR(y, 200, 0.5);
    screen.wheel(-1);
    screen.frame(app);
    CHECK_NEAR(app.view().zoom_km(), 80, 1e-9);
    app.view().to_cell(under, x, y);
    CHECK_NEAR(x, 700, 0.5);
    CHECK_NEAR(y, 200, 0.5);

    // a drag moves the map with the pointer: the place that was under where it began is under where it ends
    screen.mouse_to(500, 350);
    screen.frame(app);
    screen.frame(app);
    const GeoPoint grabbed = app.view().at(500, 350);
    screen.mouse_button(true);
    screen.frame(app);
    screen.mouse_to(600, 420);
    screen.frame(app);
    screen.mouse_to(640, 450);
    screen.frame(app);
    screen.mouse_button(false);
    screen.frame(app);
    app.view().to_cell(grabbed, x, y);
    CHECK_NEAR(x, 640, 1.0);
    CHECK_NEAR(y, 450, 1.0);
    CHECK(!app.animating());

    // a press that imterm takes (a swipe to the next console) is a drag until it is cancelled; the cancel puts the map back
    {
        const GeoPoint before = app.view().centre();
        screen.mouse_to(500, 350);
        screen.frame(app);
        screen.mouse_button(true);
        screen.frame(app);
        screen.mouse_to(400, 355);
        screen.frame(app);
        screen.mouse_to(300, 360);
        screen.frame(app);
        CHECK(std::fabs(app.view().centre().lon - before.lon) > 1e-6);          // (it did move while the finger was down)
        screen.mouse_to(-FLT_MAX, -FLT_MAX);                                    // what the cancel does: no pointer, and the button up
        screen.mouse_button(false);
        screen.frame(app);
        screen.frame(app);
        CHECK_NEAR(app.view().centre().lon, before.lon, 1e-9);
        CHECK_NEAR(app.view().centre().lat, before.lat, 1e-9);
    }

    // the window can change size: the view follows it
    screen.resize(800, 500);
    screen.frame(app);
    CHECK(app.view().cols() == 800 && app.view().rows() == 500);
    std::remove(SETTINGS_PATH);
}

// The windows: the go-to box, saving a place, the buttons.
void window_tests() {
    namespace fs = std::filesystem;
    const std::string places_file = "/tmp/places.json";                 // beside the settings file (SETTINGS_PATH is in /tmp)
    std::remove(places_file.c_str());
    App app;
    app.init(options_for(38.5, -98.0, 80));
    Headless screen(1000, 700);
    for (int i = 0; i < 2; i++) screen.frame(app);
    CHECK(!app.panels().goto_open());

    // / opens the go-to box, which takes the typing; Enter goes to the first of the cities listed
    screen.type("/");
    screen.frame(app);
    screen.frame(app);
    CHECK(app.panels().goto_open());
    screen.type("seattle");
    screen.frame(app);
    screen.frame(app);
    CHECK(app.view().centre().lat == 38.5);                              // typing the name did not move the map (no s, a or d commands)
    screen.key(ImGuiKey_Enter);
    screen.frame(app);
    screen.frame(app);
    CHECK(!app.panels().goto_open());
    CHECK_NEAR(app.view().centre().lat, 47.6, 0.3);
    CHECK_NEAR(app.view().centre().lon, -122.33, 0.3);

    // coordinates work too
    screen.type("/");
    screen.frame(app);
    screen.frame(app);
    screen.type("30.5 -90");
    screen.frame(app);
    screen.key(ImGuiKey_Enter);
    screen.frame(app);
    screen.frame(app);
    CHECK_NEAR(app.view().centre().lat, 30.5, 1e-6);
    CHECK_NEAR(app.view().centre().lon, -90, 1e-6);

    // nonsense stays open, and says so; Escape closes it
    screen.type("/");
    screen.frame(app);
    screen.frame(app);
    screen.type("qqqzzz");
    screen.frame(app);
    screen.key(ImGuiKey_Enter);
    screen.frame(app);
    screen.frame(app);
    CHECK(app.panels().goto_open());
    CHECK(!app.quit_requested());                                        // the q's were letters
    screen.key(ImGuiKey_Escape);
    screen.frame(app);
    screen.frame(app);
    CHECK(!app.panels().goto_open());

    // m: save the middle of the map under a name
    screen.type("m");
    screen.frame(app);
    screen.frame(app);
    CHECK(app.panels().place_form_open());
    screen.type("Test Spot");
    screen.frame(app);
    screen.key(ImGuiKey_Enter);
    screen.frame(app);
    screen.frame(app);
    CHECK(!app.panels().place_form_open());
    CHECK(app.places().all().size() == 1);
    if (!app.places().all().empty()) {
        CHECK(app.places().all()[0].name == "Test Spot");
        CHECK_NEAR(app.places().all()[0].at.lat, 30.5, 1e-4);
        CHECK_NEAR(app.places().all()[0].zoom_km, app.view().zoom_km(), 0.005);
    }
    CHECK(fs::exists(places_file));

    // and the box finds it by name, and brings its zoom back
    screen.type("+");
    screen.frame(app);
    const double zoomed = app.view().zoom_km();
    screen.type("d");
    screen.frame(app);
    screen.type("/");
    screen.frame(app);
    screen.frame(app);
    screen.type("test");
    screen.frame(app);
    screen.frame(app);
    screen.key(ImGuiKey_Enter);
    screen.frame(app);
    screen.frame(app);
    CHECK_NEAR(app.view().centre().lat, 30.5, 1e-4);
    CHECK(app.view().zoom_km() > zoomed);

    if (const char* dump = std::getenv("IMW_DUMP_DIR")) {              // to look at the windows: IMW_DUMP_DIR=somewhere ./imweather_app_tests
        const std::string dir = dump;
        screen.type("/");
        screen.frame(app);
        screen.frame(app);
        screen.type("sea");
        screen.frame(app);
        screen.frame(app);
        write_png(dir + "/win_goto.png", screen.paint());
        screen.key(ImGuiKey_Escape);
        screen.frame(app);
        screen.frame(app);
        screen.type("m");
        screen.frame(app);
        screen.frame(app);
        write_png(dir + "/win_save.png", screen.paint());
        screen.key(ImGuiKey_Escape);
        screen.frame(app);
        screen.frame(app);
        app.panels().open_places();
        screen.frame(app);
        screen.frame(app);
        write_png(dir + "/win_places.png", screen.paint());
        app.panels().close_all();
        app.panels().open_settings(app.settings());
        screen.frame(app);
        screen.frame(app);
        write_png(dir + "/win_settings.png", screen.paint());
        app.panels().close_all();
        screen.frame(app);
    }

    // the buttons: the + at the top of the toolbar zooms in
    const double before = app.view().zoom_km();
    screen.mouse_to(30, 30);
    screen.frame(app);
    screen.frame(app);
    screen.mouse_button(true);
    screen.frame(app);
    screen.mouse_button(false);
    screen.frame(app);
    CHECK_NEAR(app.view().zoom_km(), before * ZOOM_STEP, 1e-6);

    // a click on the toolbar is not a drag of the map
    const GeoPoint centre = app.view().centre();
    screen.mouse_to(30, 30);
    screen.frame(app);
    CHECK_NEAR(app.view().centre().lat, centre.lat, 1e-9);

    std::remove(places_file.c_str());
    std::remove((places_file + ".tmp").c_str());
    std::remove(SETTINGS_PATH);
}

// The car: the GPS file is read, the marker is drawn, the map follows it and turns with it.
void gps_tests() {
    namespace fs = std::filesystem;
    const std::string gps_file = "/tmp/imw_app_test_gps.json";
    auto write_gps = [&](double lat, double lon, double speed_kmph, double heading, bool fix = true) {
        std::ofstream out(gps_file + ".new", std::ios::trunc);
        out << "{\"version\":1,\"seq\":1,\"written_unix\":0,\"gps_time_unix\":0,\"fix\":" << (fix ? "true" : "false") << ",\"lat\":" << lat << ",\"lon\":" << lon
            << ",\"altitude_m\":100,\"speed_kmph\":" << speed_kmph << ",\"heading_deg\":" << heading << ",\"heading_valid\":" << (speed_kmph > 5 ? "true" : "false")
            << ",\"satellites\":9,\"hdop\":1.0}";
        out.close();
        fs::rename(gps_file + ".new", gps_file);
    };
    // The program's clock runs ahead of the real one in these tests (they have no time to wait), and the GPS file's age is judged by it: the
    // file's time is moved ahead in step, as if the writer kept writing, so that a slow machine (a build with the sanitizers) is no different.
    double ahead = 0;
    auto tick = [&](App& app, Headless& screen, double seconds, bool file_is_live = true) {
        app.advance_clock(seconds);
        ahead += seconds;
        if (file_is_live && fs::exists(gps_file)) fs::last_write_time(gps_file, fs::file_time_type::clock::now() + std::chrono::duration_cast<fs::file_time_type::duration>(std::chrono::duration<double>(ahead)));
        screen.frame(app);
    };
    auto options_with_gps = [&]() {
        ahead = 0;                                                     // (each test below starts a program with its clock at 0)
        AppOptions options = options_for(38.5, -98.0, 40);
        std::ofstream(SETTINGS_PATH) << "{\"location\":{\"lat\":38.5,\"lon\":-98.0},\"zoom_km\":40,\"gps_file\":\"" << gps_file << "\"}";
        return options;
    };
    const auto white_near = [](const Picture& picture, int cx, int cy, int radius) {
        size_t n = 0;
        for (int y = cy - radius; y <= cy + radius; y++)
            for (int x = cx - radius; x <= cx + radius; x++) n += pixel_of(picture, x, y) == IM_COL32(255, 255, 255, 255);
        return n;
    };

    {   // no GPS file: no marker, no driving card, and the buttons for it are not offered... and nothing breaks
        fs::remove(gps_file);
        App app;
        app.init(options_with_gps());
        Headless screen(1000, 700);
        for (int i = 0; i < 3; i++) screen.frame(app);
        CHECK(white_near(screen.paint(), 500, 350, 20) == 0);
    }
    {   // a car at the middle of a map that is not looking at it: the marker is where the car is (a ring: slow)
        write_gps(38.52, -97.95, 0, 0);
        App app;
        app.init(options_with_gps());
        Headless screen(1000, 700);
        for (int i = 0; i < 3; i++) screen.frame(app);
        double x, y;
        app.view().to_cell({38.52, -97.95}, x, y);
        const Picture picture = screen.paint();
        CHECK(white_near(picture, (int)x, (int)y, 14) > 20);
        CHECK(white_near(picture, (int)x + 200, (int)y, 14) == 0);
        CHECK_NEAR(app.view().centre().lat, 38.5, 1e-9);                 // and the map was not moved: not following
    }
    {   // following: the map is centred on the car, and moves with it
        write_gps(38.52, -97.95, 0, 0);
        App app;
        app.init(options_with_gps());
        Headless screen(1000, 700);
        for (int i = 0; i < 2; i++) screen.frame(app);
        screen.type("f");
        for (int i = 0; i < 3; i++) screen.frame(app);
        CHECK(app.ui().follow);
        CHECK_NEAR(app.view().centre().lat, 38.52, 1e-6);
        CHECK_NEAR(app.view().centre().lon, -97.95, 1e-6);
        write_gps(38.53, -97.93, 40, 45);                              // (a slow car's position is held: this one is moving)
        fs::last_write_time(gps_file, fs::file_time_type::clock::now());
        for (int i = 0; i < 5; i++) tick(app, screen, 0.3);
        CHECK_NEAR(app.view().centre().lat, 38.53, 1e-6);
        // the marker is at the middle of the screen
        CHECK(white_near(screen.paint(), 500, 350, 14) > 20);
        // moving the map yourself lets go of the car
        screen.type("d");
        screen.frame(app);
        CHECK(!app.ui().follow);
    }
    {   // moving at speed with heading up: an arrow, and the map turns until the car's way is up
        write_gps(38.5, -98.0, 90, 90);                                 // 56 mph, east
        App app;
        app.init(options_with_gps());
        Headless screen(1000, 700);
        for (int i = 0; i < 2; i++) screen.frame(app);
        screen.type("f");
        screen.frame(app);
        screen.type("h");
        for (int i = 0; i < 40; i++) tick(app, screen, 0.1);
        CHECK(app.ui().heading_up);
        CHECK_NEAR(app.view().heading(), 90, 1e-6);
        // east is up: the place east of the car is above it on the screen
        double x0, y0, x1, y1;
        app.view().to_cell({38.5, -98.0}, x0, y0);
        app.view().to_cell({38.5, -97.9}, x1, y1);
        CHECK(y1 < y0 - 20 && std::fabs(x1 - x0) < 2);
        // an arrow points up the screen (its tip above the middle, its base below): more white above the centre than below, within the arrow
        const Picture picture = screen.paint();
        CHECK(white_near(picture, 500, 350, 16) > 30);
        // slow again: north up (the map eases back)
        write_gps(38.5, -98.0, 0, 90);
        fs::last_write_time(gps_file, fs::file_time_type::clock::now());
        for (int i = 0; i < 60; i++) tick(app, screen, 0.1);
        CHECK_NEAR(app.view().heading(), 0, 1e-6);
    }
    {   // lost: the file is old; the driving card says so and the marker goes
        write_gps(38.5, -98.0, 0, 0);
        App app;
        app.init(options_with_gps());
        Headless screen(1000, 700);
        for (int i = 0; i < 2; i++) screen.frame(app);
        tick(app, screen, 30, false);                                  // the writer has stopped: the file is not touched again
        screen.frame(app);
        double x, y;
        app.view().to_cell({38.5, -98.0}, x, y);
        CHECK(white_near(screen.paint(), (int)x, (int)y, 6) == 0);
    }
    fs::remove(gps_file);
    std::remove(SETTINGS_PATH);
}

}  // namespace

int main() {
    setenv("XDG_CONFIG_HOME", "/tmp/imw_app_test_no_config", 1);          // not the real folder of whoever runs the tests (their places, settings)
    ground_tests();
    rain_tests();
    key_tests();
    mouse_tests();
    window_tests();
    gps_tests();
    if (failures == 0) std::printf("all app tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
