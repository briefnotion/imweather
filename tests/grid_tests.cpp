// The grid: lines of latitude and longitude a round number of degrees apart, with labels where they meet the edges.
#include <cmath>
#include <cstdio>
#include <string>

#include "check.h"
#include "grid_lines.h"

using namespace imw;

namespace {

View view_at(double lat, double lon, double km, int cols = 1000, int rows = 700) {
    View view;
    view.set_cell_aspect(1.0);
    view.set_size(cols, rows);
    view.set_centre({lat, lon});
    view.set_zoom_km(km);
    return view;
}

void step_tests() {
    // the lines are a round number of degrees apart, and never nearer than GRID_MIN_PIXELS on the screen
    for (double km : {5.0, 20.0, 80.0, 300.0, 1200.0, 5000.0}) {
        const View view = view_at(40, -100, km);
        const double step = grid_step(view);
        const double mantissa = step / std::pow(10.0, std::floor(std::log10(step)));
        CHECK(std::fabs(mantissa - 1) < 1e-9 || std::fabs(mantissa - 2) < 1e-9 || std::fabs(mantissa - 5) < 1e-9);
        double x0, y0, x1, y1;
        view.to_cell({40, -100}, x0, y0);
        view.to_cell({40, -100 + step}, x1, y1);
        CHECK(std::hypot(x1 - x0, y1 - y0) >= GRID_MIN_PIXELS - 1e-6);
        CHECK(std::hypot(x1 - x0, y1 - y0) < GRID_MIN_PIXELS * 2.6);          // and not much further
    }
    // turning the map does not change the step
    View view = view_at(40, -100, 300);
    const double north_up = grid_step(view);
    view.set_heading(70);
    CHECK_NEAR(grid_step(view), north_up, 1e-12);
}

void text_tests() {
    CHECK(degrees_text(47.5, 'N', 'S', 1) == "47.5N");
    CHECK(degrees_text(-122.25, 'E', 'W', 2) == "122.25W");
    CHECK(degrees_text(-5, 'N', 'S', 0) == "5S");
}

void line_tests() {
    const View view = view_at(47.6, -122.3, 300);
    const GridLines grid = make_grid(view);
    CHECK(grid.step == grid_step(view));
    CHECK(grid.lines.size() == grid.latitude.size());
    CHECK(grid.lines.size() >= 4 && grid.lines.size() < 40);

    // a line of latitude runs across the screen, and each line is where its number says
    int lat_lines = 0, lon_lines = 0;
    for (size_t i = 0; i < grid.lines.size(); i++) {
        const auto& line = grid.lines[i];
        CHECK(line.size() > 8);
        const GeoPoint middle = view.at(line[line.size() / 2].col, line[line.size() / 2].row);
        if (grid.latitude[i]) {
            lat_lines++;
            CHECK_NEAR(std::remainder(middle.lat, grid.step), 0, 1e-6);
        } else {
            lon_lines++;
            CHECK_NEAR(std::remainder(middle.lon, grid.step), 0, 1e-6);
        }
    }
    CHECK(lat_lines >= 2 && lon_lines >= 2);

    // labels: the latitudes down the left edge, the longitudes along the bottom, each saying what its line is
    int lat_labels = 0, lon_labels = 0;
    for (const GridLabel& label : grid.labels) {
        if (label.latitude) {
            lat_labels++;
            CHECK_NEAR(label.x, GRID_LABEL_MARGIN, 1e-9);
            const GeoPoint at = view.at(label.x, label.y);
            CHECK_NEAR(std::remainder(at.lat, grid.step), 0, 1e-3);
            CHECK(label.text.back() == 'N');
            CHECK(std::fabs(std::atof(label.text.c_str()) - at.lat) < grid.step / 2);
        } else {
            lon_labels++;
            CHECK_NEAR(label.y, view.rows() - GRID_LABEL_MARGIN, 1e-9);
            const GeoPoint at = view.at(label.x, label.y);
            CHECK_NEAR(std::remainder(at.lon, grid.step), 0, 1e-3);
            CHECK(label.text.back() == 'W');
        }
        CHECK(label.x >= 0 && label.x <= view.cols() && label.y >= 0 && label.y <= view.rows());
    }
    CHECK(lat_labels >= 2 && lon_labels >= 2);
    CHECK(lat_labels <= lat_lines && lon_labels <= lon_lines);

    // a turned map: lines bend (they are no longer straight across), and it is all still on the ground
    View turned = view_at(47.6, -122.3, 300);
    turned.set_heading(40);
    const GridLines t = make_grid(turned);
    CHECK(t.lines.size() >= 4);
    for (const GridLabel& label : t.labels) {
        const GeoPoint at = turned.at(label.x, label.y);
        CHECK_NEAR(std::remainder(label.latitude ? at.lat : at.lon, t.step), 0, 1e-3);
    }

    // nowhere to draw: no lines, and no crash
    make_grid(view_at(47.6, -122.3, 300, 0, 0));
}

void extreme_tests() {
    for (double km : {2.0, 6000.0}) {
        const GridLines grid = make_grid(view_at(10, 20, km));
        CHECK(grid.lines.size() < 400);
    }
    // a screen as wide as the earth: no lines rather than nonsense
    View wide = view_at(0, 0, 6000, 4000, 700);
    CHECK(make_grid(wide).lines.size() < 400);
}

}  // namespace

int main() {
    step_tests();
    text_tests();
    line_tests();
    extreme_tests();
    if (failures == 0) std::printf("all grid tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
