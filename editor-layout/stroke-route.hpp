#pragma once
#include "motion-route.hpp"

namespace wintertools::motion {
// Retain the endpoints and the largest bends, even when the stroke doubles back.
inline std::vector<Step> strokeKeys(std::vector<Point> const& points, double unitsPerBlock) {
    if (points.size() < 2 || unitsPerBlock <= 0) return {};
    std::vector<size_t> keys{0, points.size() - 1};
    while (keys.size() < maxKeys + 1) {
        double largest = 1.8 * 1.8;
        size_t insertAt = 0, selected = 0;
        for (size_t edge = 1; edge < keys.size(); ++edge) {
            auto a = points[keys[edge - 1]], b = points[keys[edge]];
            double x = b.x - a.x, y = b.y - a.y, squared = x * x + y * y;
            for (size_t i = keys[edge - 1] + 1; i < keys[edge]; ++i) {
                double dx = points[i].x - a.x, dy = points[i].y - a.y;
                double t = squared > 0 ? std::clamp((dx * x + dy * y) / squared, 0., 1.) : 0.;
                double ex = dx - t * x, ey = dy - t * y, error = ex * ex + ey * ey;
                if (error > largest) { largest = error; insertAt = edge; selected = i; }
            }
        }
        if (!insertAt) break;
        keys.insert(keys.begin() + insertAt, selected);
    }
    std::vector<Step> result;
    double travelled = 0;
    for (size_t i = 1; i < keys.size(); ++i) {
        auto a = points[keys[i-1]], b = points[keys[i]];
        double dx = b.x-a.x, dy = b.y-a.y;
        if (!dx && !dy) continue;
        travelled += std::hypot(dx,dy);
        result.push_back({dx / unitsPerBlock, dy / unitsPerBlock, 1., true});
    }
    if (travelled < 5.) return {};
    return result;
}
}
