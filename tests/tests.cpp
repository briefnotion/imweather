// Tests for the View, the settings loader, the request policy, the radar scheduler and the keys. Plain asserts, no framework:
// the program prints what failed and exits with the number of failures.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "check.h"

#include "../src/commands.h"
#include "../src/radar_cache.h"
#include "../src/radar_scheduler.h"
#include "../src/request_policy.h"
#include "../src/settings.h"
#include "../src/view.h"

namespace {

using imw::GeoPoint;
using imw::View;

View make_view(double lat, double lon, double km, int cols = 100, int rows = 30) {
    View v;
    v.set_cell_aspect(2.0);
    v.set_centre({lat, lon});
    v.set_zoom_km(km);
    v.set_size(cols, rows);
    return v;
}

void view_tests() {
    // the middle of the screen is the centre
    {
        View v = make_view(37.69, -97.34, 80);
        const GeoPoint p = v.at(v.cols() / 2.0, v.rows() / 2.0);
        CHECK_NEAR(p.lat, 37.69, 1e-9);
        CHECK_NEAR(p.lon, -97.34, 1e-9);
    }
    // north is up, east is right
    {
        View v = make_view(37.69, -97.34, 80);
        CHECK(v.at(50, 0).lat > v.at(50, 30).lat);
        CHECK(v.at(100, 15).lon > v.at(0, 15).lon);
    }
    // km_across is the ground distance along the middle row of the screen, at any
    // latitude, zoom and size. That row follows a parallel, so it is measured along the
    // parallel (a great circle between its ends would be shorter on a wide view). The web
    // map's sphere has radius 6378.137 km.
    for (double lat : {0.0, 10.0, 37.69, 60.0, -45.0})
        for (double km : {5.0, 80.0, 500.0, 3000.0})
            for (int cols : {40, 100, 211}) {
                View v = make_view(lat, 12.0, km, cols, 30);
                const double lon_span = v.at(cols, 15).lon - v.at(0, 15).lon;
                const double along = 6378.137 * std::cos(lat * 3.14159265358979323846 / 180) *
                                     lon_span * 3.14159265358979323846 / 180;
                CHECK_NEAR(along / km, 1.0, 1e-6);
                // and for short distances it is the same as the great-circle distance
                if (km <= 80) CHECK_NEAR(imw::distance_km(v.at(0, 15), v.at(cols, 15)) / km, 1.0, 0.002);
            }
    // a cell is twice as tall as it is wide, so a row covers twice the ground a column does
    {
        View v = make_view(37.69, -97.34, 80);
        const double across = imw::distance_km(v.at(50, 15), v.at(51, 15));
        const double down = imw::distance_km(v.at(50, 15), v.at(50, 16));
        CHECK_NEAR(down / across, 2.0, 0.01);
        CHECK_NEAR(v.km_per_col(), across, across * 0.002);
    }
    // from a place to a cell and back again, whatever the heading
    for (double heading : {0.0, 37.0, 90.0, 180.0, 271.0}) {
        View v = make_view(37.69, -97.34, 300);
        v.set_heading(heading);
        for (double col : {0.0, 13.5, 50.0, 99.0})
            for (double row : {0.0, 7.25, 15.0, 29.0}) {
                double c, r;
                v.to_cell(v.at(col, row), c, r);
                CHECK_NEAR(c, col, 1e-6);
                CHECK_NEAR(r, row, 1e-6);
            }
    }
    // the heading is the compass direction that is up the screen
    {
        View v = make_view(37.69, -97.34, 80);
        v.set_heading(90);                                    // facing east
        GeoPoint up = v.at(50, 0);
        CHECK(up.lon > -97.34);
        CHECK_NEAR(up.lat, 37.69, 0.01);
        v.set_heading(180);                                   // facing south
        up = v.at(50, 0);
        CHECK(up.lat < 37.69);
        CHECK_NEAR(up.lon, -97.34, 0.01);
    }
    // panning moves the view; zooming changes the distance, within the limits
    {
        View v = make_view(37.69, -97.34, 80);
        const GeoPoint before = v.centre();
        v.pan_cells(10, 0);
        double c, r;
        v.to_cell(before, c, r);
        CHECK_NEAR(c, 50 - 10, 1e-6);
        CHECK_NEAR(r, 15, 1e-6);
        CHECK(v.centre().lon > before.lon);

        v.zoom(0.5);
        CHECK_NEAR(v.zoom_km(), 40, 1e-9);
        v.set_zoom_km(0.5);
        CHECK_NEAR(v.zoom_km(), imw::MIN_KM_ACROSS, 1e-9);
        v.set_zoom_km(1e9);
        CHECK_NEAR(v.zoom_km(), imw::MAX_KM_ACROSS, 1e-9);
    }
    // the box holds the whole screen, and grows with the margin
    {
        View v = make_view(37.69, -97.34, 80);
        const imw::GeoBox b = v.box();
        for (double col : {0.0, 100.0})
            for (double row : {0.0, 30.0}) {
                const GeoPoint p = v.at(col, row);
                CHECK(p.lat >= b.south - 1e-9 && p.lat <= b.north + 1e-9);
                CHECK(p.lon >= b.west - 1e-9 && p.lon <= b.east + 1e-9);
            }
        const imw::GeoBox wide = v.box(0.2);
        CHECK(wide.west < b.west && wide.east > b.east && wide.south < b.south && wide.north > b.north);
        CHECK_NEAR((wide.east - wide.west) / (b.east - b.west), 1.4, 0.01);
    }
    // a centre is kept on the map: latitude limited, longitude wrapped
    {
        View v = make_view(0, 0, 80);
        v.set_centre({95, 190});
        CHECK_NEAR(v.centre().lat, imw::MAX_CENTRE_LATITUDE, 1e-9);

        CHECK_NEAR(v.centre().lon, -170, 1e-9);
        View w = make_view(0, 0, 80);
        // panning north stops at the limit, however long the key is held; so does going south
        w.set_centre({70, 0});
        for (int i = 0; i < 400; i++) w.pan_cells(0, -3);
        CHECK_NEAR(w.centre().lat, imw::MAX_CENTRE_LATITUDE, 1e-6);
        w.set_centre({-70, 0});
        for (int i = 0; i < 400; i++) w.pan_cells(0, 3);
        CHECK_NEAR(w.centre().lat, -imw::MAX_CENTRE_LATITUDE, 1e-6);
        // and at the limit, the widest zoom still shows less than the whole width of the earth
        w.set_centre({95, 0});
        w.set_zoom_km(imw::MAX_KM_ACROSS);
        w.set_size(170, 50);
        CHECK(w.box().east - w.box().west < 360);
    }
}

std::string write_file(const char* name, const std::string& text) {
    const std::string path = (std::filesystem::temp_directory_path() / name).string();
    std::ofstream(path) << text;
    return path;
}

void settings_tests() {
    std::string notes;

    // a file that is not there: the defaults, and a note
    imw::Settings s = imw::load_settings("/no/such/settings.json", notes);
    CHECK(s.source == "built-in defaults");
    CHECK(notes.find("not found") != std::string::npos);

    // a good file
    notes.clear();
    s = imw::load_settings(write_file("vtw_good.json",
        R"({"location":{"name":"Test","lat":10.5,"lon":-20.25},"zoom_km":300,"refresh_minutes":15,"user_agent_contact":"me"})"),
        notes);
    CHECK(notes.empty());
    CHECK(s.place_name == "Test");
    CHECK_NEAR(s.home.lat, 10.5, 1e-12);
    CHECK_NEAR(s.home.lon, -20.25, 1e-12);
    CHECK_NEAR(s.zoom_km, 300, 1e-12);
    CHECK(s.refresh_minutes == 15);
    CHECK(s.contact == "me");
    CHECK(s.gps_file == "/dev/shm/exchange/gps.json");          // the GPS file, by default where rasfled2 writes it

    // the GPS file: another place, or none at all
    notes.clear();
    s = imw::load_settings(write_file("vtw_gps.json", R"({"gps_file":"/run/user/1000/gps.json"})"), notes);
    CHECK(notes.empty());
    CHECK(s.gps_file == "/run/user/1000/gps.json");
    s = imw::load_settings(write_file("vtw_nogps.json", R"({"gps_file":""})"), notes);
    CHECK(notes.empty());
    CHECK(s.gps_file.empty());
    notes.clear();
    s = imw::load_settings(write_file("vtw_gpstype.json", R"({"gps_file":7})"), notes);
    CHECK(notes.find("gps_file") != std::string::npos);
    CHECK(s.gps_file == "/dev/shm/exchange/gps.json");

    // the speed at which the car counts as moving
    CHECK_NEAR(s.moving_mph, 5.0, 1e-12);                       // by default (s is from the gps_file test above: the default settings)
    notes.clear();
    s = imw::load_settings(write_file("vtw_moving.json", R"({"moving_mph":8.5})"), notes);
    CHECK(notes.empty());
    CHECK_NEAR(s.moving_mph, 8.5, 1e-12);
    s = imw::load_settings(write_file("vtw_moving_range.json", R"({"moving_mph":0})"), notes);
    CHECK_NEAR(s.moving_mph, 1.0, 1e-12);
    CHECK(notes.find("moving_mph") != std::string::npos);
    notes.clear();
    s = imw::load_settings(write_file("vtw_moving_big.json", R"({"moving_mph":500})"), notes);
    CHECK_NEAR(s.moving_mph, 30.0, 1e-12);
    notes.clear();
    s = imw::load_settings(write_file("vtw_moving_type.json", R"({"moving_mph":"fast"})"), notes);
    CHECK(notes.find("moving_mph") != std::string::npos);
    CHECK_NEAR(s.moving_mph, 5.0, 1e-12);

    // not JSON at all
    notes.clear();
    s = imw::load_settings(write_file("vtw_bad.json", "{ this is not json"), notes);
    CHECK(s.source == "built-in defaults");
    CHECK(notes.find("not valid JSON") != std::string::npos);

    // a value of the wrong type keeps its default; the rest is still read
    notes.clear();
    s = imw::load_settings(write_file("vtw_type.json", R"({"zoom_km":"far","refresh_minutes":20})"), notes);
    CHECK(notes.find("zoom_km") != std::string::npos);
    CHECK_NEAR(s.zoom_km, 80, 1e-12);
    CHECK(s.refresh_minutes == 20);

    // values out of range are moved to the nearest allowed value, and never below the
    // refresh floor that protects the radar service
    notes.clear();
    s = imw::load_settings(write_file("vtw_range.json",
        R"({"location":{"lat":120,"lon":500},"zoom_km":1,"refresh_minutes":1})"), notes);
    CHECK_NEAR(s.home.lat, imw::MAX_CENTRE_LATITUDE, 1e-12);
    CHECK_NEAR(s.home.lon, 180, 1e-12);
    CHECK_NEAR(s.zoom_km, imw::MIN_KM_ACROSS, 1e-12);
    CHECK(s.refresh_minutes == imw::MIN_REFRESH_MINUTES);
    CHECK(notes.find("refresh_minutes") != std::string::npos);

    // with no file named: the folder you run from, then imweather's own folder, then the terminal version's, then the sample
    {
        const std::string root = "/tmp/imw_config_test";
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root + "/xdg/imweather");
        std::filesystem::create_directories(root + "/xdg/vtweather");
        std::filesystem::create_directories(root + "/run");
        setenv("XDG_CONFIG_HOME", (root + "/xdg").c_str(), 1);
        CHECK(imw::config_dir() == root + "/xdg/imweather" && imw::vtweather_config_dir() == root + "/xdg/vtweather");
        const auto write = [&](const std::string& where, double zoom) {
            std::ofstream(where) << "{\"zoom_km\":" << zoom << "}";
        };
        const std::filesystem::path before = std::filesystem::current_path();
        std::filesystem::current_path(root + "/run");
        notes.clear();
        CHECK(imw::load_settings("", notes).source == "built-in defaults");
        write(root + "/xdg/vtweather/settings.json", 111);
        CHECK(imw::load_settings("", notes).zoom_km == 111);                             // the terminal version's, when nothing else
        write(root + "/xdg/imweather/settings.json", 222);
        CHECK(imw::load_settings("", notes).zoom_km == 222);                             // our own first
        write("settings.json", 333);
        CHECK(imw::load_settings("", notes).zoom_km == 333);                             // then the one in the folder you run from
        CHECK(imw::load_settings(root + "/xdg/vtweather/settings.json", notes).zoom_km == 111);   // and a named file over all
        std::filesystem::current_path(before);
        unsetenv("XDG_CONFIG_HOME");
        const char* old_home = std::getenv("HOME");
        const std::string kept_home = old_home ? old_home : "";
        setenv("HOME", "/tmp/imw_config_test/home", 1);
        CHECK(imw::config_dir() == "/tmp/imw_config_test/home/.config/imweather");
        if (old_home) setenv("HOME", kept_home.c_str(), 1);
        std::filesystem::remove_all(root);
    }

