#pragma once
#include <algorithm>
#include <cmath>

namespace ribbon {
struct Point { double x, y; };
struct Arc {
    Point start, end;
    double rise;
    double length() const { return std::hypot(end.x - start.x, end.y - start.y); }
    int segments() const {
        return std::clamp(int(std::ceil(std::min(128., (length() + 2. * std::abs(rise)) / 12.))), 4, 128);
    }
    Point point(double t) const {
        auto dx = end.x - start.x, dy = end.y - start.y;
        auto d = length();
        double bend = d > 0. ? 4. * rise * t * (1. - t) / d : 0.;
        return {start.x + dx * t - dy * bend, start.y + dy * t + dx * bend};
    }
};
}
