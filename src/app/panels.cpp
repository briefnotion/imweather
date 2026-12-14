#include "app/panels.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "app/theme.h"
#include "imgui.h"

namespace imw {

namespace {

// (Functions, not constants: the colours change with the screen the program is in.)
ImVec4 amber() { return ImColor(ink(COLOUR_AMBER)); }
ImVec4 dim() { return ImColor(ink(COLOUR_TEXT_DIM)); }
ImVec4 on_colour() { return ImColor(themed(imterm_theme::BASE_BLUE, imterm_theme::ROLE_ACTIVE, IM_COL32(36, 97, 143, 255))); }

constexpr ImGuiWindowFlags CARD_FLAGS = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoNav;
constexpr ImGuiWindowFlags BOX_FLAGS = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse;

// An edit box for a std::string (ImGui wants a buffer).
bool input_text(const char* label, std::string& text, size_t max_length, ImGuiInputTextFlags flags = 0, const char* hint = nullptr) {
    char buffer[256];
    std::snprintf(buffer, sizeof buffer, "%s", text.c_str());
    const bool entered = hint ? ImGui::InputTextWithHint(label, hint, buffer, std::min(sizeof buffer, max_length + 1), flags)
                              : ImGui::InputText(label, buffer, std::min(sizeof buffer, max_length + 1), flags);
    text = buffer;
    return entered;
}

// A big button (the finger is not the pointer).
bool big_button(const char* label, bool on = false, float width = 0) {
    const float height = ImGui::GetFontSize() * 2.3f;
    if (on) ImGui::PushStyleColor(ImGuiCol_Button, on_colour());
    const bool pressed = ImGui::Button(label, ImVec2(width, height));
    if (on) ImGui::PopStyleColor();
    return pressed;
}

float em() { return ImGui::GetFontSize(); }

}  // namespace

void Panels::open_goto() {
    goto_open_ = true;
    goto_focus_ = true;
    typed_.clear();
    goto_problem_.clear();
    suggestions_made_ = false;
    selected_ = 0;
}

void Panels::open_place_form(const View& view) {
    draft_ = new_place_draft(view);
    place_open_ = true;
    place_focus_ = true;
    place_problem_.clear();
    place_bad_field_ = -1;
}

void Panels::close_all() {
    goto_open_ = place_open_ = places_open_ = settings_open_ = false;
}

void Panels::frame(PanelEnv& env) {
    if (!menu_decided_) {                                   // a small window starts with the short menu
        menu_open_ = ImGui::GetIO().DisplaySize.y >= em() * 38;
        menu_decided_ = true;
    }
    if (env.ui.want_goto) { env.ui.want_goto = false; open_goto(); }
    if (env.ui.want_save) { env.ui.want_save = false; open_place_form(env.view); }
    toolbar(env);
    right_stack(env);
    if (goto_open_) goto_box(env);
    if (place_open_) place_form(env);
    if (places_open_) places_list(env);
    if (settings_open_) settings_window(env);
}

void Panels::toolbar(PanelEnv& env) {
    ImGui::SetNextWindowPos(ImVec2(12, 12));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6, 6));
    ImGui::Begin("##toolbar", nullptr, CARD_FLAGS);
    const float half = em() * 2.6f, full = half * 2 + 6;
    if (big_button("+", false, half)) apply_command(Command::ZoomIn, env.view, env.ui);
    ImGui::SameLine();
    if (big_button("-", false, half)) apply_command(Command::ZoomOut, env.view, env.ui);
    if (big_button(menu_open_ ? "Menu  <" : "Menu  >", false, full)) menu_open_ = !menu_open_;
    if (menu_open_) {
        if (big_button("Go to", goto_open_, full)) { if (goto_open_) goto_open_ = false; else open_goto(); }
        if (big_button("Save place", place_open_, full)) { if (place_open_) place_open_ = false; else open_place_form(env.view); }
        if (big_button("Places", places_open_, full)) { if (places_open_) places_open_ = false; else open_places(); }
        if (big_button("Grid", env.ui.graticule, full)) apply_command(Command::ToggleGraticule, env.view, env.ui);
        if (big_button("Names", env.ui.names, full)) apply_command(Command::ToggleNames, env.view, env.ui);
        if (big_button("Rain key", env.ui.legend, full)) apply_command(Command::ToggleLegend, env.view, env.ui);
        if (env.has_gps) {
            if (big_button("Follow car", env.ui.follow, full)) apply_command(Command::ToggleFollow, env.view, env.ui);
            if (big_button("Heading up", env.ui.heading_up, full)) apply_command(Command::ToggleHeadingUp, env.view, env.ui);
        }
        if (big_button("Keys", keys_pinned_, full)) keys_pinned_ = !keys_pinned_;
        if (big_button("Settings", settings_open_, full)) { if (settings_open_) settings_open_ = false; else open_settings(env.settings); }
        if (env.quit && big_button("Quit", false, full)) *env.quit = true;
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

// ---- the stack of cards on the right: the driving card, the notes, then the keys

namespace {

// What the GPS says, in miles per hour and feet. Nothing (no card) when there is no GPS to talk about.
void driving_card(const PanelEnv& env, float& y) {
    const DrivingInfo& d = env.driving;
    if (d.state == GpsState::Off || d.state == GpsState::NoFile || d.car == nullptr) return;
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 12, y), ImGuiCond_Always, ImVec2(1, 0));
    ImGui::Begin("driving", nullptr, CARD_FLAGS);
    const bool good = d.state == GpsState::Fix;
    ImGui::TextColored(good ? dim() : amber(), "%s", d.following ? "driving, following" : "driving");
    char position[80];
    std::snprintf(position, sizeof position, "%.4f%c %.4f%c", std::fabs(d.fix.lat), d.fix.lat >= 0 ? 'N' : 'S', std::fabs(d.fix.lon), d.fix.lon >= 0 ? 'E' : 'W');
    if (good) {
        ImGui::TextColored(dim(), "%s", position);
        if (d.car->arrow()) ImGui::Text("%.0f mph   heading %.0f\xC2\xB0 %s", d.car->speed_mph(), d.car->heading(), compass_name(d.car->heading()));
        else ImGui::Text("%.0f mph", d.car->speed_mph());
        ImGui::TextColored(dim(), "%ld ft   %d satellites", std::lround(d.fix.altitude_m * METERS_TO_FEET), d.fix.satellites);
    } else if (d.state == GpsState::NoFix) {
        ImGui::TextColored(amber(), "no fix yet");
        ImGui::TextColored(dim(), "%d satellites", d.fix.satellites);
    } else if (d.state == GpsState::Stale) {
        ImGui::TextColored(amber(), "lost, nothing for %d s", (int)std::max(0.0, d.age_seconds));
        ImGui::TextColored(dim(), "last known %s", position);
    } else {
        ImGui::TextColored(amber(), "unreadable");
        ImGui::TextColored(dim(), "%s", d.problem.c_str());
    }
    y += ImGui::GetWindowHeight() + 8;
    ImGui::End();
}

}  // namespace

