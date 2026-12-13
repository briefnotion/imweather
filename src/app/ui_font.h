// The font of the program's windows and labels (see ui_font.cpp).
#pragma once

#include "imgui.h"

namespace imw {

// Add the font to ImGui's atlas at a size in pixels; returns it (null if it could not be made).
ImFont* add_ui_font(ImGuiIO& io, float pixel_size);

}  // namespace imw
