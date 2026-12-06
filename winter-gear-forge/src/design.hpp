#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::gear_forge {
inline Drawing paint(int n) {
    Drawing d;
    int teeth = n + 4;
    auto vertex = [](double angle, double r) {
        return Point{.5 + r * std::cos(angle), .31 + r * std::sin(angle)};
    };
    for (int t = 0; t < teeth; ++t) {
        double step = 2 * std::numbers::pi / teeth, a = t * step;
        std::array edge{vertex(a, .235), vertex(a + step * .18, .29), vertex(a + step * .54, .29),
                        vertex(a + step * .73, .235), vertex(a + step, .235)};
        for (size_t j = 1; j < edge.size(); ++j)
            d.line(edge[j - 1], edge[j], .014);
        if (t % 2 == 0)
            d.line(vertex(a, .082), vertex(a, .224), .014, 2);
    }
    d.ring({.5, .31}, .08, teeth, 1);
    d.ring({.5, .31}, .038, 8, 2);
    return d;
}
} // namespace winter::workshop::gear_forge
