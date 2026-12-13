// Commands: what the keys (and the buttons) do. Every key the program cares about becomes a Command, and a command is applied
// to the View in one place, so keys, buttons and the mouse all go through the same door. A press zooms by a fixed step or pans
// by a tenth of the screen; holding a key repeats it, which gives smooth movement.
//
//   +  =        zoom in            -  _        zoom out
//   w a s d, or the arrow keys: move up, left, down, right (w looks further north)
//   /  or  l    go to a place: type a city's or a saved place's name, or a latitude and longitude
//   m           save a place: a window with its name, latitude and longitude, filled in with the middle of the map
//   f           follow the car: the map stays centred on it (see car.h). Any move of your own (the move keys,
//               going to a place) stops following; f starts it again, and the map jumps back to the car
//   h           heading up: turn the map so the car's direction of travel is up, while following and moving (see
//               orientation.h); north up otherwise. North up is the default
//   g           show or hide the grid of latitude and longitude lines
//   n           show or hide the city names
//   k           show or hide the key to the rain
//   q           quit (the program's own business, not a Command)
#pragma once

#include "view.h"

namespace imw {

enum class Command { None, ZoomIn, ZoomOut, PanLeft, PanRight, PanUp, PanDown, ToggleGraticule, ToggleNames, ToggleLegend, OpenGoto, ToggleFollow, ToggleHeadingUp, SavePlace };

// What is shown, apart from where the view is.
struct UiState {
    bool graticule = false;
    bool names = true;
    bool legend = true;
    bool follow = false;               // the map follows the car (f); not remembered between runs
    bool heading_up = false;           // the map turns so the car's direction is up (h), when following and moving
    bool want_goto = false;            // the go-to box is asked for (the windows take it, and clear it)
    bool want_save = false;            // the save-a-place window is asked for
};

constexpr double ZOOM_STEP = 0.8;          // one press shows 80 % of the distance (zooms in)
constexpr double PAN_STEP = 0.10;          // one press moves a tenth of the screen

Command command_for_key(char key);
void apply_command(Command command, View& view, UiState& ui);

// Going to a place is a move of your own, so it stops following.
void jumped(UiState& ui);

}  // namespace imw
