// A place being saved (m) or changed: its name, latitude and longitude as the text typed into the window. A new place starts with
// the middle of the map, which is the car's position while the map follows it. The zoom is kept with the place without being asked
// for: a new one takes the zoom of the moment, and a changed one keeps its own.
#pragma once

#include <string>

#include "my_places.h"
#include "view.h"

namespace imw {

constexpr size_t MAX_PLACE_NAME = 24;
constexpr size_t MAX_DEGREES_TYPED = 16;

struct PlaceDraft {
    enum Field { NAME = 0, LAT = 1, LON = 2 };
    int editing = -1;              // which saved place this changes, or -1 for a new one
    std::string name, lat, lon;
    double zoom_km = 80;
};

PlaceDraft new_place_draft(const View& view);
PlaceDraft edit_place_draft(const MyPlace& place, int index);

// The draft as a place. False with why saying what is wrong, and bad_field which field it is (so the window can point at it).
bool draft_to_place(const PlaceDraft& draft, MyPlace& place, PlaceDraft::Field& bad_field, std::string& why);

}  // namespace imw
