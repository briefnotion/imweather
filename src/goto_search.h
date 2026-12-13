// The go-to box: type the name of a city or of a place you saved, or a latitude and longitude (see coords.h). The names
// that match are listed, your own places first and then the cities (the biggest first). With nothing typed your own
// places are listed. The cities come from the base map's own list, so it all works offline and asks nobody anything.
#pragma once

#include <string>
#include <vector>

#include "basemap.h"
#include "my_places.h"
#include "view.h"

namespace imw {

constexpr size_t MAX_SUGGESTIONS = 6;            // cities are only listed up to this many
constexpr size_t MAX_TYPED = 32;
constexpr double ZOOM_ON_JUMP_KM = 150;          // a jump from further out than this zooms in this far
constexpr double JUMP_ZOOM_LIMIT_KM = 400;

// The cities whose names match what was typed (ignoring case): those that start with it first, then
// those that contain it, the biggest first within each. At most max are returned.
std::vector<const MapPlace*> match_places(const BaseMap& map, const std::string& typed, size_t max = MAX_SUGGESTIONS);

// One line of the list: a saved place (mine is its number) or a city (mine is -1).
struct Suggestion {
    std::string name;
    GeoPoint at;
    int mine = -1;
    double zoom_km = 0;                          // saved places only
};

// What is listed for what was typed: your own places that match (those that start with it first, in the order of
// the alphabet), then cities up to MAX_SUGGESTIONS lines in all. With nothing typed, all your places. Nothing
// while coordinates are being typed.
std::vector<Suggestion> suggestions(const BaseMap& map, const std::vector<MyPlace>* mine, const std::string& typed);

// Go to what was typed, as Enter does: coordinates (see coords.h) if that is what was typed, else the chosen suggestion (one of yours
// brings its zoom back; a city keeps your zoom, unless you are further out than JUMP_ZOOM_LIMIT_KM, then it zooms in to
// ZOOM_ON_JUMP_KM). False, with why saying what is wrong, if there is nowhere to go (the view is not touched).
bool goto_place(View& view, const std::string& typed, const Suggestion* chosen, std::string& why);

}  // namespace imw
