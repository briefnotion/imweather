#include "map_detail.h"

#include <algorithm>
#include <cmath>

namespace imw {

namespace {

bool contains(const GeoBox& outer, const GeoBox& inner) {
    return outer.south <= inner.south && outer.north >= inner.north && outer.west <= inner.west &&
           outer.east >= inner.east;
}

}  // namespace

const MapLayer* find_layer(const BaseMap& map, LayerKind kind, int detail) {
    for (const MapLayer& layer : map.layers)
        if (layer.kind == kind && layer.detail == detail) return &layer;
    return nullptr;
}

int choose_detail(const BaseMap& map, const View& view) {
    int wanted = view.zoom_km() >= MEDIUM_DETAIL_BELOW_KM ? 0 : (view.zoom_km() >= FINE_DETAIL_BELOW_KM ? 1 : 2);
    const GeoBox screen = view.box(0.05);
    for (int detail = wanted; detail >= 0; detail--) {
        const MapLayer* land = find_layer(map, LayerKind::Land, detail);
        if (land && contains(land->coverage, screen)) return detail;
    }
    for (int detail = 0; detail < DETAIL_LEVELS; detail++)      // nothing covers it: the coarsest there is
        if (find_layer(map, LayerKind::Land, detail)) return detail;
    return -1;
}

}  // namespace imw
