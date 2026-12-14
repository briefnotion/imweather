#include "app/overlay_draw.h"

#include <algorithm>
#include <cmath>

#include "app/theme.h"
#include "scale.h"

namespace imw {

namespace {

constexpr ImU32 COLOUR_GRID = IM_COL32(90, 135, 175, 70);
constexpr ImU32 COLOUR_GRID_LABEL = IM_COL32(110, 160, 205, 255);
constexpr ImU32 COLOUR_OWN = IM_COL32(120, 235, 235, 255);
constexpr ImU32 COLOUR_SHADOW = IM_COL32(0, 0, 0, 200);

void shadowed_text(ImDrawList* list, ImVec2 at, ImU32 colour, const char* text) {
    list->AddText(ImVec2(at.x + 1, at.y + 1), COLOUR_SHADOW, text);
    list->AddText(at, colour, text);
}

struct Rect {
    double x0, y0, x1, y1;
    bool touches(const Rect& o, double gap) const { return x0 < o.x1 + gap && x1 > o.x0 - gap && y0 < o.y1 + gap && y1 > o.y0 - gap; }
};

}  // namespace

void Overlays::update(const View& view, bool want_grid, bool want_names) {
    if (want_grid) {
        const ViewKey key = ViewKey::of(view);
        if (!have_grid_ || !(key == grid_key_)) {
            grid_ = make_grid(view);
            grid_key_ = key;
            have_grid_ = true;
        }
    }
    if (want_names) {
        labels_.update(view, [](const std::string& text) { return (double)ImGui::CalcTextSize(text.c_str()).x; }, (double)ImGui::GetTextLineHeight());
    }
}

void Overlays::draw_grid(ImDrawList* list) const {
    std::vector<ImVec2> points;
    for (const auto& line : grid_.lines) {
        points.clear();
        for (const CellPoint& p : line) points.push_back(ImVec2((float)p.col, (float)p.row));
        list->AddPolyline(points.data(), (int)points.size(), ink(COLOUR_GRID), ImDrawFlags_None, 1.0f);
    }
    const float height = ImGui::GetTextLineHeight();
    for (const GridLabel& label : grid_.labels) {
        // latitudes sit just above their line, at the left; longitudes just right of theirs, at the bottom
        const ImVec2 at = label.latitude ? ImVec2((float)label.x, (float)label.y - height - 1) : ImVec2((float)label.x + 3, (float)label.y - height);
        shadowed_text(list, at, ink(COLOUR_GRID_LABEL), label.text.c_str());
    }
}

void Overlays::draw_names(ImDrawList* list, const View& view, const std::vector<MyPlace>& mine, bool cities) const {
    const float height = ImGui::GetTextLineHeight();
    std::vector<Rect> taken;
    for (const MyPlace& place : mine) {
        double x, y;
        view.to_cell(place.at, x, y);
        if (!(x >= 0 && y >= 0 && x < view.cols() && y < view.rows())) continue;
        const double width = ImGui::CalcTextSize(place.name.c_str()).x;
        double text_x = x + LABEL_DOT_GAP + 3;                                  // the ring, a gap, the name
        if (text_x + width > view.cols() && x - LABEL_DOT_GAP - 3 - width >= 0) text_x = x - LABEL_DOT_GAP - 3 - width;
        list->AddCircle(ImVec2((float)x, (float)y), 5.0f, COLOUR_SHADOW, 0, 3.0f);
        list->AddCircle(ImVec2((float)x, (float)y), 5.0f, ink(COLOUR_OWN), 0, 1.6f);
        shadowed_text(list, ImVec2((float)text_x, (float)(y - height / 2)), ink(COLOUR_OWN), place.name.c_str());
        taken.push_back({std::min(x - 6, text_x), y - height / 2, std::max(x + 6, text_x + width), y + height / 2});
    }
    if (!cities) return;
    for (const PlaceLabel& label : labels_.labels()) {
        const Rect box{std::min(label.x - 3, label.text_x), label.y - height / 2, std::max(label.x + 3, label.text_x + label.text_w), label.y + height / 2};
        if (std::any_of(taken.begin(), taken.end(), [&](const Rect& t) { return t.touches(box, LABEL_MARGIN); })) continue;
        int level = 170;                                      // small towns: grey
        if (label.population >= 1000000) level = 240;        // big cities: white
        else if (label.population >= 150000) level = 205;
        const ImU32 colour = IM_COL32(level, level, level > 200 ? level - 10 : level - 15, 255);
        list->AddCircleFilled(ImVec2((float)label.x, (float)label.y), 2.6f, COLOUR_SHADOW);
        list->AddCircleFilled(ImVec2((float)label.x, (float)label.y), 2.0f, colour);
        shadowed_text(list, ImVec2((float)label.text_x, (float)(label.y - height / 2)), colour, label.text.c_str());
    }
}

void Overlays::draw_scale(ImDrawList* list, const View& view, float gap_left, float gap_right) const {
    const float room = gap_right - gap_left - 24;
    if (room < SCALE_MIN_PIXELS) return;
    const ScaleBar bar = scale_bar(view, std::min(SCALE_MAX_PIXELS, (double)room));
    if (bar.miles <= 0) return;
    const float height = ImGui::GetTextLineHeight();
    const float y = (float)view.rows() - 16 - height * 1.2f;          // (the longitudes' numbers are just below, at the edge)
    const float x0 = (gap_left + gap_right) * 0.5f - (float)bar.pixels * 0.5f, x1 = x0 + (float)bar.pixels;
    const ImU32 colour = IM_COL32(235, 235, 235, 255);
    for (const float w : {4.0f, 2.0f}) {
        const ImU32 c = w > 3 ? COLOUR_SHADOW : colour;
        list->AddLine(ImVec2(x0, y), ImVec2(x1, y), c, w * 0.5f);
        list->AddLine(ImVec2(x0, y - 5), ImVec2(x0, y + 5), c, w * 0.5f);
        list->AddLine(ImVec2(x1, y - 5), ImVec2(x1, y + 5), c, w * 0.5f);
    }
    const ImVec2 size = ImGui::CalcTextSize(bar.label.c_str());
    shadowed_text(list, ImVec2((x0 + x1) * 0.5f - size.x * 0.5f, y - 7 - height), colour, bar.label.c_str());
}

}  // namespace imw