    // saving settings: where, what is kept, and what is never written over
    {
        namespace fs = std::filesystem;
        const std::string root = "/tmp/imw_save_test";
        fs::remove_all(root);
        fs::create_directories(root + "/xdg/vtweather");
        fs::create_directories(root + "/run");
        setenv("XDG_CONFIG_HOME", (root + "/xdg").c_str(), 1);
        const fs::path before = fs::current_path();
        fs::current_path(root + "/run");
        imw::Settings settings;                                                          // the defaults: no file behind them
        CHECK(imw::settings_save_path(settings, false) == root + "/xdg/imweather/settings.json");
        settings.source = root + "/xdg/vtweather/settings.json";                         // the terminal version's file is never ours to write
        CHECK(imw::settings_save_path(settings, false) == root + "/xdg/imweather/settings.json");
        settings.source = "settings.sample.json";
        CHECK(imw::settings_save_path(settings, false) == root + "/xdg/imweather/settings.json");
        settings.source = "settings.json";
        CHECK(imw::settings_save_path(settings, false) == "settings.json");
        settings.source = "elsewhere/mine.json";
        CHECK(imw::settings_save_path(settings, false) == root + "/xdg/imweather/settings.json");
        CHECK(imw::settings_save_path(settings, true) == "elsewhere/mine.json");          // named with --settings: that one

        // a round trip, which makes the folder, and keeps what is not a setting of ours
        const std::string path = root + "/xdg/imweather/settings.json";
        settings = imw::Settings();
        settings.home = {47.25, -122.5};
        settings.zoom_km = 33;
        settings.refresh_minutes = 15;
        settings.contact = "me@example.org";
        settings.remember_view = false;
        settings.gps_file = "";
        settings.moving_mph = 7;
        std::string error;
        CHECK(imw::save_settings(path, settings, error));
        std::string notes2;
        imw::Settings back = imw::load_settings(path, notes2);
        CHECK(notes2.empty());
        CHECK_NEAR(back.home.lat, 47.25, 1e-12);
        CHECK_NEAR(back.home.lon, -122.5, 1e-12);
        CHECK_NEAR(back.zoom_km, 33, 1e-12);
        CHECK(back.refresh_minutes == 15 && back.contact == "me@example.org" && !back.remember_view && back.gps_file.empty());
        CHECK_NEAR(back.moving_mph, 7, 1e-12);
        std::ofstream(path) << R"({"zoom_km":5,"my_note":"keep me","location":{"lat":1,"lon":2,"extra":3}})";
        CHECK(imw::save_settings(path, settings, error));
        std::ifstream in(path);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(text.find("my_note") != std::string::npos && text.find("extra") != std::string::npos);
        CHECK(!fs::exists(path + ".tmp"));

        // a file that is not JSON is left as it is
        std::ofstream(path) << "{ not json";
        CHECK(!imw::save_settings(path, settings, error));
        CHECK(!error.empty());
        std::ifstream again(path);
        const std::string kept((std::istreambuf_iterator<char>(again)), std::istreambuf_iterator<char>());
        CHECK(kept == "{ not json");
        CHECK(!imw::save_settings("", settings, error));

        fs::current_path(before);
        unsetenv("XDG_CONFIG_HOME");
        fs::remove_all(root);
    }

