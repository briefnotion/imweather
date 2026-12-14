#include "app/map_draw.h"

#include "app/theme.h"

namespace imw {

namespace {

void style_of(MapStyle style, ImU32& colour, float& thickness) {
    switch (style) {
        case MapStyle::River: colour = COLOUR_RIVER; thickness = 1.0f; break;
        case MapStyle::Road: colour = COLOUR_ROAD; thickness = 1.0f; break;
        case MapStyle::Highway: colour = COLOUR_HIGHWAY; thickness = 1.3f; break;
        case MapStyle::Coast: colour = COLOUR_COAST; thickness = 1.3f; break;
        case MapStyle::State: colour = COLOUR_STATE; thickness = 1.0f; break;
        case MapStyle::Country: colour = COLOUR_COUNTRY; thickness = 1.4f; break;
    }
}

}  // namespace

void MapDraw::set(const MapGeometry& geometry) {
    fills_.clear();
    lines_.clear();
    vertex_count_ = point_count_ = 0;
    for (const MapFill& f : geometry.fills) {
        if (f.indices.empty()) continue;
        Fill fill;
        fill.land = f.land;
        fill.vertices.reserve(f.vertices.size());
        for (const Vec2& v : f.vertices) fill.vertices.push_back(ImVec2((float)v.x, (float)v.y));
        fill.indices.assign(f.indices.begin(), f.indices.end());
        vertex_count_ += fill.vertices.size();
        fills_.push_back(std::move(fill));
    }
    for (const MapStroke& l : geometry.lines) {
        Line line;
        style_of(l.style, line.colour, line.thickness);
        line.points.reserve(l.points.size());
        for (const Vec2& p : l.points) line.points.push_back(ImVec2((float)p.x, (float)p.y));
        point_count_ += line.points.size();
        lines_.push_back(std::move(line));
    }
}

void MapDraw::draw_ground(ImDrawList* list, ImVec2 origin) const {
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
    for (const Fill& fill : fills_) {
        const ImU32 colour = ink(fill.land ? COLOUR_LAND : COLOUR_WATER);
        list->PrimReserve((int)fill.indices.size(), (int)fill.vertices.size());
        const unsigned int base = list->_VtxCurrentIdx;
        for (const ImVec2& v : fill.vertices) list->PrimWriteVtx(ImVec2(origin.x + v.x, origin.y + v.y), white, colour);
        for (unsigned int i : fill.indices) list->PrimWriteIdx((ImDrawIdx)(base + i));
    }
}

void MapDraw::draw_lines(ImDrawList* list, ImVec2 origin) const {
    std::vector<ImVec2> shifted;
    for (const Line& line : lines_) {
        shifted.resize(line.points.size());
        for (size_t i = 0; i < line.points.size(); i++) shifted[i] = ImVec2(origin.x + line.points[i].x, origin.y + line.points[i].y);
        list->AddPolyline(shifted.data(), (int)shifted.size(), ink(line.colour), ImDrawFlags_None, line.thickness);
    }
}

}  // namespace imw