void Panels::right_stack(PanelEnv& env) {
    const ImGuiIO& io = ImGui::GetIO();
    float y = 12;
    driving_card(env, y);
    if (!env.notes.empty() && !notes_dismissed_) {
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 12, y), ImGuiCond_Always, ImVec2(1, 0));
        ImGui::Begin("notes", nullptr, CARD_FLAGS);
        ImGui::TextColored(amber(), "notes");
        size_t start = 0;
        while (start < env.notes.size()) {
            size_t end = env.notes.find('\n', start);
            if (end == std::string::npos) end = env.notes.size();
            if (end > start) ImGui::TextColored(amber(), "%s", env.notes.substr(start, end - start).c_str());
            start = end + 1;
        }
        y += ImGui::GetWindowHeight() + 8;
        ImGui::End();
    }
    if (keys_pinned_ || (!typing_window_open() && env.now - last_key_ < HELP_SECONDS)) {
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 12, y), ImGuiCond_Always, ImVec2(1, 0));
        ImGui::Begin("keys", nullptr, CARD_FLAGS);
        ImGui::TextColored(dim(), "keys");
        const struct { const char* key; const char* what; } keys[] = {
            {"+ -", "zoom"}, {"arrows, w a s d", "move"}, {"/", "go to"}, {"m", "save place"}, {"f", "follow the car"},
            {"h", "heading up"}, {"g", "grid"}, {"n", "city names"}, {"k", "key to the rain"}, {"q", "quit"}};
        if (ImGui::BeginTable("##keys", 2, ImGuiTableFlags_SizingFixedFit)) {
            for (const auto& k : keys) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(k.key);
                ImGui::TableNextColumn();
                ImGui::TextColored(dim(), "%s", k.what);
            }
            ImGui::EndTable();
        }
        ImGui::TextColored(dim(), "mouse: drag to move, wheel to zoom");
        y += ImGui::GetWindowHeight() + 8;
        ImGui::End();
    }
    right_bottom_ = y;
}