    // --settings PATH is taken out of the command line
    {
        char a0[] = "prog", a1[] = "--no-color", a2[] = "--settings", a3[] = "my.json", a4[] = "--fps";
        char* argv[] = {a0, a1, a2, a3, a4, nullptr};
        int argc = 5;
        CHECK(imw::take_settings_option(argc, argv) == "my.json");
        CHECK(argc == 3);
        CHECK(std::string(argv[1]) == "--no-color" && std::string(argv[2]) == "--fps");
        CHECK(imw::take_settings_option(argc, argv).empty());
    }

    // with no path: settings.json, else settings.sample.json, else the defaults
    {
        namespace fs = std::filesystem;
        const fs::path old = fs::current_path();
        const fs::path dir = fs::temp_directory_path() / "vtw_cwd_test";
        fs::remove_all(dir);
        fs::create_directories(dir);
        fs::current_path(dir);
        setenv("XDG_CONFIG_HOME", (dir.string() + "/no_config_here").c_str(), 1);        // (not the real folder of whoever runs the tests)
        notes.clear();
        CHECK(imw::load_settings("", notes).source == "built-in defaults");
        std::ofstream("settings.sample.json") << R"({"zoom_km":111})";
        CHECK(imw::load_settings("", notes).source == "settings.sample.json");
        std::ofstream("settings.json") << R"({"zoom_km":222})";
        s = imw::load_settings("", notes);
        CHECK(s.source == "settings.json");
        CHECK_NEAR(s.zoom_km, 222, 1e-12);
        unsetenv("XDG_CONFIG_HOME");
        fs::current_path(old);
        fs::remove_all(dir);
    }
}


