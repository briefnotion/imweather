// Drawing the rain: the radar picture as a texture laid on the map (in strips, since the picture is linear in latitude and the map is
// Mercator), and the rain's contour lines over it. The texture is made when the radar feed gives another picture, the contour lines
// when that or the view changes.
#pragma once

#include <vector>

#include "app/textures.h"
#include "app/view_key.h"
#include "imgui.h"
#include "radar_feed.h"
#include "rain_contours.h"

namespace imw {

class RadarDraw {
public:
    RadarDraw() = default;
    ~RadarDraw() { release(); }
    RadarDraw(const RadarDraw&) = delete;
    RadarDraw& operator=(const RadarDraw&) = delete;

    // Where textures come from (null: the rain is drawn as lines only). Changing it drops the texture held.
    void set_host(TextureHost* host);

    // Bring the drawing up to date with the feed's picture and the view; cheap when nothing has changed.
    void update(const RadarFeed& feed, const View& view);

    void draw_picture(ImDrawList* list, const View& view) const;
    void draw_contours(ImDrawList* list) const;

    bool has_picture() const { return texture_ != 0 && valid_; }
    size_t contour_points() const { return contour_points_; }
    double contour_ms() const { return contour_ms_; }

    static constexpr double UNIT = 8.0;               // pixels in one "column" of the contour code (see rain_contours.h)
    static constexpr double PICTURE_OPACITY = 0.78;   // the strongest rain's opacity

private:
    void release();
    void make_texture(const RadarFrame& frame);

    TextureHost* host_ = nullptr;
    ImTextureID texture_ = 0;
    bool valid_ = false;
    GeoBox box_{};
    uint64_t texture_revision_ = ~0ull;

    RainContours contours_;
    uint64_t contour_revision_ = ~0ull;
    ViewKey contour_key_;
    bool have_contours_ = false;
    size_t contour_points_ = 0;
    double contour_ms_ = 0;
};

}  // namespace imw
