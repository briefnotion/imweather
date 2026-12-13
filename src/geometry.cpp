#include "geometry.h"

#include <algorithm>
#include <cmath>

namespace imw {

namespace {

bool finite(const Vec2& p) { return std::isfinite(p.x) && std::isfinite(p.y); }

// The part of the segment a to b inside the box, as the range t0..t1 of the way along it (Liang-Barsky).
bool clip_segment(Vec2 a, Vec2 b, const Rect& box, double& t0, double& t1) {
    t0 = 0; t1 = 1;
    const double dx = b.x - a.x, dy = b.y - a.y;
    const double p[4] = {-dx, dx, -dy, dy};
    const double q[4] = {a.x - box.left, box.right - a.x, a.y - box.top, box.bottom - a.y};
    for (int i = 0; i < 4; i++) {
        if (p[i] == 0) {
            if (q[i] < 0) return false;
        } else {
            const double t = q[i] / p[i];
            if (p[i] < 0) { if (t > t1) return false; t0 = std::max(t0, t); }
            else { if (t < t0) return false; t1 = std::min(t1, t); }
        }
    }
    return true;
}

double cross3(const Vec2& a, const Vec2& b, const Vec2& c) { return (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x); }

void simplify_range(const std::vector<Vec2>& p, double tolerance, size_t first, size_t last, std::vector<char>& keep) {
    std::vector<std::pair<size_t, size_t>> todo{{first, last}};
    while (!todo.empty()) {
        const auto range = todo.back();
        todo.pop_back();
        if (range.second <= range.first + 1) continue;
        const Vec2 a = p[range.first], b = p[range.second];
        const double dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
        double far = -1;
        size_t at = range.first;
        for (size_t i = range.first + 1; i < range.second; i++) {
            double t = len2 > 0 ? ((p[i].x - a.x) * dx + (p[i].y - a.y) * dy) / len2 : 0;
            t = std::max(0.0, std::min(1.0, t));
            const double d = std::hypot(p[i].x - (a.x + t * dx), p[i].y - (a.y + t * dy));
            if (d > far) { far = d; at = i; }
        }
        if (far > tolerance) {
            keep[at] = 1;
            todo.push_back({range.first, at});
            todo.push_back({at, range.second});
        }
    }
}

}  // namespace

void clip_polyline(const std::vector<Vec2>& line, const Rect& box, std::vector<std::vector<Vec2>>& out) {
    std::vector<Vec2> current;
    auto flush = [&]() {
        if (current.size() > 1) out.push_back(current);
        current.clear();
    };
    for (size_t i = 1; i < line.size(); i++) {
        const Vec2 a = line[i - 1], b = line[i];
        if (!finite(a) || !finite(b)) { flush(); continue; }
        double t0, t1;
        if (!clip_segment(a, b, box, t0, t1)) { flush(); continue; }
        const Vec2 from{a.x + t0 * (b.x - a.x), a.y + t0 * (b.y - a.y)};
        const Vec2 to{a.x + t1 * (b.x - a.x), a.y + t1 * (b.y - a.y)};
        if (!current.empty() && (std::fabs(current.back().x - from.x) > 1e-9 || std::fabs(current.back().y - from.y) > 1e-9)) flush();
        if (current.empty()) current.push_back(from);
        current.push_back(to);
        if (t1 < 1) flush();                                           // it left the box here
    }
    flush();
}

std::vector<Vec2> clip_polygon(const std::vector<Vec2>& polygon, const Rect& box) {
    std::vector<Vec2> in = polygon, out;
    for (const Vec2& p : in) if (!finite(p)) return {};
    // each edge of the box in turn: keep what is on its inside
    for (int side = 0; side < 4 && !in.empty(); side++) {
        auto inside = [&](const Vec2& p) {
            switch (side) {
                case 0: return p.x >= box.left;
                case 1: return p.x <= box.right;
                case 2: return p.y >= box.top;
                default: return p.y <= box.bottom;
            }
        };
        auto cut = [&](const Vec2& a, const Vec2& b) {
            double t;
            switch (side) {
                case 0: t = (box.left - a.x) / (b.x - a.x); return Vec2{box.left, a.y + t * (b.y - a.y)};
                case 1: t = (box.right - a.x) / (b.x - a.x); return Vec2{box.right, a.y + t * (b.y - a.y)};
                case 2: t = (box.top - a.y) / (b.y - a.y); return Vec2{a.x + t * (b.x - a.x), box.top};
                default: t = (box.bottom - a.y) / (b.y - a.y); return Vec2{a.x + t * (b.x - a.x), box.bottom};
            }
        };
        out.clear();
        for (size_t i = 0; i < in.size(); i++) {
            const Vec2& a = in[i];
            const Vec2& b = in[(i + 1) % in.size()];
            const bool a_in = inside(a), b_in = inside(b);
            if (a_in && b_in) out.push_back(b);
            else if (a_in && !b_in) out.push_back(cut(a, b));
            else if (!a_in && b_in) { out.push_back(cut(a, b)); out.push_back(b); }
        }
        in.swap(out);
    }
    return in.size() >= 3 ? in : std::vector<Vec2>{};
}

std::vector<Vec2> simplify_open(const std::vector<Vec2>& line, double tolerance) {
    if (line.size() < 3) return line;
    std::vector<char> keep(line.size(), 0);
    keep.front() = keep.back() = 1;
    simplify_range(line, tolerance, 0, line.size() - 1, keep);
    std::vector<Vec2> out;
    for (size_t i = 0; i < line.size(); i++) if (keep[i]) out.push_back(line[i]);
    return out;
}

std::vector<Vec2> simplify_closed(const std::vector<Vec2>& ring, double tolerance) {
    if (ring.size() < 3) return {};
    // two anchors that stay: the first point and the one furthest from it; each half is then a line
    size_t far = 0;
    double best = -1;
    for (size_t i = 1; i < ring.size(); i++) {
        const double d = std::hypot(ring[i].x - ring[0].x, ring[i].y - ring[0].y);
        if (d > best) { best = d; far = i; }
    }
    if (far == 0) return {};
    std::vector<char> keep(ring.size() + 1, 0);
    std::vector<Vec2> loop = ring;
    loop.push_back(ring[0]);                                           // the way back to the start
    keep[0] = keep[far] = keep[ring.size()] = 1;
    simplify_range(loop, tolerance, 0, far, keep);
    simplify_range(loop, tolerance, far, ring.size(), keep);
    std::vector<Vec2> out;
    for (size_t i = 0; i < ring.size(); i++) if (keep[i]) out.push_back(ring[i]);
    return out.size() >= 3 ? out : std::vector<Vec2>{};
}

double polygon_area(const std::vector<Vec2>& polygon) {
    double twice = 0;
    for (size_t i = 0; i < polygon.size(); i++) {
        const Vec2& a = polygon[i];
        const Vec2& b = polygon[(i + 1) % polygon.size()];
        twice += a.x * b.y - b.x * a.y;
    }
    return twice / 2;
}

bool triangulate(const std::vector<Vec2>& polygon, std::vector<uint32_t>& out, uint32_t offset) {
    const size_t n = polygon.size();
    if (n < 3) return false;
    const double area = polygon_area(polygon);
    if (!(std::fabs(area) > 1e-9)) return false;

    // a ring of indices, in the order that goes counter-clockwise on the screen's y-down axes (positive area there is clockwise: flip)
    std::vector<int> prev(n), next(n);
    std::vector<size_t> order(n);
    for (size_t i = 0; i < n; i++) order[i] = area > 0 ? i : n - 1 - i;
    for (size_t k = 0; k < n; k++) {
        prev[order[k]] = (int)order[(k + n - 1) % n];
        next[order[k]] = (int)order[(k + 1) % n];
    }
    const double eps = 1e-12 * std::max(1.0, std::fabs(area));
    // with positive area (clockwise, y down) a convex corner has a positive cross product; the order above keeps that
    auto convex = [&](int p, int c, int nx) { return cross3(polygon[(size_t)p], polygon[(size_t)c], polygon[(size_t)nx]) > eps; };
    auto in_triangle = [&](const Vec2& q, const Vec2& a, const Vec2& b, const Vec2& c) {
        auto side = [](const Vec2& p1, const Vec2& p2, const Vec2& p3) { return (p1.x - p3.x) * (p2.y - p3.y) - (p2.x - p3.x) * (p1.y - p3.y); };
        const double s1 = side(q, a, b), s2 = side(q, b, c), s3 = side(q, c, a);
        const bool neg = s1 < 0 || s2 < 0 || s3 < 0, pos = s1 > 0 || s2 > 0 || s3 > 0;
        return !(neg && pos);                                          // on an edge counts as inside
    };
    auto same = [](const Vec2& a, const Vec2& b) { return a.x == b.x && a.y == b.y; };

    size_t remaining = n;
    int cur = (int)order[0];
    size_t fails = 0;
    bool any = false;
    auto emit = [&](int a, int b, int c) {
        out.push_back(offset + (uint32_t)a);
        out.push_back(offset + (uint32_t)b);
        out.push_back(offset + (uint32_t)c);
        any = true;
    };
    auto remove = [&](int v) {
        next[(size_t)prev[(size_t)v]] = next[(size_t)v];
        prev[(size_t)next[(size_t)v]] = prev[(size_t)v];
        remaining--;
    };
    while (remaining > 3) {
        const int p = prev[(size_t)cur], nx = next[(size_t)cur];
        bool ear = false;
        if (convex(p, cur, nx)) {
            ear = true;
            const Vec2 &a = polygon[(size_t)p], &b = polygon[(size_t)cur], &c = polygon[(size_t)nx];
            for (int k = next[(size_t)nx]; k != p; k = next[(size_t)k]) {
                const Vec2& q = polygon[(size_t)k];
                if (same(q, a) || same(q, b) || same(q, c)) continue;
                if (in_triangle(q, a, b, c)) { ear = false; break; }
            }
        }
        if (ear) {
            emit(p, cur, nx);
            remove(cur);
            cur = nx;
            fails = 0;
            continue;
        }
        cur = nx;
        if (++fails < remaining) continue;
        // a full turn and no ear: take out a point that makes no corner (collinear, or a spike that doubles back)...
        bool removed = false;
        int v = cur;
        for (size_t k = 0; k < remaining; k++, v = next[(size_t)v]) {
            const double c = cross3(polygon[(size_t)prev[(size_t)v]], polygon[(size_t)v], polygon[(size_t)next[(size_t)v]]);
            if (std::fabs(c) <= eps) { cur = next[(size_t)v]; remove(v); removed = true; break; }
        }
        // ...else the polygon is not simple: cut the corner anyway, so that it ends
        if (!removed) {
            int best = cur;
            double most = -1e300;
            v = cur;
            for (size_t k = 0; k < remaining; k++, v = next[(size_t)v]) {
                const double c = cross3(polygon[(size_t)prev[(size_t)v]], polygon[(size_t)v], polygon[(size_t)next[(size_t)v]]);
                if (c > most) { most = c; best = v; }
            }
            if (most > 0) emit(prev[(size_t)best], best, next[(size_t)best]);
            cur = next[(size_t)best];
            remove(best);
        }
        fails = 0;
    }
    if (remaining == 3) {
        const int a = cur, b = next[(size_t)cur], c = next[(size_t)b];
        if (std::fabs(cross3(polygon[(size_t)a], polygon[(size_t)b], polygon[(size_t)c])) > eps) emit(a, b, c);
    }
    return any;
}

}  // namespace imw