// The request policy, with a made-up clock (seconds)
void policy_tests() {
    using imw::Decision;
    using imw::RequestPolicy;

    // a new policy lets the first request go; a second one right after must wait for the gap
    {
        RequestPolicy p;
        CHECK(p.ask(100).kind == Decision::Go);
        p.started(100);
        p.succeeded(101);
        Decision d = p.ask(101.5);
        CHECK(d.kind == Decision::WaitThenGo);
        CHECK_NEAR(d.seconds, 1.5, 1e-9);                      // the gap is 2 s
        CHECK(p.ask(103.1).kind == Decision::Go);
    }
    // after a failure: 30 s, then 60, 120, ... up to 30 minutes, and success starts over
    {
        RequestPolicy p;
        double t = 1000;
        const double expected[] = {30, 60, 120, 240, 480, 960, 1800, 1800};
        for (double wait : expected) {
            p.started(t);
            p.failed(t + 1);
            t += 1;
            CHECK_NEAR(p.backoff_seconds(), wait, 1e-9);
            const Decision d = p.ask(t + 0.5);
            CHECK(d.kind == Decision::Refuse);
            CHECK_NEAR(d.seconds, wait - 0.5, 1e-9);
            CHECK(p.ask(t + wait + 0.001).kind == Decision::Go);
            t += wait + 3;
        }
        p.started(t);
        p.succeeded(t + 1);
        CHECK_NEAR(p.backoff_seconds(), 0, 1e-12);
        CHECK(p.ask(t + 4).kind == Decision::Go);
    }
    // a server that says Retry-After is obeyed when it asks for more than our backoff, but
    // never for longer than an hour
    {
        RequestPolicy p;
        p.started(0);
        p.failed(1, 300);
        CHECK_NEAR(p.ask(1).seconds, 300, 1e-9);
        p.started(400);
        p.failed(401, 99999);
        CHECK_NEAR(p.ask(401).seconds, 3600, 1e-9);
        p.started(5000);
        p.failed(5001, 5);                                       // less than the backoff: the backoff wins
        CHECK_NEAR(p.ask(5001).seconds, 120, 1e-9);
    }
    // giving up on a request is not the server's fault: no backoff
    {
        RequestPolicy p;
        p.started(10);
        p.cancelled(11);
        CHECK_NEAR(p.backoff_seconds(), 0, 1e-12);
        CHECK(p.ask(11.5).kind == Decision::WaitThenGo);
        CHECK(p.ask(13.1).kind == Decision::Go);
    }
    // the hourly limit, which frees up as old requests age out
    {
        imw::PolicyLimits limits;
        limits.max_per_hour = 5;
        RequestPolicy p(limits);
        double t = 0;
        for (int i = 0; i < 5; i++) { CHECK(p.ask(t).kind == Decision::Go); p.started(t); p.succeeded(t + 0.1); t += 10; }
        const Decision d = p.ask(t);                              // t = 50
        CHECK(d.kind == Decision::Refuse);
        CHECK_NEAR(d.seconds, 3600 - 50, 1e-9);                   // until the first one is an hour old
        CHECK(p.ask(3600.5).kind == Decision::Go);
        CHECK(p.requests_in_last_hour(3600.5) == 4);
    }
}