// ---- go to

void Panels::refresh_suggestions(PanelEnv& env) {
    if (suggestions_made_ && suggested_for_ == typed_) return;
    suggestions_ = suggestions(env.map, &env.places.all(), typed_);
    suggested_for_ = typed_;
    suggestions_made_ = true;
    selected_ = 0;
}

void Panels::goto_box(PanelEnv& env) {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 12), ImGuiCond_Always, ImVec2(0.5f, 0));
    ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(io.DisplaySize.x - 24, em() * 30), 0), ImVec2(io.DisplaySize.x - 24, io.DisplaySize.y - 24));
    bool open = true;
    ImGui::Begin("Go to", &open, BOX_FLAGS);
    refresh_suggestions(env);
    if (goto_focus_) { ImGui::SetKeyboardFocusHere(); goto_focus_ = false; }
    ImGui::SetNextItemWidth(-1);
    const bool entered = input_text("##typed", typed_, MAX_TYPED, ImGuiInputTextFlags_EnterReturnsTrue, "a city, a saved place, or latitude longitude");
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && selected_ + 1 < (int)suggestions_.size()) selected_++;
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && selected_ > 0) selected_--;

    bool go = entered;
    const Suggestion* chosen = suggestions_.empty() ? nullptr : &suggestions_[(size_t)std::min(selected_, (int)suggestions_.size() - 1)];
    for (size_t i = 0; i < suggestions_.size(); i++) {
        const Suggestion& s = suggestions_[i];
        char label[96];
        std::snprintf(label, sizeof label, "%s%s##s%zu", s.name.c_str(), s.mine >= 0 ? "   (saved place)" : "", i);
        if (ImGui::Selectable(label, (int)i == selected_, 0, ImVec2(0, em() * 1.9f))) {
            selected_ = (int)i;
            chosen = &s;
            go = true;
        }
    }
    if (!goto_problem_.empty()) ImGui::TextColored(amber(), "%s", goto_problem_.c_str());
    if (go) {
        std::string why;
        if (goto_place(env.view, typed_, chosen, why)) {
            jumped(env.ui);
            open = false;
        } else {
            goto_problem_ = why;
            goto_focus_ = true;
        }
    }
    if (big_button("Go", false, em() * 6)) {
        std::string why;
        if (goto_place(env.view, typed_, chosen, why)) { jumped(env.ui); open = false; }
        else goto_problem_ = why;
    }
    ImGui::SameLine();
    if (big_button("Cancel", false, em() * 6)) open = false;
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) open = false;
    ImGui::End();
    if (!open) goto_open_ = false;
}

