#include "app/radar_draw.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "rain_colours.h"

namespace imw {

namespace {
constexpr double STRIP_DEGREES = 0.5;           // the picture is laid on in strips this tall (the map's stretch within one is far below a pixel)
constexpr float CONTOUR_THICKNESS[RAIN_BANDS] = {1.3f, 1.5f, 1.7f, 1.9f};
}  // namespace

void RadarDraw::set_host(TextureHost* host) {
    if (host == host_) return;
    release();
    host_ = host;
    texture_revision_ = ~0ull;
}

void RadarDraw::release() {
    if (host_ && texture_) host_->destroy(texture_);
    texture_ = 0;
    valid_ = false;
}

void RadarDraw::make_texture(const RadarFrame& frame) {
    release();
    if (!host_ || frame.width <= 0 || frame.height <= 0 || frame.dbz.size() != (size_t)frame.width * frame.height) return;
    // One colour for every strength. Where there is no rain the pixel is clear, but takes the faintest rain's colour, so that the
    // blend between a pixel with rain and one without (the texture is smoothed when it is drawn) fades out and does not go dark.
    unsigned char lut[256][4];
    for (int d = 0; d < 256; d++) {
        const RainLook look = rain_look(d == 0 ? (int)FAINTEST_DBZ : d);
        lut[d][0] = (unsigned char)look.r;
        lut[d][1] = (unsigned char)look.g;
        lut[d][2] = (unsigned char)look.b;
        lut[d][3] = d == 0 ? 0 : (unsigned char)std::lround(255.0 * PICTURE_OPACITY * look.brightness);
    }
    std::vector<unsigned char> rgba((size_t)frame.width * frame.height * 4);
    for (size_t i = 0; i < frame.dbz.size(); i++) std::copy(lut[frame.dbz[i]], lut[frame.dbz[i]] + 4, &rgba[i * 4]);
    texture_ = host_->create(rgba.data(), frame.width, frame.height);
    valid_ = texture_ != 0;
    box_ = frame.box;
}

void RadarDraw::update(const RadarFeed& feed, const View& view) {
    if (feed.revision() != texture_revision_) {
        texture_revision_ = feed.revision();
        if (feed.has_frame()) make_texture(feed.frame());
        else release();
    }
    const ViewKey key = ViewKey::of(view);
    if (!feed.has_frame()) {
        contours_ = RainContours();
        contour_points_ = 0;
        have_contours_ = false;
        return;
    }
    if (have_contours_ && contour_revision_ == feed.revision() && contour_key_ == key) return;
    const auto start = std::chrono::steady_clock::now();
    contours_ = make_rain_contours(feed.frame(), view, UNIT);
    contour_ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    contour_revision_ = feed.revision();
    contour_key_ = key;
    have_contours_ = true;
    contour_points_ = 0;
    for (const auto& band : contours_.band)
        for (const ContourLine& line : band) contour_points_ += line.points.size();
}

void RadarDraw::draw_picture(ImDrawList* list, const View& view) const {
    if (!has_picture()) return;
    // only the part of the picture that can be seen
    const GeoBox seen = view.box(0.02);
    const double south = std::max(box_.south, seen.south), north = std::min(box_.north, seen.north);
    const double west = std::max(box_.west, seen.west), east = std::min(box_.east, seen.east);
    if (south >= north || west >= east) return;
    const double u0 = (west - box_.west) / (box_.east - box_.west), u1 = (east - box_.west) / (box_.east - box_.west);
    const int strips = std::max(1, std::min(200, (int)std::ceil((north - south) / STRIP_DEGREES)));
    for (int i = 0; i < strips; i++) {
        const double lat_a = north - (north - south) * i / strips, lat_b = north - (north - south) * (i + 1) / strips;
        const float v_a = (float)((box_.north - lat_a) / (box_.north - box_.south)), v_b = (float)((box_.north - lat_b) / (box_.north - box_.south));
        double x[4], y[4];
        view.to_cell({lat_a, west}, x[0], y[0]);
        view.to_cell({lat_a, east}, x[1], y[1]);
        view.to_cell({lat_b, east}, x[2], y[2]);
        view.to_cell({lat_b, west}, x[3], y[3]);
        list->AddImageQuad(texture_, ImVec2((float)x[0], (float)y[0]), ImVec2((float)x[1], (float)y[1]), ImVec2((float)x[2], (float)y[2]),
                           ImVec2((float)x[3], (float)y[3]), ImVec2((float)u0, v_a), ImVec2((float)u1, v_a), ImVec2((float)u1, v_b),
                           ImVec2((float)u0, v_b), IM_COL32_WHITE);
    }
}

void RadarDraw::draw_contours(ImDrawList* list) const {
    std::vector<ImVec2> points;
    for (int b = 0; b < RAIN_BANDS; b++) {
        const BandColour c = band_colour(b);
        const ImU32 colour = IM_COL32(c.r, c.g, c.b, 235);
        for (const ContourLine& line : contours_.band[b]) {
            if (line.points.size() < 2) continue;
            points.clear();
            for (const CellPoint& p : line.points) points.push_back(ImVec2((float)p.col, (float)p.row));
            list->AddPolyline(points.data(), (int)points.size(), colour, line.closed ? ImDrawFlags_Closed : ImDrawFlags_None, CONTOUR_THICKNESS[b]);
        }
    }
}

}  // namespace imw