// When to ask for a new radar picture, with a made-up clock (seconds)
void scheduler_tests() {
    using imw::RadarScheduler;
    // the first picture is asked for at once; while it is fresh and covers the view, nothing more
    {
        RadarScheduler s;
        CHECK(s.due(0, false, false, false));
        s.requested(0);
        s.finished(1, true, 0);
        CHECK(!s.due(2, true, true, false));
        CHECK(!s.due(299, true, true, false));
        CHECK(s.due(300, true, true, true));                       // stale: time for a new one
        s.requested(300);
        CHECK(!s.due(301, true, true, true));                      // but not within the spacing
    }
    // moving somewhere the picture does not cover: only after staying there a moment
    {
        RadarScheduler s;
        s.requested(0);
        s.finished(1, true, 0);
        CHECK(!s.due(50, true, false, false));                     // just moved: starts the wait
        CHECK(!s.due(50.5, true, false, false));
        CHECK(s.due(51.1, true, false, false));                    // stayed a second: ask
        s.requested(51.1);
        CHECK(!s.due(52, true, false, false));                     // never twice within the spacing
        CHECK(!s.due(56, true, false, false));                     // still within the spacing
        CHECK(!s.due(57.2, true, false, false));                   // spacing over: the moment's wait starts again
        CHECK(s.due(58.3, true, false, false));
    }
    // moving about (never staying) asks for nothing; coming back resets the wait
    {
        RadarScheduler s;
        s.requested(0);
        s.finished(1, true, 0);
        for (double t = 10; t < 30; t += 0.4) {
            const bool covered = ((int)(t * 10) / 4) % 2 == 0;     // in and out every 0.4 s
            CHECK(!s.due(t, true, covered, false));
        }
        CHECK(!s.due(40, true, false, false));
        CHECK(!s.due(40.9, true, false, false));
        CHECK(!s.due(40.95, true, true, false));                   // back in view: the wait is forgotten
        CHECK(!s.due(41.5, true, false, false));
    }
    // after a failure: wait at least 10 s, or as long as the service asked, then try again
    {
        RadarScheduler s;
        CHECK(s.due(0, false, false, false));
        s.requested(0);
        s.finished(2, false, 0);
        CHECK(!s.due(5, false, false, false));
        CHECK(!s.due(11.9, false, false, false));
        CHECK(s.due(12.1, false, false, false));
        s.requested(12.1);
        s.finished(14, false, 120);                                // the service says: not for 2 minutes
        CHECK(!s.due(100, false, false, false));
        CHECK(s.due(134.5, false, false, false));
        // with a stale picture in hand a failed refresh is also tried again after the wait
        s.requested(134.5);
        s.finished(135, true, 0);
        s.requested(500);
        s.finished(501, false, 0);
        CHECK(!s.due(505, true, true, true));
        CHECK(s.due(511.5, true, true, true));
    }
    // a stale picture that covers the view is refreshed at once (no waiting for a moment)
    {
        RadarScheduler s;
        s.requested(0);
        s.finished(1, true, 0);
        CHECK(s.due(400, true, true, true));
    }
}

