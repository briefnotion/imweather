#include "place_draft.h"

#include <cmath>
#include <cstdio>

#include "coords.h"

namespace imw {

namespace {

std::string degrees_field(double value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.5f", value);
    return text;
}

std::string trimmed(const std::string& s) {
    const size_t from = s.find_first_not_of(' ');
    if (from == std::string::npos) return "";
    return s.substr(from, s.find_last_not_of(' ') - from + 1);
}

}  // namespace

PlaceDraft new_place_draft(const View& view) {
    PlaceDraft draft;
    draft.lat = degrees_field(view.centre().lat);
    draft.lon = degrees_field(view.centre().lon);
    draft.zoom_km = std::round(view.zoom_km() * 100) / 100;      // (not 234.37499999999991, which is what repeated zoom steps leave)
    return draft;
}

PlaceDraft edit_place_draft(const MyPlace& place, int index) {
    PlaceDraft draft;
    draft.editing = index;
    draft.name = place.name;
    draft.lat = degrees_field(place.at.lat);
    draft.lon = degrees_field(place.at.lon);
    draft.zoom_km = place.zoom_km;
    return draft;
}

bool draft_to_place(const PlaceDraft& draft, MyPlace& place, PlaceDraft::Field& bad_field, std::string& why) {
    MyPlace made;
    made.name = trimmed(draft.name);
    made.zoom_km = draft.zoom_km;
    if (made.name.empty()) { bad_field = PlaceDraft::NAME; why = "give it a name"; return false; }
    if (!parse_degrees(draft.lat, true, made.at.lat, why)) { bad_field = PlaceDraft::LAT; return false; }
    if (!parse_degrees(draft.lon, false, made.at.lon, why)) { bad_field = PlaceDraft::LON; return false; }
    place = made;
    return true;
}

}  // namespace imw
