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
inline Point sample(std::vector<Step> const& steps, double time, bool nativeMoves) {
    Point p{};
    for (auto s : steps) {
        auto t = std::clamp(time / s.seconds, 0., 1.);
        double k = (1. - std::cos(t * std::numbers::pi)) * .5;
        p.x += k * (nativeMoves ? std::round(s.dx * 30) / 30 : s.dx);
        p.y += k * (nativeMoves ? std::round(s.dy * 30) / 30 : s.dy);
        if (time <= s.seconds)
            break;
        time -= s.seconds;
    }
    return p;
}
} // namespace wintertools::motion
