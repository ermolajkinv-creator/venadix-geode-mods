#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace wintertools::motion {
struct Point {
    double x, y;
};
struct Step {
    double dx, dy, seconds;
    bool curved = false;
};
inline constexpr size_t maxKeys = 32;
inline bool valid(Step s, double minimum) {
    return std::isfinite(s.dx) && std::abs(s.dx) <= 100 && std::isfinite(s.dy) && std::abs(s.dy) <= 100 &&
           std::isfinite(s.seconds) && s.seconds >= minimum && s.seconds <= 60;
}
inline Point endpoint(std::vector<Step> const& steps, size_t count) {
    Point p{};
    for (size_t i = 0; i < count; ++i) {
        p.x += steps[i].dx;
        p.y += steps[i].dy;
    }
    return p;
}
// Hold neighbouring keys still, including the key after the one under the finger.
inline void moveKey(std::vector<Step>& steps, size_t i, Point desired) {
    auto before = endpoint(steps, i);
    auto& s = steps[i];
    auto axis = [&](double v, double& current, double Step::* member) {
        double lo = -100, hi = 100;
        if (i + 1 < steps.size()) {
            auto& next = steps[i + 1].*member;
            double span = current + next;
            lo = std::max(lo, span - 100);
            hi = std::min(hi, span + 100);
            next = span - std::clamp(v, lo, hi);
        }
        current = std::clamp(v, lo, hi);
    };
    axis(desired.x - before.x, s.dx, &Step::dx);
    axis(desired.y - before.y, s.dy, &Step::dy);
}
inline bool eraseKey(std::vector<Step>& steps, size_t key) {
    if (steps.size() < 2)
        return false;
    if (key + 1 < steps.size()) {
        auto& next = steps[key + 1];
        double dx = steps[key].dx + next.dx, dy = steps[key].dy + next.dy;
        if (std::abs(dx) > 100 || std::abs(dy) > 100)
            return false;
        next.dx = dx;
        next.dy = dy;
    }
    steps.erase(steps.begin() + key);
    return true;
}
// Segment coordinates are relative to its start. Use adjacent directions for the
// preview and for a ride whose native orb animation isn't running (legacy routes).
struct Segment {
    Point delta, startTangent, endTangent;
    bool curved;

    Point offset(double t) const {
        if (!curved || t == 0 || t == 1)
            return {delta.x * t, delta.y * t};
        double a = t * (1 - t) * (1 - t), b = -t * t * (1 - t), h = t * t * (3 - 2 * t);
        return {h * delta.x + a * startTangent.x + b * endTangent.x,
                h * delta.y + a * startTangent.y + b * endTangent.y};
    }
};
inline Segment segment(Point previous, Point delta, Point next, bool curved) {
    if (!curved || (delta.x == 0 && delta.y == 0))
        return {delta, {}, {}, false};
    double length = std::hypot(delta.x, delta.y);
    auto tangent = [&](Point neighbour) -> Point {
        double other = std::hypot(neighbour.x, neighbour.y);
        if (other == 0)
            return delta;
        // Chord-length weighting keeps a short leg next to a long one local.
        double ratio = length / (length + other);
        return {(delta.x + neighbour.x) * ratio, (delta.y + neighbour.y) * ratio};
    };
    return {delta, tangent(previous), tangent(next), true};
}
inline Segment segment(std::vector<Step> const& steps, size_t i, bool nativeMoves) {
    auto delta = [&](size_t n) { return Point{steps[n].dx, steps[n].dy}; };
    auto d = delta(i);
    if (nativeMoves)
        return {{std::round(d.x * 30) / 30, std::round(d.y * 30) / 30}, {}, {}, false};
    return segment(i ? delta(i - 1) : d, d, i + 1 < steps.size() ? delta(i + 1) : d, steps[i].curved);
}
// Draw and frame the editable coordinates. Moves round to level units only at playback/export.
template <class Visit> void visitPath(std::vector<Step> const& steps, bool nativeMoves, Visit visit) {
    Point start{};
    visit(start);
    for (size_t i = 0; i < steps.size(); ++i) {
        auto leg = nativeMoves ? Segment{{steps[i].dx, steps[i].dy}, {}, {}, false} : segment(steps, i, false);
        int pieces = leg.curved ? 24 : 1;
        for (int j = 1; j <= pieces; ++j) {
            auto d = leg.offset(double(j) / pieces);
            visit(Point{start.x + d.x, start.y + d.y});
        }
        start.x += leg.delta.x;
        start.y += leg.delta.y;
    }
}
inline Point sample(std::vector<Step> const& steps, double time, bool nativeMoves) {
    Point p{};
    for (size_t i = 0; i < steps.size(); ++i) {
        auto leg = segment(steps, i, nativeMoves);
        auto seconds = steps[i].seconds;
        if (time <= seconds) {
            double t = std::clamp(time / seconds, 0., 1.);
            auto d = leg.offset((1. - std::cos(t * std::numbers::pi)) * .5);
            return {p.x + d.x, p.y + d.y};
        }
        p.x += leg.delta.x;
        p.y += leg.delta.y;
        time -= seconds;
    }
    return p;
}
} // namespace wintertools::motion
