#pragma once
#include "path.hpp"
#include <memory>
#include <optional>

namespace winterdash {
struct Leg {
    double start, duration;
    Point delta;
    int easing;
    float rate;
    bool curved = false;
};

// Move triggers may overlap or have gaps after editing. Their displacements add.
// Keep the authored track immutable so a practice checkpoint can share it.
struct Track {
    std::vector<Leg> legs;
    double duration = 0;
    bool add(Leg leg) {
        if (!std::isfinite(leg.start) || leg.start < 0 || !std::isfinite(leg.duration) || leg.duration < 0 ||
            !std::isfinite(leg.start + leg.duration) || !std::isfinite(leg.delta.x) ||
            !std::isfinite(leg.delta.y) || !std::isfinite(leg.rate))
            return false;
        legs.push_back(leg);
        duration = std::max(duration, leg.start + leg.duration);
        return true;
    }
    template <class Ease> Point displacement(double time, Ease ease) const {
        Point p{};
        for (size_t i = 0; i < legs.size(); ++i) {
            auto const& leg = legs[i];
            if (time < leg.start)
                continue;
            double t = leg.duration ? std::clamp((time - leg.start) / leg.duration, 0., 1.) : 1.;
            if (t > 0 && t < 1)
                t = ease(float(t), leg.easing, leg.rate);
            Point d = {leg.delta.x * t, leg.delta.y * t};
            if (leg.curved && t != 0 && t != 1) {
                auto prev = i ? legs[i - 1].delta : leg.delta;
                auto next = i + 1 < legs.size() ? legs[i + 1].delta : leg.delta;
                d = wintertools::motion::segment(prev, leg.delta, next, true).offset(t);
            }
            p.x += d.x;
            p.y += d.y;
        }
        return p;
    }
};

struct Ride {
    std::shared_ptr<Track const> track;
    Point origin{};
    double start = 0;
    template <class Ease> std::optional<Point> position(double now, Ease ease) const {
        if (!track || !std::isfinite(now) || now < start)
            return {};
        auto d = track->displacement(now - start, ease);
        return Point{origin.x + d.x, origin.y + d.y};
    }
};
} // namespace winterdash