// ---- save and change a place

void Panels::place_form(PanelEnv& env) {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 12), ImGuiCond_Always, ImVec2(0.5f, 0));
    ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(io.DisplaySize.x - 24, em() * 26), 0), ImVec2(io.DisplaySize.x - 24, io.DisplaySize.y - 24));
    bool open = true;
    ImGui::Begin(draft_.editing >= 0 ? "Change place" : "Save place", &open, BOX_FLAGS);
    const auto field = [&](const char* title, std::string& text, size_t limit, int which) {
        if (place_bad_field_ == which) ImGui::TextColored(amber(), "%s", title);
        else ImGui::TextUnformatted(title);
        ImGui::SetNextItemWidth(-1);
        if (place_focus_ && which == PlaceDraft::NAME) { ImGui::SetKeyboardFocusHere(); place_focus_ = false; }
        const std::string id = std::string("##f") + std::to_string(which);
        return input_text(id.c_str(), text, limit);
    };
    field("Name", draft_.name, MAX_PLACE_NAME, PlaceDraft::NAME);
    field("Latitude (N positive)", draft_.lat, MAX_DEGREES_TYPED, PlaceDraft::LAT);
    field("Longitude (E positive)", draft_.lon, MAX_DEGREES_TYPED, PlaceDraft::LON);
    ImGui::TextColored(dim(), "shows %.0f km across when you go to it", draft_.zoom_km);
    if (!place_problem_.empty()) ImGui::TextColored(amber(), "%s", place_problem_.c_str());

    const bool enter = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Enter);
    if (big_button("Save", false, em() * 6) || enter) {
        MyPlace place;
        PlaceDraft::Field bad = PlaceDraft::NAME;
        std::string why;
        if (!draft_to_place(draft_, place, bad, why)) {
            place_problem_ = why;
            place_bad_field_ = bad;
        } else {
            const bool saved = draft_.editing >= 0 ? env.places.replace(draft_.editing, place, why) : env.places.add(place, why);
            if (saved) open = false;
            else { place_problem_ = why; place_bad_field_ = -1; }
        }
    }
    ImGui::SameLine();
    if (big_button("Cancel", false, em() * 6)) open = false;
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) open = false;
    ImGui::End();
    if (!open) place_open_ = false;
}

void Panels::places_list(PanelEnv& env) {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(io.DisplaySize.x - 24, em() * 28), 0), ImVec2(io.DisplaySize.x - 24, io.DisplaySize.y - 24));
    bool open = true;
    ImGui::Begin("Saved places", &open, BOX_FLAGS);
    const std::vector<MyPlace>& all = env.places.all();
    if (all.empty()) ImGui::TextColored(dim(), "none yet: the Save place button keeps the middle of the map");
    int remove = -1;
    for (int i = 0; i < (int)all.size(); i++) {
        ImGui::PushID(i);
        const MyPlace& place = all[(size_t)i];
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(place.name.c_str());
        ImGui::SameLine(em() * 11);
        if (ImGui::Button("Go", ImVec2(em() * 3, em() * 2))) {
            env.view.set_centre(place.at);
            env.view.set_zoom_km(place.zoom_km);
            jumped(env.ui);
        }
        ImGui::SameLine();
        if (ImGui::Button("Change", ImVec2(em() * 4.5f, em() * 2))) {
            draft_ = edit_place_draft(place, i);
            place_open_ = true;
            place_focus_ = true;
            place_problem_.clear();
            place_bad_field_ = -1;
        }
        ImGui::SameLine();
        if (confirm_delete_ == i) {
            if (ImGui::Button("Sure?", ImVec2(em() * 4.5f, em() * 2))) remove = i;
        } else if (ImGui::Button("Delete", ImVec2(em() * 4.5f, em() * 2))) {
            confirm_delete_ = i;
        }
        ImGui::PopID();
    }
    if (remove >= 0) {
        std::string why;
        if (!env.places.remove(remove, why)) places_problem_ = why;
        else places_problem_.clear();
        confirm_delete_ = -1;
    }
    if (!places_problem_.empty()) ImGui::TextColored(amber(), "%s", places_problem_.c_str());
    if (big_button("Close", false, em() * 6)) open = false;
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) open = false;
    ImGui::End();
    if (!open) places_open_ = false;
}

