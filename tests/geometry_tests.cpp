// Tests for the flat geometry the map is made of: clipping lines and polygons to a window, simplifying, and cutting polygons into
// triangles (checked against a plain sampling of random points, on shapes that are made to be hard).
#include <cmath>
#include <random>
#include <vector>

#include "check.h"

#include "../src/geometry.h"

namespace {

using namespace imw;

const double PI = 3.14159265358979323846;

bool inside_polygon(const Vec2& p, const std::vector<Vec2>& poly) {            // even-odd
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        if (((poly[i].y > p.y) != (poly[j].y > p.y)) && (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x)) in = !in;
    return in;
}

bool inside_triangle(const Vec2& p, const Vec2& a, const Vec2& b, const Vec2& c) {
    auto side = [](const Vec2& p1, const Vec2& p2, const Vec2& p3) { return (p1.x - p3.x) * (p2.y - p3.y) - (p2.x - p3.x) * (p1.y - p3.y); };
    const double s1 = side(p, a, b), s2 = side(p, b, c), s3 = side(p, c, a);
    const bool neg = s1 < 0 || s2 < 0 || s3 < 0, pos = s1 > 0 || s2 > 0 || s3 > 0;
    return !(neg && pos);
}

double distance_to_segment(const Vec2& p, const Vec2& a, const Vec2& b) {
    const double dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy;
    double t = len2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2 : 0;
    t = std::max(0.0, std::min(1.0, t));
    return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}

double distance_to_outline(const Vec2& p, const std::vector<Vec2>& poly) {
    double best = 1e18;
    for (size_t i = 0; i < poly.size(); i++) best = std::min(best, distance_to_segment(p, poly[i], poly[(i + 1) % poly.size()]));
    return best;
}

// The triangles cover the polygon: every sample well inside it is in a triangle, every sample well outside is in none, and the triangles'
// areas add up to the polygon's.
void check_triangulation(const std::vector<Vec2>& poly, std::mt19937& rng, const Rect& where, int samples = 400) {
    std::vector<uint32_t> tri;
    const bool ok = triangulate(poly, tri);
    CHECK(ok);
    if (!ok) return;
    CHECK(tri.size() % 3 == 0);
    double sum = 0;
    for (size_t k = 0; k < tri.size(); k += 3) {
        const std::vector<Vec2> t{poly[tri[k]], poly[tri[k + 1]], poly[tri[k + 2]]};
        sum += std::fabs(polygon_area(t));
    }
    CHECK_NEAR(sum, std::fabs(polygon_area(poly)), 1e-6 * std::max(1.0, std::fabs(polygon_area(poly))));
    for (int s = 0; s < samples; s++) {
        const Vec2 p{where.left + (rng() % 100000) / 100000.0 * (where.right - where.left), where.top + (rng() % 100000) / 100000.0 * (where.bottom - where.top)};
        if (distance_to_outline(p, poly) < 1e-3) continue;                          // too near an edge to say
        bool covered = false;
        for (size_t k = 0; k < tri.size() && !covered; k += 3) covered = inside_triangle(p, poly[tri[k]], poly[tri[k + 1]], poly[tri[k + 2]]);
        CHECK(covered == inside_polygon(p, poly));
    }
}

std::vector<Vec2> star(std::mt19937& rng, int points, double cx, double cy, double r_min, double r_max) {
    std::vector<Vec2> p;
    for (int i = 0; i < points; i++) {
        const double a = 2 * PI * i / points, r = r_min + (r_max - r_min) * (rng() % 1000) / 1000.0;
        p.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
    }
    return p;
}

void clip_line_tests() {
    const Rect box{0, 0, 100, 50};
    std::vector<std::vector<Vec2>> out;
    clip_polyline({{-10, 25}, {110, 25}}, box, out);                                   // straight across
    CHECK(out.size() == 1 && out[0].size() == 2 && out[0][0].x == 0 && out[0][1].x == 100);
    out.clear();
    clip_polyline({{10, 10}, {20, 20}, {30, 10}}, box, out);                           // wholly inside: as it is
    CHECK(out.size() == 1 && out[0].size() == 3);
    out.clear();
    clip_polyline({{10, 10}, {200, 10}, {200, 40}, {10, 40}}, box, out);               // leaves and comes back: two pieces
    CHECK(out.size() == 2);
    CHECK_NEAR(out[0].back().x, 100, 1e-9);
    CHECK_NEAR(out[1].front().x, 100, 1e-9);
    out.clear();
    clip_polyline({{-10, -10}, {-5, 200}, {-1, 5}}, box, out);                         // wholly outside
    CHECK(out.empty());
    out.clear();
    clip_polyline({{10, 10}, {20, 20}, {NAN, 5}, {30, 10}, {40, 10}}, box, out);       // a point that is not a number breaks the line
    CHECK(out.size() == 2);
    out.clear();
    clip_polyline({{5, 5}}, box, out);
    CHECK(out.empty());
    // every piece is inside the box, and a point of the original line is in a piece if it is inside the box
    std::mt19937 rng(7);
    for (int round = 0; round < 300; round++) {
        std::vector<Vec2> line;
        for (int i = 0; i < 12; i++) line.push_back({(double)(rng() % 400) - 150, (double)(rng() % 300) - 125});
        out.clear();
        clip_polyline(line, box, out);
        for (const auto& piece : out) {
            CHECK(piece.size() >= 2);
            for (const Vec2& p : piece) CHECK(p.x >= -1e-9 && p.x <= 100 + 1e-9 && p.y >= -1e-9 && p.y <= 50 + 1e-9);
        }
        for (size_t i = 0; i + 1 < line.size(); i++) {                                   // a point part way along a segment
            const Vec2 m{(line[i].x + line[i + 1].x) / 2, (line[i].y + line[i + 1].y) / 2};
            if (!(m.x > 0.01 && m.x < 99.99 && m.y > 0.01 && m.y < 49.99)) continue;
            bool found = false;
            for (const auto& piece : out)
                for (size_t k = 0; k + 1 < piece.size(); k++) found = found || distance_to_segment(m, piece[k], piece[k + 1]) < 1e-6;
            CHECK(found);
        }
    }
}

void clip_polygon_tests() {
    const Rect box{0, 0, 100, 50};
    CHECK(clip_polygon({{10, 10}, {30, 10}, {20, 30}}, box).size() == 3);                  // inside: as it is
    CHECK(clip_polygon({{-50, -50}, {-30, -50}, {-40, -30}}, box).empty());                // outside
    const std::vector<Vec2> all = clip_polygon({{-50, -50}, {200, -50}, {200, 200}, {-50, 200}}, box);   // round the whole box: the box
    CHECK(all.size() == 4 && std::fabs(polygon_area(all)) == 5000);
    CHECK(clip_polygon({{NAN, 0}, {1, 0}, {1, 1}}, box).empty());
    // random polygons: the clipped one is the part of the original inside the box
    std::mt19937 rng(11);
    for (int round = 0; round < 200; round++) {
        const std::vector<Vec2> poly = star(rng, 5 + (int)(rng() % 30), 20 + (double)(rng() % 60), 10 + (double)(rng() % 30), 5, 90);
        const std::vector<Vec2> clipped = clip_polygon(poly, box);
        for (int s = 0; s < 200; s++) {
            const Vec2 p{(rng() % 100000) / 1000.0, (rng() % 50000) / 1000.0};
            if (distance_to_outline(p, poly) < 1e-3) continue;
            if (!clipped.empty() && distance_to_outline(p, clipped) < 1e-3) continue;
            CHECK((!clipped.empty() && inside_polygon(p, clipped)) == inside_polygon(p, poly));
        }
    }
}

void simplify_tests() {
    // a straight line with some wobble under the tolerance goes down to its ends
    std::vector<Vec2> line;
    for (int i = 0; i <= 50; i++) line.push_back({(double)i, (i % 2) * 0.3});
    const std::vector<Vec2> s = simplify_open(line, 0.5);
    CHECK(s.size() == 2 && s.front().x == 0 && s.back().x == 50);
    // none is further than the tolerance from what is left
    std::mt19937 rng(5);
    for (int round = 0; round < 100; round++) {
        std::vector<Vec2> wild;
        double x = 0, y = 0;
        for (int i = 0; i < 200; i++) { x += (rng() % 100) / 20.0; y += ((int)(rng() % 100) - 50) / 20.0; wild.push_back({x, y}); }
        const double tol = 0.7;
        const std::vector<Vec2> kept = simplify_open(wild, tol);
        CHECK(kept.size() >= 2 && kept.size() <= wild.size());
        CHECK(kept.front().x == wild.front().x && kept.back().x == wild.back().x);
        double worst = 0;
        for (const Vec2& p : wild) {
            double best = 1e18;
            for (size_t k = 0; k + 1 < kept.size(); k++) best = std::min(best, distance_to_segment(p, kept[k], kept[k + 1]));
            worst = std::max(worst, best);
        }
        CHECK(worst <= tol + 1e-9);
    }
    // a closed ring: a circle loses points but stays round, a speck vanishes
    std::vector<Vec2> circle;
    for (int i = 0; i < 360; i++) circle.push_back({100 * std::cos(i * PI / 180), 100 * std::sin(i * PI / 180)});
    const std::vector<Vec2> ring = simplify_closed(circle, 0.5);
    CHECK(ring.size() > 12 && ring.size() < 100);
    CHECK_NEAR(polygon_area(ring), PI * 100 * 100, 0.01 * PI * 100 * 100);
    std::vector<Vec2> speck{{0, 0}, {0.1, 0}, {0.1, 0.1}, {0, 0.1}};
    CHECK(simplify_closed(speck, 0.5).empty());
    CHECK(simplify_closed({{1, 1}, {1, 1}, {1, 1}}, 0.5).empty());
}

void triangulate_tests() {
    std::vector<uint32_t> tri;
    CHECK(!triangulate({}, tri) && !triangulate({{0, 0}, {1, 1}}, tri) && !triangulate({{0, 0}, {1, 1}, {2, 2}}, tri));   // no area
    CHECK(tri.empty());
    // a triangle, a square, either way round
    CHECK(triangulate({{0, 0}, {10, 0}, {0, 10}}, tri) && tri.size() == 3);
    tri.clear();
    CHECK(triangulate({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, tri) && tri.size() == 6);
    tri.clear();
    CHECK(triangulate({{0, 10}, {10, 10}, {10, 0}, {0, 0}}, tri) && tri.size() == 6);
    // the offset goes into every index
    tri.clear();
    CHECK(triangulate({{0, 0}, {10, 0}, {0, 10}}, tri, 100));
    for (uint32_t i : tri) CHECK(i >= 100 && i < 103);

    std::mt19937 rng(3);
    const Rect where{-120, -120, 120, 120};
    // a letter L, a comb, a star: concave in the usual ways
    check_triangulation({{0, 0}, {40, 0}, {40, 10}, {10, 10}, {10, 40}, {0, 40}}, rng, {-5, -5, 45, 45});
    {
        std::vector<Vec2> comb{{0, 0}};
        for (int i = 0; i < 6; i++) { comb.push_back({10.0 * (2 * i + 1), 0}); comb.push_back({10.0 * (2 * i + 1), 30}); comb.push_back({10.0 * (2 * i + 2), 30}); comb.push_back({10.0 * (2 * i + 2), 0}); }
        comb.push_back({130, 0}); comb.push_back({130, -10}); comb.push_back({0, -10});
        check_triangulation(comb, rng, {-5, -15, 135, 35});
    }
    for (int round = 0; round < 150; round++) check_triangulation(star(rng, 8 + (int)(rng() % 120), 0, 0, 10, 100), rng, where);
    // points that are collinear, repeated, or double back
    check_triangulation({{0, 0}, {5, 0}, {10, 0}, {10, 5}, {10, 10}, {5, 10}, {0, 10}, {0, 5}}, rng, {-2, -2, 12, 12});
    check_triangulation({{0, 0}, {10, 0}, {10, 0}, {10, 10}, {0, 10}, {0, 10}}, rng, {-2, -2, 12, 12});
    // the polygons that clipping makes: pieces joined along the border of the window
    const Rect box{0, 0, 100, 60};
    int made = 0;
    for (int round = 0; round < 400; round++) {
        const std::vector<Vec2> poly = star(rng, 6 + (int)(rng() % 80), 30 + (double)(rng() % 40), 20 + (double)(rng() % 20), 5, 110);
        const std::vector<Vec2> clipped = clip_polygon(poly, box);
        if (clipped.size() < 3 || std::fabs(polygon_area(clipped)) < 1) continue;
        made++;
        check_triangulation(clipped, rng, {-10, -10, 110, 70}, 200);
    }
    CHECK(made > 300);
    // a polygon of many points (a coast): fast enough
    {
        std::vector<Vec2> coast = star(rng, 4000, 0, 0, 80, 100);
        tri.clear();
        CHECK(triangulate(coast, tri) && tri.size() == 3 * (coast.size() - 2));
    }
    // a polygon that is not simple (a bow tie) still ends, with something
    tri.clear();
    triangulate({{0, 0}, {10, 10}, {10, 0}, {0, 10}}, tri);
}

}  // namespace

int main() {
    clip_line_tests();
    clip_polygon_tests();
    simplify_tests();
    triangulate_tests();
    if (failures == 0) std::printf("all geometry tests passed\n");
    else std::printf("%d check(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