// The cache of recent radar pictures
void cache_tests() {
    using imw::GeoBox;
    using imw::RadarCache;
    using imw::RadarFrame;
    auto frame_of = [](double s, double w, double n, double e, uint8_t mark) {
        RadarFrame f;
        f.box = {s, w, n, e};
        f.width = 2; f.height = 1;
        f.dbz = {mark, mark};
        return f;
    };
    RadarCache cache(3);
    CHECK(!cache.best_for({0, 0, 1, 1}, 0));
    // the newest picture that covers an area is the one given
    cache.add(frame_of(40, -100, 42, -98, 1), 10, 10);
    cache.add(frame_of(30, -110, 50, -90, 2), 20, 20);               // a bigger area, newer
    auto got = cache.best_for({40.5, -99.5, 41.5, -98.5}, 30);
    CHECK(got && got->frame.dbz[0] == 2);                             // both cover it: the newer
    CHECK(cache.size() == 2 || cache.size() == 1);
    CHECK(!cache.best_for({20, -99.5, 21, -98.5}, 30));               // nowhere near
    // a new picture replaces older ones it covers (nothing is kept twice)
    RadarCache c2(5);
    c2.add(frame_of(40, -100, 41, -99, 1), 1, 1);
    c2.add(frame_of(41, -100, 42, -99, 2), 2, 2);
    c2.add(frame_of(39, -101, 43, -98, 3), 3, 3);                     // covers both
    CHECK(c2.size() == 1 && c2.all()[0]->frame.dbz[0] == 3);
    // but an older picture of a bigger area stays when the new one is smaller
    c2.add(frame_of(40, -100, 41, -99, 4), 4, 4);
    CHECK(c2.size() == 2);
    // an older picture does not replace a newer one of the same area, and the newer wins a lookup
    RadarCache c3(5);
    c3.add(frame_of(40, -100, 41, -99, 5), 100, 100);
    c3.add(frame_of(40, -100, 41, -99, 6), 50, 101);                  // fetched earlier than the one in hand
    CHECK(c3.best_for({40.2, -99.8, 40.8, -99.2}, 102)->frame.dbz[0] == 5);
    // at the limit the one used longest ago goes, never the newest
    RadarCache c4(3);
    c4.add(frame_of(0, 0, 1, 1, 1), 1, 1);
    c4.add(frame_of(10, 10, 11, 11, 2), 2, 2);
    c4.add(frame_of(20, 20, 21, 21, 3), 3, 3);
    CHECK(c4.best_for({0.2, 0.2, 0.8, 0.8}, 10));                      // the first is used again
    c4.add(frame_of(30, 30, 31, 31, 4), 4, 11);
    CHECK(c4.size() == 3);
    CHECK(c4.best_for({0.2, 0.2, 0.8, 0.8}, 12));                      // still there
    CHECK(!c4.best_for({10.2, 10.2, 10.8, 10.8}, 12));                 // the one used longest ago went
    CHECK(c4.best_for({30.2, 30.2, 30.8, 30.8}, 12));                  // and the new one is kept
    // a picture in use stays alive after it leaves the cache
    RadarCache c5(1);
    auto kept = c5.add(frame_of(0, 0, 1, 1, 9), 1, 1);
    c5.add(frame_of(5, 5, 6, 6, 8), 2, 2);
    CHECK(c5.size() == 1 && kept->frame.dbz[0] == 9);
}