// ---- settings

void Panels::settings_window(PanelEnv& env) {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(std::min(io.DisplaySize.x - 24, em() * 30), 0), ImVec2(io.DisplaySize.x - 24, io.DisplaySize.y - 24));
    bool open = true;
    ImGui::Begin("Settings", &open, BOX_FLAGS);
    ImGui::TextColored(dim(), "read from: %s", env.settings.source.c_str());
    ImGui::TextColored(dim(), "saved to: %s", env.settings_path.empty() ? "(nowhere)" : env.settings_path.c_str());
    ImGui::Separator();

    ImGui::TextUnformatted("Where the map starts");
    input_text("Name##home", edit_.place_name, 40);
    double lat = edit_.home.lat, lon = edit_.home.lon;
    ImGui::SetNextItemWidth(em() * 9);
    ImGui::InputDouble("Latitude", &lat, 0, 0, "%.4f");
    ImGui::SetNextItemWidth(em() * 9);
    ImGui::InputDouble("Longitude", &lon, 0, 0, "%.4f");
    ImGui::SetNextItemWidth(em() * 9);
    ImGui::InputDouble("Km across", &edit_.zoom_km, 0, 0, "%.0f");
    edit_.home.lat = std::min(std::max(lat, -MAX_CENTRE_LATITUDE), MAX_CENTRE_LATITUDE);
    edit_.home.lon = std::min(std::max(lon, -180.0), 180.0);
    edit_.zoom_km = std::min(std::max(edit_.zoom_km, MIN_KM_ACROSS), MAX_KM_ACROSS);
    if (ImGui::Button("Use the middle of the map", ImVec2(0, em() * 2))) {
        edit_.home = env.view.centre();
        edit_.zoom_km = env.view.zoom_km();
    }
    ImGui::Separator();
    ImGui::Checkbox("Start where I was looking last time", &edit_.remember_view);
    int refresh = edit_.refresh_minutes;
    ImGui::SetNextItemWidth(em() * 9);
    ImGui::InputInt("Radar refresh, minutes", &refresh);
    edit_.refresh_minutes = std::min(std::max(refresh, MIN_REFRESH_MINUTES), 24 * 60);
    input_text("Contact (for the radar service)", edit_.contact, 80, 0, "an email or a web address");
    input_text("GPS file", edit_.gps_file, 120, 0, "empty: no GPS");
    ImGui::SetNextItemWidth(em() * 9);
    ImGui::InputDouble("Moving from (mph)", &edit_.moving_mph, 0, 0, "%.1f");
    edit_.moving_mph = std::min(std::max(edit_.moving_mph, 1.0), 30.0);

    if (!settings_message_.empty()) ImGui::TextColored(settings_message_bad_ ? amber() : ImVec4(0.5f, 0.85f, 0.55f, 1), "%s", settings_message_.c_str());
    if (big_button("Save", false, em() * 6)) {
        std::string error;
        if (save_settings(env.settings_path, edit_, error)) {
            env.settings.remember_view = edit_.remember_view;      // these two take effect at once
            env.settings.moving_mph = edit_.moving_mph;
            settings_message_ = "Saved. The rest applies the next time imweather starts.";
            settings_message_bad_ = false;
        } else {
            settings_message_ = error;
            settings_message_bad_ = true;
        }
    }
    ImGui::SameLine();
    if (big_button("Close", false, em() * 6)) open = false;
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) open = false;
    ImGui::End();
    if (!open) settings_open_ = false;
}

}  // namespace imw
