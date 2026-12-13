// Which level of the BaseMap to use at a zoom, and which of its layers.
// The level of detail follows the zoom: the coarse world map for views of thousands of
// kilometres, the finer ones as you come closer, as far as a level covers what is on screen.
#pragma once

#include <cstdint>

#include "basemap.h"
#include "view.h"

namespace imw {

// Zoom limits between the levels of detail, in km across the screen.
constexpr double MEDIUM_DETAIL_BELOW_KM = 1500;
constexpr double FINE_DETAIL_BELOW_KM = 200;

// Roads are shown only when you are close enough for them to matter (km across the screen). They
// exist at one level of detail only (North America), whatever level the land is drawn at.
constexpr double HIGHWAYS_BELOW_KM = 1000;
constexpr double ROADS_BELOW_KM = 250;

// The level of detail to use for a view: the one the zoom asks for, or the next coarser one
// until a level whose land layer covers everything on screen. -1 if the map has no land layer.
int choose_detail(const BaseMap& map, const View& view);

// The layer of a kind at a level of detail, or null if the map has none.
const MapLayer* find_layer(const BaseMap& map, LayerKind kind, int detail);

}  // namespace imw
