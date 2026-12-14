// The font of the program's windows and labels (see ui_font.cpp).
#pragma once

#include "imgui.h"

namespace imw {

// The size the font is made at, in pixels, at a scale of 1 (the console's own text size, when there is one, then scales it: see run_inside).
constexpr float FONT_PIXELS = 16.0f;

// Add the font to ImGui's atlas at a size in pixels; returns it (null if it could not be made).
ImFont* add_ui_font(ImGuiIO& io, float pixel_size);

}  // namespace imw
