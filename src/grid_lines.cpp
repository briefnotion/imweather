#include "grid_lines.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace imw {

namespace {

constexpr double KM_PER_DEGREE = 111.32;           // of latitude, or of longitude at the equator
constexpr double PI = 3.14159265358979323846;
constexpr int LINE_SEGMENTS = 64;                  // each line is followed in this many steps
constexpr int MOST_LINES = 200;                    // of each kind (far more than a screen can hold)

// 1, 2 or 5 times a power of ten, the smallest that is at least x.
double nice_step(double x) {
    const double power = std::pow(10.0, std::floor(std::log10(x)));
    for (double m : {1.0, 2.0, 5.0, 10.0})
        if (m * power >= x) return m * power;
    return 10 * power;
}

// Where a line (a chain of points) first crosses a vertical (x = at) or horizontal (y = at) edge, going from one side to the other.
bool crossing(const std::vector<CellPoint>& line, bool vertical, double at, double& other) {
    for (size_t i = 1; i < line.size(); i++) {
        const double a = vertical ? line[i - 1].col : line[i - 1].row, b = vertical ? line[i].col : line[i].row;
        if ((a - at) * (b - at) > 0 || a == b) continue;
        const double t = (at - a) / (b - a);
        const double oa = vertical ? line[i - 1].row : line[i - 1].col, ob = vertical ? line[i].row : line[i].col;
        other = oa + t * (ob - oa);
        return true;
    }
    return false;
}

}  // namespace

std::string degrees_text(double value, char positive, char negative, int decimals) {
    char text[32];
    std::snprintf(text, sizeof text, "%.*f%c", decimals, std::fabs(value), value >= 0 ? positive : negative);
    return text;
}

double grid_step(const View& view) {
    const double lon_per_pixel = view.km_per_col() / (KM_PER_DEGREE * std::cos(view.centre().lat * PI / 180.0));
    return nice_step(GRID_MIN_PIXELS * lon_per_pixel);
}

GridLines make_grid(const View& view) {
    GridLines grid;
    grid.step = grid_step(view);
    const double step = grid.step;
    const GeoBox box = view.box(0.05);
    if (!(step > 0) || !std::isfinite(step) || !(box.east - box.west <= 180) || !(box.east > box.west) || !(box.north > box.south)) return grid;
    const int decimals = std::max(0, -(int)std::floor(std::log10(step) + 1e-9));
    const double cols = view.cols(), rows = view.rows();

    auto follow = [&](bool along_lat, double fixed) {      // along_lat: a line of latitude (fixed), going east
        std::vector<CellPoint> line;
        for (int i = 0; i <= LINE_SEGMENTS; i++) {
            const double t = (double)i / LINE_SEGMENTS;
            const GeoPoint place = along_lat ? GeoPoint{fixed, box.west + t * (box.east - box.west)}
                                             : GeoPoint{box.south + t * (box.north - box.south), fixed};
            CellPoint p;
            view.to_cell(place, p.col, p.row);
            line.push_back(p);
        }
        double other = 0;
        if (along_lat && crossing(line, true, GRID_LABEL_MARGIN, other)) {
            if (other > GRID_LABEL_KEEP_OUT && other < rows - GRID_LABEL_KEEP_OUT)
                grid.labels.push_back({GRID_LABEL_MARGIN, other, degrees_text(fixed, 'N', 'S', decimals), true});
        } else if (!along_lat && crossing(line, false, rows - GRID_LABEL_MARGIN, other)) {
            if (other > GRID_LABEL_KEEP_OUT && other < cols - GRID_LABEL_KEEP_OUT)
                grid.labels.push_back({other, rows - GRID_LABEL_MARGIN, degrees_text(fixed, 'E', 'W', decimals), false});
        }
        grid.lines.push_back(std::move(line));
        grid.latitude.push_back(along_lat);
    };
    const long first_lat = (long)std::ceil(box.south / step), last_lat = (long)std::floor(box.north / step);
    for (long k = first_lat, n = 0; k <= last_lat && n < MOST_LINES; k++, n++) follow(true, k * step);
    const long first_lon = (long)std::ceil(box.west / step), last_lon = (long)std::floor(box.east / step);
    for (long k = first_lon, n = 0; k <= last_lon && n < MOST_LINES; k++, n++) follow(false, k * step);
    return grid;
}

}  // namespace imw
