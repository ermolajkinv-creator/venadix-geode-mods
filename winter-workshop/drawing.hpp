#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace winter::workshop {
struct Point {
    double x = 0, y = 0;
};
struct Mark {
    Point a, b;
    double width;
    bool round;
    int ink;
};
struct Drawing {
    std::vector<Mark> marks;
    void line(Point a, Point b, double width = .009, int ink = 0) {
        if (std::hypot(b.x - a.x, b.y - a.y) > .00001)
            marks.push_back({a, b, width, false, ink});
    }
    void dot(Point p, double diameter = .025, int ink = 1) { marks.push_back({p, p, diameter, true, ink}); }
    void ring(Point p, double r, int sides = 12, int ink = 0, double width = .008) {
        for (int i = 0; i < sides; ++i) {
            double a = 2 * std::numbers::pi * i / sides, b = 2 * std::numbers::pi * (i + 1) / sides;
            line({p.x + r * std::cos(a), p.y + r * std::sin(a)},
                 {p.x + r * std::cos(b), p.y + r * std::sin(b)}, width, ink);
        }
    }
};
inline double noise(unsigned i, unsigned stream) {
    uint32_t h = (i + 1) * 0x9e3779b9u + stream * 0x85ebca6bu;
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return double(h ^ (h >> 16)) / 4294967295.;
}
struct Axis {
    Point start, end;
    double span() const { return std::hypot(end.x - start.x, end.y - start.y); }
    bool valid() const { return std::isfinite(span()) && span() >= 30 && span() <= 1920; }
    Point project(Point p, bool flip) const {
        double dx = end.x - start.x, dy = end.y - start.y;
        double y = flip ? -p.y : p.y;
        return {start.x + p.x * dx - y * dy, start.y + p.x * dy + y * dx};
    }
};
} // namespace winter::workshop
