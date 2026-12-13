// ViewKey: what a drawing made from a view depends on, so that it is made again only when the view has changed.
#pragma once

#include "view.h"

namespace imw {

struct ViewKey {
    GeoPoint centre;
    double zoom = 0, heading = 0;
    int cols = 0, rows = 0;

    static ViewKey of(const View& view) { return ViewKey{view.centre(), view.zoom_km(), view.heading(), view.cols(), view.rows()}; }
    bool operator==(const ViewKey& o) const {
        return centre.lat == o.centre.lat && centre.lon == o.centre.lon && zoom == o.zoom && heading == o.heading && cols == o.cols && rows == o.rows;
    }
    bool operator!=(const ViewKey& o) const { return !(*this == o); }
};

}  // namespace imw
