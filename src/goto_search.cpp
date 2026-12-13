#include "goto_search.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "coords.h"

namespace imw {

namespace {

std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string trimmed(const std::string& s) {
    const size_t from = s.find_first_not_of(' ');
    if (from == std::string::npos) return "";
    return s.substr(from, s.find_last_not_of(' ') - from + 1);
}

}  // namespace

std::vector<const MapPlace*> match_places(const BaseMap& map, const std::string& typed, size_t max) {
    const std::string wanted = lower(trimmed(typed));
    std::vector<const MapPlace*> starts, contains;
    if (wanted.empty()) return {};
    for (const MapPlace& place : map.places) {
        const size_t at = lower(place.name).find(wanted);
        if (at == 0) starts.push_back(&place);
        else if (at != std::string::npos) contains.push_back(&place);
    }
    auto bigger = [](const MapPlace* a, const MapPlace* b) { return a->population > b->population; };
    std::stable_sort(starts.begin(), starts.end(), bigger);
    std::stable_sort(contains.begin(), contains.end(), bigger);
    starts.insert(starts.end(), contains.begin(), contains.end());
    if (starts.size() > max) starts.resize(max);
    return starts;
}

std::vector<Suggestion> suggestions(const BaseMap& map, const std::vector<MyPlace>* mine, const std::string& typed) {
    std::vector<Suggestion> out;
    if (looks_like_coordinates(typed)) return out;
    const std::string wanted = lower(trimmed(typed));
    if (mine) {
        std::vector<Suggestion> starts, contains;
        for (size_t i = 0; i < mine->size(); i++) {
            const MyPlace& place = (*mine)[i];
            const size_t at = lower(place.name).find(wanted);                // (nothing typed is found at 0 in every name)
            if (at == std::string::npos) continue;
            (at == 0 ? starts : contains).push_back({place.name, place.at, (int)i, place.zoom_km});
        }
        auto by_name = [](const Suggestion& a, const Suggestion& b) { return lower(a.name) < lower(b.name); };
        std::stable_sort(starts.begin(), starts.end(), by_name);
        std::stable_sort(contains.begin(), contains.end(), by_name);
        out = std::move(starts);
        out.insert(out.end(), contains.begin(), contains.end());
    }
    if (out.size() < MAX_SUGGESTIONS)
        for (const MapPlace* city : match_places(map, typed, MAX_SUGGESTIONS - out.size()))
            out.push_back({city->name, GeoPoint{city->lat / MAP_UNITS_PER_DEGREE, city->lon / MAP_UNITS_PER_DEGREE}, -1, 0});
    return out;
}

bool goto_place(View& view, const std::string& typed, const Suggestion* chosen, std::string& why) {
    GeoPoint to;
    double zoom = 0;                                         // 0: keep the zoom, unless it is far out
    if (looks_like_coordinates(typed)) {
        if (!parse_lat_lon(typed, to, why)) return false;
    } else {
        if (chosen == nullptr) { why = typed.empty() ? "type a name, or a latitude and longitude" : "no place like that"; return false; }
        to = chosen->at;
        if (chosen->mine >= 0) zoom = chosen->zoom_km;
    }
    view.set_centre(to);
    if (zoom > 0) view.set_zoom_km(zoom);
    else if (view.zoom_km() > JUMP_ZOOM_LIMIT_KM) view.set_zoom_km(ZOOM_ON_JUMP_KM);
    why.clear();
    return true;
}

}  // namespace imw
