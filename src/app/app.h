// App: the whole program apart from the window it runs in. It owns what the program knows (the settings, the base map, the view, what is
// shown) and builds one frame of ImGui at a time; whether that frame is drawn by a window of its own (GLFW and OpenGL) or sent to an
// imterm console is the business of main.cpp.
#pragma once

#include <chrono>
#include <memory>
#include <string>

#include "app/map_draw.h"
#include "app/overlay_draw.h"
#include "app/panels.h"
#include "app/radar_draw.h"
#include "app/textures.h"
#include "app/view_key.h"
#include "basemap.h"
#include "commands.h"
#include "gps_feed.h"
#include "map_geometry.h"
#include "orientation.h"
#include "car.h"
#include "my_places.h"
#include "radar_feed.h"
#include "settings.h"
#include "store.h"
#include "view.h"

namespace imw {

struct AppOptions {
    std::string settings_path;        // --settings FILE
    std::string basemap_path;         // --basemap FILE
    bool offline = false;             // --offline: ask the radar service for nothing
    bool no_cache = false;            // --no-cache: read and write nothing between runs
    bool stats = false;               // --stats: how big the drawing is and how long it took, on the view card
};

class App {
public:
    // Read the settings and the base map, and set up the view. Problems are noted for the notes window, never a reason to stop.
    void init(const AppOptions& options);

    // One frame of the program's windows: call between ImGui::NewFrame() and ImGui::Render().
    void frame();

    // Where the radar's picture gets its texture from (set before the first frame; the backend that draws the frames makes them).
    void set_texture_host(TextureHost* host) { radar_draw_.set_host(host); }

    bool quit_requested() const { return quit_; }
    // Something is moving (a drag, a map turning): the next frame is wanted soon, not only when something happens.
    bool animating() const { return animating_; }
    // For the tests, which have no time to wait: the program's clock runs this many seconds ahead from now on.
    void advance_clock(double seconds) { clock_offset_ += seconds; }
    // Save where you were looking.
    void shutdown();

    const Settings& settings() const { return settings_; }
    const View& view() const { return view_; }
    const UiState& ui() const { return ui_; }
    Panels& panels() { return panels_; }
    MyPlaces& places() { return places_; }

private:
    double now() const;
    double clock_offset_ = 0;
    void handle_keys();
    void handle_mouse();
    void remember_view(bool force);
    void draw_view_card();
    void draw_car();
    void draw_rain_card();

    AppOptions options_;
    Settings settings_;
    std::string notes_;                    // what went wrong at the start, one line each
    std::string cache_dir_;
    std::string settings_path_;            // where changed settings are saved
    BaseMap basemap_;
    MyPlaces places_;
    Panels panels_;
    Overlays overlays_{basemap_};
    View view_;
    UiState ui_;
    bool quit_ = false;
    bool animating_ = false;
    // the map as it was when a press on it began, and whether the car was followed: a press imterm takes for its own (a swipe to the next
    // console) arrives here as a drag first and is cancelled only when the swipe is known, so the drag is taken back
    View view_at_press_;
    bool follow_at_press_ = false;

    // the map as shapes, made again only when the view changes
    MapDraw map_draw_;
    ViewKey made_for_;
    bool have_geometry_ = false;
    int made_detail_ = -1;
    double made_ms_ = 0;

    // the car
    std::unique_ptr<GpsFeed> gps_;
    Car car_;
    HeadingSmoother heading_;
    double last_frame_time_ = 0;
    float view_card_right_ = 0, rain_card_left_ = 1e6f;      // where the cards at the two ends of the bottom edge end (from the frame before), for the scale bar

    // the rain
    std::unique_ptr<RadarStore> radar_store_;
    std::unique_ptr<RadarFeed> radar_;
    RadarDraw radar_draw_;
    double unix_at_start_ = 0;

    ViewState last_saved_;
    double last_save_time_ = 0;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
};

}  // namespace imw
