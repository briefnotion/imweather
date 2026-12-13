// The colours of the map and of what is drawn on it.
#pragma once

#include "imgui.h"

namespace imw {

constexpr ImU32 COLOUR_WATER = IM_COL32(9, 22, 46, 255);
constexpr ImU32 COLOUR_LAND = IM_COL32(30, 36, 34, 255);

constexpr ImU32 COLOUR_RIVER = IM_COL32(70, 140, 205, 255);
constexpr ImU32 COLOUR_ROAD = IM_COL32(120, 98, 58, 255);
constexpr ImU32 COLOUR_HIGHWAY = IM_COL32(205, 160, 75, 255);
constexpr ImU32 COLOUR_COAST = IM_COL32(150, 190, 175, 255);
constexpr ImU32 COLOUR_STATE = IM_COL32(150, 120, 175, 255);
constexpr ImU32 COLOUR_COUNTRY = IM_COL32(220, 125, 155, 255);

constexpr ImU32 COLOUR_TEXT = IM_COL32(225, 225, 225, 255);
constexpr ImU32 COLOUR_TEXT_DIM = IM_COL32(150, 150, 160, 255);
constexpr ImU32 COLOUR_AMBER = IM_COL32(255, 190, 80, 255);

}  // namespace imw