// What the keys do
void input_tests() {
    using imw::Command;
    CHECK(imw::command_for_key('+') == Command::ZoomIn && imw::command_for_key('=') == Command::ZoomIn);
    CHECK(imw::command_for_key('-') == Command::ZoomOut && imw::command_for_key('_') == Command::ZoomOut);
    CHECK(imw::command_for_key('w') == Command::PanUp && imw::command_for_key('W') == Command::PanUp);
    CHECK(imw::command_for_key('s') == Command::PanDown && imw::command_for_key('a') == Command::PanLeft);
    CHECK(imw::command_for_key('d') == Command::PanRight && imw::command_for_key('m') == Command::SavePlace);
    CHECK(imw::command_for_key('r') == Command::None && imw::command_for_key('R') == Command::None);       // there is no reset
    CHECK(imw::command_for_key('g') == Command::ToggleGraticule);
    CHECK(imw::command_for_key('k') == Command::ToggleLegend);
    CHECK(imw::command_for_key('n') == Command::ToggleNames && imw::command_for_key('N') == Command::ToggleNames);
    CHECK(imw::command_for_key('x') == Command::None && imw::command_for_key('\n') == Command::None);

    imw::Settings settings;                                   // Wichita, 80 km
    imw::UiState ui;
    View view = make_view(settings.home.lat, settings.home.lon, settings.zoom_km, 100, 30);

    // zoom: a step in shows 80 % of the distance, a step out undoes it
    imw::apply_command(Command::ZoomIn, view, ui);
    CHECK_NEAR(view.zoom_km(), 64, 1e-9);
    imw::apply_command(Command::ZoomOut, view, ui);
    CHECK_NEAR(view.zoom_km(), 80, 1e-9);
    for (int i = 0; i < 60; i++) imw::apply_command(Command::ZoomIn, view, ui);
    CHECK_NEAR(view.zoom_km(), imw::MIN_KM_ACROSS, 1e-9);     // stops at the closest zoom
    for (int i = 0; i < 80; i++) imw::apply_command(Command::ZoomOut, view, ui);
    CHECK_NEAR(view.zoom_km(), imw::MAX_KM_ACROSS, 1e-9);     // and the widest

    // pan: a tenth of the screen; d looks east, w looks north, and the screen follows
    view = make_view(settings.home.lat, settings.home.lon, settings.zoom_km, 100, 30);
    imw::apply_command(Command::PanRight, view, ui);
    CHECK(view.centre().lon > settings.home.lon);
    CHECK_NEAR(view.centre().lat, settings.home.lat, 1e-9);
    double col, row;
    view.to_cell(settings.home, col, row);
    CHECK_NEAR(col, 50 - 10, 1e-6);                           // home is 10 columns left of the middle now
    imw::apply_command(Command::PanLeft, view, ui);
    CHECK_NEAR(view.centre().lon, settings.home.lon, 1e-9);
    imw::apply_command(Command::PanUp, view, ui);
    CHECK(view.centre().lat > settings.home.lat);
    view.to_cell(settings.home, col, row);
    CHECK_NEAR(row, 15 + 3, 0.01);                            // 3 rows (a tenth of 30) down from the middle (the scale shifts a hair with latitude)
    imw::apply_command(Command::PanDown, view, ui);
    imw::apply_command(Command::PanDown, view, ui);
    CHECK(view.centre().lat < settings.home.lat);

    // the pan step is the same fraction of the screen at any zoom, so it covers more ground when zoomed out
    View near = make_view(37.69, -97.34, 10, 100, 30), far = make_view(37.69, -97.34, 1000, 100, 30);
    const GeoPoint n0 = near.centre(), f0 = far.centre();
    imw::apply_command(Command::PanRight, near, ui);
    imw::apply_command(Command::PanRight, far, ui);
    CHECK(imw::distance_km(f0, far.centre()) > 50 * imw::distance_km(n0, near.centre()));
    CHECK_NEAR(imw::distance_km(n0, near.centre()), 1.0, 0.05);       // a tenth of 10 km

    // f follows the car; every move of your own stops it, zoom and the toggles do not
    {
        CHECK(imw::command_for_key('f') == Command::ToggleFollow && imw::command_for_key('F') == Command::ToggleFollow);
        imw::UiState following;
        CHECK(!following.follow);                                  // not following until you ask
        imw::apply_command(Command::ToggleFollow, view, following);
        CHECK(following.follow);
        imw::apply_command(Command::ToggleFollow, view, following);
        CHECK(!following.follow);
        for (Command stops : {Command::PanLeft, Command::PanRight, Command::PanUp, Command::PanDown}) {
            following.follow = true;
            imw::apply_command(stops, view, following);
            CHECK(!following.follow);
        }
        for (Command keeps : {Command::ZoomIn, Command::ZoomOut, Command::ToggleGraticule, Command::ToggleNames, Command::ToggleLegend, Command::None}) {
            following.follow = true;
            imw::apply_command(keeps, view, following);
            CHECK(following.follow);
        }
        // h turns heading up on and off, and nothing else touches it (not a move of your own, not following)
        CHECK(imw::command_for_key('h') == Command::ToggleHeadingUp && imw::command_for_key('H') == Command::ToggleHeadingUp);
        CHECK(!following.heading_up);                              // north up until you ask
        imw::apply_command(Command::ToggleHeadingUp, view, following);
        CHECK(following.heading_up);
        for (Command c : {Command::PanLeft, Command::PanRight, Command::PanUp, Command::PanDown, Command::ZoomIn, Command::ZoomOut,
                          Command::ToggleFollow, Command::ToggleGraticule, Command::ToggleNames, Command::ToggleLegend}) {
            imw::apply_command(c, view, following);
            CHECK(following.heading_up);
        }
        imw::jumped(following);
        CHECK(following.heading_up);
        imw::apply_command(Command::ToggleHeadingUp, view, following);
        CHECK(!following.heading_up);
        following.follow = true;
        imw::apply_command(Command::OpenGoto, view, following);       // opening the prompt is not a move yet
        CHECK(following.follow && following.want_goto);
        // the go-to box: giving up keeps following, jumping to a place stops it
        imw::jumped(following);
        CHECK(!following.follow);
        // and a Pan that is applied to a view moves it, so the zoom is the only thing a follower keeps
        View keep = make_view(37.0, -97.0, 50, 100, 30);
        following.follow = true;
        imw::apply_command(Command::ZoomIn, keep, following);
        CHECK(following.follow && keep.zoom_km() < 50);
    }

    // g shows and hides the grid
    CHECK(!ui.graticule);
    imw::apply_command(Command::ToggleGraticule, view, ui);
    CHECK(ui.graticule);
    imw::apply_command(Command::ToggleGraticule, view, ui);
    CHECK(!ui.graticule);

    // / and l ask for the go-to box, m for the window to save a place
    CHECK(imw::command_for_key('/') == Command::OpenGoto && imw::command_for_key('l') == Command::OpenGoto);
    CHECK(!ui.want_goto && !ui.want_save);
    imw::apply_command(Command::OpenGoto, view, ui);
    CHECK(ui.want_goto && !ui.want_save);
    imw::apply_command(Command::SavePlace, view, ui);
    CHECK(ui.want_save);

    // n shows and hides the city names (they start shown)
    CHECK(ui.names);
    imw::apply_command(Command::ToggleNames, view, ui);
    CHECK(!ui.names);
    imw::apply_command(Command::ToggleNames, view, ui);
    CHECK(ui.names);

    // k shows and hides the key to the rain (it starts shown)
    CHECK(ui.legend);
    imw::apply_command(Command::ToggleLegend, view, ui);
    CHECK(!ui.legend);
    imw::apply_command(Command::ToggleLegend, view, ui);
    CHECK(ui.legend);

    // --offline and other flags are taken out of the command line
    {
        char a0[] = "prog", a1[] = "--offline", a2[] = "--fps", a3[] = "10";
        char* argv[] = {a0, a1, a2, a3, nullptr};
        int argc = 4;
        CHECK(imw::take_flag(argc, argv, "--offline"));
        CHECK(argc == 3 && std::string(argv[1]) == "--fps" && std::string(argv[2]) == "10");
        CHECK(!imw::take_flag(argc, argv, "--offline"));
        CHECK(argc == 3);
    }
}

}  // namespace

int main() {
    view_tests();
    settings_tests();
    policy_tests();
    scheduler_tests();
    cache_tests();
    input_tests();
    if (failures == 0) std::printf("all tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures;
}
