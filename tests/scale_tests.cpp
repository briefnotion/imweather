// Tests for the scale: a round number of miles that fits, and its label.
#include <cmath>
#include <string>

#include "check.h"
#include "src/scale.h"

using namespace imw;

namespace {

// a window of this many pixels across (a pixel is one unit of the view)
View view_of(int width, int height, double zoom_km, double lat = 40) {
    View v;
    v.set_cell_aspect(1.0);
    v.set_size(width, height);
    v.set_centre({lat, -100});
    v.set_zoom_km(zoom_km);
    return v;
}

}  // namespace

int main() {
    CHECK_NEAR(KM_PER_MILE * MILES_PER_KM, 1.0, 1e-12);
    CHECK_NEAR(100 * MILES_PER_KM, 62.1371, 1e-3);

    // ---- a round number of miles, the longest that fits
    {
        const View v = view_of(1000, 700, 1000);                  // about 1 km (0.62 miles) a pixel at the centre
        const ScaleBar bar = scale_bar(v);
        CHECK(bar.miles > 0);
        CHECK(bar.pixels <= SCALE_MAX_PIXELS && bar.pixels >= SCALE_MIN_PIXELS);
        CHECK_NEAR(bar.pixels, bar.miles / (v.km_per_col() * MILES_PER_KM), 1e-9);
        // 1, 2 or 5 times a power of ten
        const double power = std::pow(10.0, std::floor(std::log10(bar.miles) + 1e-9));
        const double lead = bar.miles / power;
        CHECK(std::fabs(lead - 1) < 1e-9 || std::fabs(lead - 2) < 1e-9 || std::fabs(lead - 5) < 1e-9);
        // and the next one up does not fit
        const double next = lead < 1.5 ? 2 * power : (lead < 3 ? 5 * power : 10 * power);
        CHECK(next / (v.km_per_col() * MILES_PER_KM) > SCALE_MAX_PIXELS);
        CHECK(bar.label == "100 mi" || bar.label == "50 mi" || bar.label == "200 mi");
        // a narrow window: a quarter of its width
        const ScaleBar narrow = scale_bar(view_of(400, 300, 1000));
        CHECK(narrow.pixels <= 100.0 + 1e-9 && narrow.miles > 0);
        // a room of its own: never longer than that
        CHECK(scale_bar(v, 60).pixels <= 60.0);
        // nothing when even the smallest does not fit, or there is nothing to measure
        CHECK(scale_bar(view_of(90, 60, 1000)).miles == 0);
        CHECK(scale_bar(view_of(1, 1, 1000)).miles == 0);
    }

    // ---- the label
    {
        const ScaleBar bar = scale_bar(view_of(1000, 700, 2));        // 2 km across: a fraction of a mile
        CHECK(bar.miles > 0 && bar.miles < 1);
        CHECK(bar.label.find('.') != std::string::npos && bar.label.find(" mi") == bar.label.size() - 3);
        const ScaleBar far = scale_bar(view_of(1000, 700, 6000));
        CHECK(far.miles >= 100 && far.label.find('.') == std::string::npos);
        // the same window at the same zoom: the same scale wherever the map is turned
        View turned = view_of(1000, 700, 1000);
        turned.set_heading(37);
        CHECK(scale_bar(turned).miles == scale_bar(view_of(1000, 700, 1000)).miles);
    }

    if (failures == 0) std::printf("all scale tests passed\n");
    return failures == 0 ? 0 : 1;
}
