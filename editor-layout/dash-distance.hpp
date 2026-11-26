#pragma once
#include "motion-route.hpp"

namespace wintertools::motion {
// Moving spans spend the distance of one vanilla physics step. Holds spend game seconds.
// Crossing a boundary consumes the same fraction of both budgets.
struct DashCursor {
    size_t span = 0;
    double used = 0;
};
class DashDistance {
    struct Span {
        Point start, end;
        double cost;
        bool hold;
    };
    std::vector<Span> spans;
    Point end{};

  public:
    void hold(double seconds) {
        if (seconds > 0)
            spans.push_back({end, end, seconds, true});
    }
    void append(Segment leg, double seconds) {
        if (!leg.delta.x && !leg.delta.y) {
            hold(seconds);
            return;
        }
        Point base = end;
        visitSegment(leg, [&](Point offset) {
            Point to{base.x + offset.x, base.y + offset.y};
            double length = std::hypot(to.x - end.x, to.y - end.y);
            if (length > 0)
                spans.push_back({end, to, length, false});
            end = to;
        });
    }
    bool finished(DashCursor const& c) const { return c.span >= spans.size(); }
    Point advance(DashCursor& c, double distance, double seconds) const {
        while (!finished(c)) {
            auto const& s = spans[c.span];
            double budget = s.hold ? seconds : distance;
            double remaining = s.cost - c.used;
            if (budget < remaining) {
                c.used += budget;
                double t = c.used / s.cost;
                return {s.start.x + (s.end.x - s.start.x) * t, s.start.y + (s.end.y - s.start.y) * t};
            }
            double left = budget > 0 ? 1. - remaining / budget : 0.;
            seconds *= left;
            distance *= left;
            ++c.span;
            c.used = 0;
        }
        return end;
    }
};
} // namespace wintertools::motion
