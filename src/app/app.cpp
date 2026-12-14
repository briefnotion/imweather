#include "app/app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "app/theme.h"
#include "imgui.h"
#include "rain_colours.h"

namespace imw {

double App::now() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count() + clock_offset_; }

void App::init(const AppOptions& options) {
    options_ = options;
    settings_ = load_settings(options.settings_path, notes_);
    {
        const std::string file = find_basemap_file(options.basemap_path);
        std::string problem;
        if (file.empty()) notes_ += "no base map file (data/basemap.bin): there will be no ground\n";
        else if (!load_basemap(file, basemap_, problem)) notes_ += "base map: " + problem + "\n";
    }

    {
        // your places: beside the settings file when that is yours to keep things beside, else in the config folder; the terminal
        // version's places are read when we have none of our own, and never written
        std::string own = config_dir().empty() ? "places.json" : config_dir() + "/places.json";
        if (!options.settings_path.empty() || settings_.source == "settings.json") own = places_path(settings_.source);
        const std::string fallback = vtweather_config_dir().empty() ? "" : vtweather_config_dir() + "/places.json";
        std::string problem;
        if (!places_.load(own, problem, fallback)) notes_ += "saved places: " + problem + "\n";
        settings_path_ = settings_save_path(settings_, !options.settings_path.empty());
    }

    view_.set_cell_aspect(1.0);                       // a unit of the view is a pixel
    view_.set_centre(settings_.home);
    view_.set_zoom_km(settings_.zoom_km);
    view_.set_size(1000, 700);

    cache_dir_ = options.no_cache ? "" : (settings_.cache_dir.empty() ? default_cache_dir() : settings_.cache_dir);
    ViewState saved;
    if (settings_.remember_view && !cache_dir_.empty() && load_view_state(cache_dir_, saved)) {
        view_.set_centre(saved.centre);
        view_.set_zoom_km(saved.zoom_km);
        ui_.graticule = saved.graticule;
        ui_.names = saved.names;
        ui_.legend = saved.legend;
    }
    unix_at_start_ = (double)std::time(nullptr);
    if (!cache_dir_.empty()) radar_store_ = std::make_unique<RadarStore>(cache_dir_);
    radar_ = std::make_unique<RadarFeed>(settings_, radar_store_.get(), unix_at_start_);
    radar_->set_offline(options.offline);

    gps_ = std::make_unique<GpsFeed>(settings_.gps_file);
    car_ = Car(settings_.moving_mph);

    last_saved_.centre = view_.centre();
    last_saved_.zoom_km = view_.zoom_km();
    last_saved_.graticule = ui_.graticule;
    last_saved_.names = ui_.names;
    last_saved_.legend = ui_.legend;
}

void App::remember_view(bool force) {
    if (cache_dir_.empty() || !settings_.remember_view) return;
    const double t = now();
    if (!force && t - last_save_time_ < 30) return;
    last_save_time_ = t;
    ViewState state;
    state.centre = view_.centre();
    state.zoom_km = view_.zoom_km();
    state.graticule = ui_.graticule;
    state.names = ui_.names;
    state.legend = ui_.legend;
    if (state.centre.lat == last_saved_.centre.lat && state.centre.lon == last_saved_.centre.lon && state.zoom_km == last_saved_.zoom_km &&
        state.graticule == last_saved_.graticule && state.names == last_saved_.names && state.legend == last_saved_.legend)
        return;
    std::string ignored;
    save_view_state(cache_dir_, state, ignored);
    last_saved_ = state;
}

void App::shutdown() { remember_view(true); }

void App::handle_keys() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;                                   // typing in a box: a q is a letter
    for (int i = 0; i < io.InputQueueCharacters.Size; i++) {
        const ImWchar c = io.InputQueueCharacters[i];
        panels_.key_pressed(now());
        if (c == 'q' || c == 'Q') { quit_ = true; continue; }
        if (c < 128) apply_command(command_for_key((char)c), view_, ui_);
        if (ui_.want_goto || ui_.want_save) {            // a window opens that takes the typing: what came after the key is for it (and the key itself is not)
            io.InputQueueCharacters.resize(0);
            break;
        }
    }
    const struct { ImGuiKey key; Command command; } arrows[] = {
        {ImGuiKey_UpArrow, Command::PanUp}, {ImGuiKey_DownArrow, Command::PanDown},
        {ImGuiKey_LeftArrow, Command::PanLeft}, {ImGuiKey_RightArrow, Command::PanRight}};
    for (const auto& a : arrows)
        if (ImGui::IsKeyPressed(a.key, true)) { apply_command(a.command, view_, ui_); panels_.key_pressed(now()); }
}

