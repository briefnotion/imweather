#include "scale.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace imw {

namespace {

std::string label_for(double miles) {
    char text[32];
    if (miles >= 1) std::snprintf(text, sizeof text, "%.0f mi", miles);
    else std::snprintf(text, sizeof text, "%.1f mi", miles);
    return text;
}

}  // namespace

ScaleBar scale_bar(const View& view, double max_pixels) {
    ScaleBar bar;
    if (view.cols() <= 0 || !(view.km_per_col() > 0) || !std::isfinite(view.km_per_col())) return bar;
    const double miles_per_pixel = view.km_per_col() * MILES_PER_KM;
    const double most = std::min(max_pixels, view.cols() / 4.0);
    double best = 0;
    for (int power = -1; power <= 4; power++)
        for (double m : {1.0, 2.0, 5.0}) {
            const double miles = m * std::pow(10.0, power);
            if (miles / miles_per_pixel <= most && miles > best) best = miles;
        }
    if (best <= 0 || best / miles_per_pixel < SCALE_MIN_PIXELS) return bar;
    bar.miles = best;
    bar.pixels = best / miles_per_pixel;
    bar.label = label_for(best);
    return bar;
}

}  // namespace imw
