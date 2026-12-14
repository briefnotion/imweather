// The colours of the map and of what is drawn on it.
#pragma once

#include "imgui.h"
#include "imgui_impl_imterm.h"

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

// Colours as the screen the program runs in has them now.  Run in an imterm console, the console hands down its own look (rasfled's, in a car): ImGui's
// style is set from it (by the library), and a colour of the program's own goes through ink() so that it fades and changes with it, corpo mode
// included.  Run anywhere else, ink() gives the colour back as it is.  The rain's own colours (rain_colours) do not go through it: a scale of
// colours means something.
inline ImU32 ink(ImU32 colour) { return ImGui_ImplImterm_Theme().corpo_colour(colour); }

// A colour that is the console's, by role, when there is a console theme; the program's own colour when there is none.
inline ImU32 themed(int base, int role, ImU32 own) {
    return ImGui_ImplImterm_ThemeReceived() ? ImGui_ImplImterm_Theme().color(base, role, own) : own;
}

}  // namespace imw