void App::handle_mouse() {
    ImGuiIO& io = ImGui::GetIO();
    // the map is one window the size of the screen, behind all the others; what it is given is what no other window took
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::Begin("##map", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav |
                                       ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::InvisibleButton("##mapbutton", io.DisplaySize, ImGuiButtonFlags_MouseButtonLeft);
    const bool hovered = ImGui::IsItemHovered();
    animating_ = false;
    if (ImGui::IsItemActivated()) {
        view_at_press_ = view_;
        follow_at_press_ = ui_.follow;
    }
    if (ImGui::IsItemDeactivated() && !ImGui::IsMousePosValid(&io.MousePos)) {
        // the press ended with no pointer: imterm cancelled it (a swipe or a long press was the console's), so it was never a drag of the map
        view_ = view_at_press_;
        ui_.follow = follow_at_press_;
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0)) {
        if (io.MouseDelta.x != 0 || io.MouseDelta.y != 0) {
            view_.pan_cells(-io.MouseDelta.x, -io.MouseDelta.y);
            ui_.follow = false;
        }
        animating_ = true;
    }
    if (hovered && io.MouseWheel != 0) {
        // the place under the pointer stays under it
        const GeoPoint under = view_.at(io.MousePos.x, io.MousePos.y);
        view_.zoom(std::pow(ZOOM_STEP, io.MouseWheel));
        double x, y;
        view_.to_cell(under, x, y);
        view_.pan_cells(x - io.MousePos.x, y - io.MousePos.y);
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void App::frame() {
    ImGuiIO& io = ImGui::GetIO();
    const int width = std::max(1, (int)io.DisplaySize.x), height = std::max(1, (int)io.DisplaySize.y);
    if (width != view_.cols() || height != view_.rows()) view_.set_size(width, height);

    handle_keys();
    handle_mouse();

    // where the car is, and the map follows it if it is meant to
    {
        const double t = now();
        const double unix_now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count() + clock_offset_;
        gps_->update(unix_now);
        car_.update(gps_->state(), gps_->fix());
        const double target = heading_target(ui_.heading_up, ui_.follow, car_);
        view_.set_heading(heading_.update(target, std::max(0.0, t - last_frame_time_)));
        last_frame_time_ = t;
        follow_car(ui_.follow, car_, view_);
        if (!animating_ && view_.heading() != target) animating_ = true;       // the map is still turning
    }

    radar_->update(view_, now());
    radar_draw_.update(*radar_, view_);

    // the map as shapes, again if the view is not the one they were made for
    const ViewKey key = ViewKey::of(view_);
    if (!have_geometry_ || !(key == made_for_)) {
        const auto start = std::chrono::steady_clock::now();
        const MapGeometry geometry = build_map_geometry(basemap_, view_);
        map_draw_.set(geometry);
        made_detail_ = geometry.detail;
        made_for_ = key;
        have_geometry_ = true;
        made_ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }

    overlays_.update(view_, ui_.graticule, ui_.names);

    ImDrawList* list = ImGui::GetBackgroundDrawList();
    list->AddRectFilled(ImVec2(0, 0), io.DisplaySize, ink(COLOUR_WATER));
    map_draw_.draw_ground(list, ImVec2(0, 0));
    radar_draw_.draw_picture(list, view_);
    if (ui_.graticule) overlays_.draw_grid(list);
    map_draw_.draw_lines(list, ImVec2(0, 0));
    radar_draw_.draw_contours(list);
    overlays_.draw_names(list, view_, places_.all(), ui_.names);
    overlays_.draw_scale(list, view_, view_card_right_, rain_card_left_);

    draw_car();

    PanelEnv env{view_, ui_, basemap_, places_, settings_, settings_path_, notes_};
    env.now = now();
    env.has_gps = gps_->state() != GpsState::Off;
    env.driving = DrivingInfo{gps_->state(), gps_->fix(), gps_->problem(), gps_->age(std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count() + clock_offset_), &car_, ui_.follow};
    env.quit = &quit_;
    panels_.frame(env);
    draw_view_card();
    draw_rain_card();
    remember_view(false);
}

// The car: an arrow while it moves (pointing the way it goes, on the map as it is turned), a ring while it is slow or stopped.
void App::draw_car() {
    if (!car_.visible()) return;
    double x, y;
    view_.to_cell(car_.position(), x, y);
    const float size = ImGui::GetFontSize() * 1.1f;
    if (x < -size || y < -size || x > view_.cols() + size || y > view_.rows() + size) return;
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    const ImU32 fill = IM_COL32(255, 255, 255, 255), outline = IM_COL32(0, 0, 0, 230);
    if (car_.arrow()) {
        const double angle = (car_.heading() - view_.heading()) * 3.14159265358979323846 / 180.0;
        const double c = std::cos(angle), s = std::sin(angle);
        const auto at = [&](double px, double py) { return ImVec2((float)(x + size * (px * c - py * s)), (float)(y + size * (px * s + py * c))); };
        const ImVec2 tip = at(0, -1), right = at(0.55, 0.8), notch = at(0, 0.4), left = at(-0.55, 0.8);
        list->AddTriangleFilled(tip, right, notch, fill);
        list->AddTriangleFilled(tip, notch, left, fill);
        const ImVec2 shape[4] = {tip, right, notch, left};
        list->AddPolyline(shape, 4, outline, ImDrawFlags_Closed, 2.0f);
    } else {
        list->AddCircleFilled(ImVec2((float)x, (float)y), size * 0.45f, fill);
        list->AddCircle(ImVec2((float)x, (float)y), size * 0.45f, outline, 0, 2.0f);
    }
}

// Where the map is looking, and which way is up.
void App::draw_view_card() {
    ImGui::SetNextWindowPos(ImVec2(12, ImGui::GetIO().DisplaySize.y - 12), ImGuiCond_Always, ImVec2(0, 1));
    ImGui::Begin("view", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoNav);
    view_card_right_ = 12 + ImGui::GetWindowWidth();
    const GeoPoint c = view_.centre();
    ImGui::Text("centre %.3f%c %.3f%c", std::fabs(c.lat), c.lat >= 0 ? 'N' : 'S', std::fabs(c.lon), c.lon >= 0 ? 'E' : 'W');
    ImGui::TextColored(ImColor(ink(COLOUR_TEXT_DIM)), "%.0f km (%.0f mi) across", view_.zoom_km(), view_.zoom_km() / 1.609344);
    const bool turned = view_.heading() > 0.5 && view_.heading() < 359.5;
    if (turned) ImGui::TextColored(ImColor(ink(COLOUR_TEXT_DIM)), "heading up (%.0f degrees)", view_.heading());
    else ImGui::TextColored(ImColor(ink(COLOUR_TEXT_DIM)), "%s", ui_.heading_up ? "heading up (north up while slow)" : "north up");
    if (options_.stats) {
        ImGui::TextColored(ImColor(ink(COLOUR_TEXT_DIM)), "map: detail %d, %zu fill vertices, %zu line points, %.1f ms", made_detail_, map_draw_.vertices(),
                           map_draw_.line_points(), made_ms_);
        ImGui::TextColored(ImColor(ink(COLOUR_TEXT_DIM)), "rain: %zu contour points, %.1f ms", radar_draw_.contour_points(), radar_draw_.contour_ms());
    }
    ImGui::End();
}

// The radar's own words about how it is going, and (with the k key) the key to the colours.
void App::draw_rain_card() {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 12, io.DisplaySize.y - 12), ImGuiCond_Always, ImVec2(1, 1));
    ImGui::Begin("rain", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                      ImGuiWindowFlags_NoTitleBar);
    rain_card_left_ = io.DisplaySize.x - 12 - ImGui::GetWindowWidth();
    ImGui::TextColored(ImColor(ink(radar_->failing() ? COLOUR_AMBER : COLOUR_TEXT_DIM)), "%s", radar_->status(now()).c_str());
    if (ui_.legend) {
        const float width = std::max(ImGui::GetFontSize() * 22, ImGui::GetContentRegionAvail().x), bar = ImGui::GetFontSize() * 0.8f;
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImDrawList* list = ImGui::GetWindowDrawList();
        const int steps = 56;
        for (int i = 0; i < steps; i++) {
            const RainLook look = rain_look((int)(FAINTEST_DBZ + (STRONGEST_DBZ - FAINTEST_DBZ) * i / (steps - 1)));
            list->AddRectFilled(ImVec2(at.x + width * i / steps, at.y), ImVec2(at.x + width * (i + 1) / steps + 1, at.y + bar), IM_COL32(look.r, look.g, look.b, 255));
        }
        static const char* const names[RAIN_BANDS] = {"light", "moderate", "heavy", "severe"};
        for (int b = 0; b < RAIN_BANDS; b++) {
            const float x = at.x + width * (float)((RAIN_BAND_MIN_DBZ[b] - FAINTEST_DBZ) / (STRONGEST_DBZ - FAINTEST_DBZ));
            const BandColour c = band_colour(b);
            list->AddLine(ImVec2(x, at.y - 2), ImVec2(x, at.y + bar + 2), IM_COL32(c.r, c.g, c.b, 255), 2.0f);
            list->AddText(ImVec2(x + 3, at.y + bar + 2 + (b % 2) * ImGui::GetFontSize()), IM_COL32(c.r, c.g, c.b, 255), names[b]);       // the labels take turns, so that close ones do not overlap
        }
        ImGui::Dummy(ImVec2(width, bar + ImGui::GetFontSize() * 2 + 6));
    }
    ImGui::End();
}

}  // namespace imw
