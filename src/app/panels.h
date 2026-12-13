// Panels: the program's windows over the map: the buttons (for a touch screen, or no keyboard), the go-to box, saving and listing places, the
// settings, the notes, and the card of keys. They are plain ImGui windows, so they look the same in a window of our own and in an imterm
// console. Everything they do goes through the same doors as the keys (commands.h, goto_search.h, my_places.h).
#pragma once

#include <string>
#include <vector>

#include "basemap.h"
#include "car.h"
#include "commands.h"
#include "goto_search.h"
#include "gps_feed.h"
#include "my_places.h"
#include "place_draft.h"
#include "settings.h"
#include "view.h"

namespace imw {

constexpr double HELP_SECONDS = 5;             // how long the card of keys stays after the last key press

// What the GPS says, for the driving card.
struct DrivingInfo {
    GpsState state = GpsState::Off;
    GpsFix fix;
    std::string problem;
    double age_seconds = 0;                    // how long ago the file was written
    const Car* car = nullptr;
    bool following = false;
};

// What the windows work on.
struct PanelEnv {
    View& view;
    UiState& ui;
    const BaseMap& map;
    MyPlaces& places;
    Settings& settings;
    const std::string& settings_path;          // where settings are saved
    const std::string& notes;                  // what went wrong at the start, one line each
    bool has_gps = false;                      // there is a GPS to follow (the follow and heading buttons are shown)
    DrivingInfo driving = DrivingInfo();
    double now = 0;
    bool* quit = nullptr;                      // the quit button sets it
};

class Panels {
public:
    // All the windows that are due, once a frame (after the map's own window).
    void frame(PanelEnv& env);

    // A key was pressed (the card of keys shows for a while).
    void key_pressed(double now) { last_key_ = now; notes_dismissed_ = true; }

    // Is a window open that takes typing (the go-to box, the place form, the settings)?
    bool typing_window_open() const { return goto_open_ || place_open_ || settings_open_; }
    bool goto_open() const { return goto_open_; }
    bool place_form_open() const { return place_open_; }
    bool places_open() const { return places_open_; }
    bool settings_open() const { return settings_open_; }

    void open_goto();
    void open_places() { places_open_ = true; confirm_delete_ = -1; places_problem_.clear(); }
    void open_settings(const Settings& current) { settings_open_ = true; edit_ = current; settings_message_.clear(); }
    void open_place_form(const View& view);
    void close_all();

    // Where the stack of cards on the right ends (so that another can go under it), set by frame().
    float right_stack_bottom() const { return right_bottom_; }

private:
    void toolbar(PanelEnv& env);
    void goto_box(PanelEnv& env);
    void place_form(PanelEnv& env);
    void places_list(PanelEnv& env);
    void settings_window(PanelEnv& env);
    void right_stack(PanelEnv& env);
    void refresh_suggestions(PanelEnv& env);

    bool menu_open_ = true;
    bool menu_decided_ = false;

    bool goto_open_ = false, goto_focus_ = false;
    std::string typed_;
    std::vector<Suggestion> suggestions_;
    std::string suggested_for_;
    bool suggestions_made_ = false;
    int selected_ = 0;
    std::string goto_problem_;

    bool place_open_ = false, place_focus_ = false;
    PlaceDraft draft_;
    std::string place_problem_;
    int place_bad_field_ = -1;

    bool places_open_ = false;
    int confirm_delete_ = -1;
    std::string places_problem_;

    bool settings_open_ = false;
    Settings edit_;
    std::string settings_message_;
    bool settings_message_bad_ = false;

    double last_key_ = 0;
    bool notes_dismissed_ = false;
    bool keys_pinned_ = false;
    float right_bottom_ = 0;
};

}  // namespace imw
