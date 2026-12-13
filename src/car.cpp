#include "car.h"

#include <cmath>

namespace imw {

namespace {

// An angle brought to 0 up to 360.
double wrapped(double degrees) {
    double a = std::fmod(degrees, 360.0);
    if (a < 0) a += 360.0;
    return a >= 360.0 ? 0.0 : a;
}

// Which of the eight 45 degree steps an angle is in (0 = up or north).
int eighth(double degrees) { return (int)std::floor((wrapped(degrees) + 22.5) / 45.0) % 8; }

}  // namespace

void Car::update(GpsState state, const GpsFix& fix) {
    if (state != GpsState::Fix) {
        visible_ = false;                              // no fix: nothing to show, and nothing to hold on to
        had_fix_ = false;
        moving_ = false;
        return;
    }
    speed_mph_ = fix.speed_kmph * KMPH_TO_MPH;
    // with a gap: it turns on at the limit and off below a part of it
    if (!moving_ && speed_mph_ >= moving_mph_) moving_ = true;
    else if (moving_ && speed_mph_ < moving_mph_ * OFF_FRACTION) moving_ = false;

    if (!had_fix_ || moving_) {                        // the first fix, or one that is moving: the live position
        position_ = GeoPoint{fix.lat, fix.lon};
    }                                                  // otherwise it is held
    heading_ = wrapped(fix.heading_deg);
    heading_valid_ = fix.heading_valid;
    visible_ = true;
    had_fix_ = true;
}

const char* compass_name(double heading_deg) {
    static const char* const NAMES[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return NAMES[eighth(heading_deg)];
}

bool follow_car(bool following, const Car& car, View& view) {
    if (!following || !car.visible()) return false;
    view.set_centre(car.position());
    return true;
}

}  // namespace imw
