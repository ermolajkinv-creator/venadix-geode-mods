#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::star_chart {
inline Drawing paint(int n) {
    Drawing d;
    std::vector<Point> stars;
    for (int i = 0; i < n * 2; ++i) {
        Point p{.04 + .92 * noise(i, 9), .025 + .32 * noise(i, 11)};
        if (!stars.empty()) {
            auto distance = [&](Point q) { return std::hypot(q.x - p.x, q.y - p.y); };
            auto nearest = std::min_element(stars.begin(), stars.end(),
                                            [&](Point a, Point b) { return distance(a) < distance(b); });
            d.line(*nearest, p, .005, 2);
        }
        stars.push_back(p);
        d.dot(p, .012 + .018 * noise(i, 4), i % 2);
        if (i % 5 == 0)
            d.ring(p, .023, 8, 1, .004);
    }
    return d;
}
} // namespace winter::workshop::star_chart
