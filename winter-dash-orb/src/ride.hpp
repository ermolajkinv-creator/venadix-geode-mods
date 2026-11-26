#pragma once
#include "../../editor-layout/dash-distance.hpp"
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
    struct RunEasing {
        double start, seconds;
        int type;
        float rate;
    };
    std::vector<RunEasing> keyEasings;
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
    // Native keyframe animations may span several reference-only points. Compute
    // the timing once at activation so a practice checkpoint retains the schedule.
    static std::shared_ptr<Track const> fromKeys(std::vector<Leg> const& source,
                                                 std::vector<wintertools::motion::KeyTiming> const& timing) {
        if (source.empty() || timing.size() != source.size())
            return {};
        auto track = std::make_shared<Track>();
        bool valid = true;
        wintertools::motion::resolveKeyTimes(
            timing, [&](size_t i, wintertools::motion::KeyRun run, double seconds) {
                auto leg = source[i];
                leg.start = track->duration;
                leg.duration = seconds;
                if (run.end > run.first + 1) {
                    if (i == run.first && leg.easing != 0 && run.seconds > 0)
                        track->keyEasings.push_back({leg.start, run.seconds, leg.easing, leg.rate});
                    leg.easing = 0;
                }
                if (!track->add(leg))
                    valid = false;
            });
        return valid ? track : nullptr;
    }
    std::shared_ptr<wintertools::motion::DashDistance const> distancePath() const {
        using namespace wintertools::motion;
        auto path = std::make_shared<DashDistance>();
        auto sorted = legs;
        std::stable_sort(sorted.begin(), sorted.end(),
                         [](Leg const& a, Leg const& b) { return a.start < b.start; });
        double endTime = 0;
        for (size_t i = 0; i < sorted.size(); ++i) {
            auto& leg = sorted[i];
            double gap = leg.start - endTime;
            // Spawn delays are serialized separately from durations. Allow for GD's float rounding.
            constexpr double tolerance = .0002;
            if (gap < -tolerance)
                return {}; // Concurrent, hand-edited moves compose in time.
            if (gap > tolerance)
                path->hold(gap);
            auto previous = i ? sorted[i - 1].delta : leg.delta;
            auto next = i + 1 < sorted.size() ? sorted[i + 1].delta : leg.delta;
            path->append(segment(previous, leg.delta, next, leg.curved), leg.duration);
            endTime = leg.start + leg.duration;
        }
        return path;
    }
    template <class Ease> Point displacement(double time, Ease ease) const {
        for (auto const& run : keyEasings) {
            if (time > run.start && time < run.start + run.seconds) {
                auto progress = float((time - run.start) / run.seconds);
                time =
                    run.start + run.seconds * std::clamp(double(ease(progress, run.type, run.rate)), 0., 1.);
                break;
            }
        }
        Point p{};
        for (size_t i = 0; i < legs.size(); ++i) {
            auto const& leg = legs[i];
            if (time < leg.start)
                continue;
            double t = leg.duration ? std::clamp((time - leg.start) / leg.duration, 0., 1.) : 1.;
            if (leg.easing != 0 && t > 0 && t < 1)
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
