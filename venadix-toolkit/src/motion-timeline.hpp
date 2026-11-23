#pragma once

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace motion {
    struct Point {
        double x = 0, y = 0;
        Point operator+(Point p) const { return {x + p.x, y + p.y}; }
        Point operator-(Point p) const { return {x - p.x, y - p.y}; }
        Point operator*(double k) const { return {x * k, y * k}; }
    };

    // A Move contributes a change in velocity at each sample, or a jump for a zero-time move.
    // Events from different groups can then be summed without re-running triggers when scrubbing back.
    struct Event { Point velocityChange, jump; };
    using Events = std::map<double, Event>;

    template <class Offset>
    void addMove(Events& events, double start, double duration, int steps, Offset offset) {
        if (duration == 0) {
            auto& event = events[start];
            event.jump = event.jump + offset(1.);
            return;
        }
        Point position{}, previousVelocity{};
        double t = start;
        for (int i = 1; i <= steps; ++i) {
            double fraction = double(i) / steps;
            double next = start + duration * fraction;
            if (next <= t) continue;
            Point target = offset(fraction);
            Point velocity = (target - position) * (1. / (next - t));
            auto& event = events[t];
            event.velocityChange = event.velocityChange + (velocity - previousVelocity);
            position = target;
            previousVelocity = velocity;
            t = next;
        }
        auto& end = events[t];
        end.velocityChange = end.velocityChange - previousVelocity;
    }

    inline void merge(Events& into, Events const& from) {
        for (auto const& [time, event] : from) {
            auto& out = into[time];
            out.velocityChange = out.velocityChange + event.velocityChange;
            out.jump = out.jump + event.jump;
        }
    }

    struct Key { double time; Point before, after, velocity; };
    using Track = std::vector<Key>;

    inline Track build(Events const& events) {
        Track keys;
        keys.reserve(events.size());
        Point p{}, v{};
        double last = 0;
        for (auto const& [time, event] : events) {
            Point before = p + v * (time - last);
            p = before + event.jump;
            v = v + event.velocityChange;
            keys.push_back({time, before, p, v});
            last = time;
        }
        return keys;
    }

    inline Point at(Track const& track, double time) {
        auto next = std::upper_bound(track.begin(), track.end(), time,
            [](double time, Key const& key) { return time < key.time; });
        if (next == track.begin()) return {};
        auto const& key = *std::prev(next);
        return next == track.end() ? key.after : key.after + key.velocity * (time - key.time);
    }
}
