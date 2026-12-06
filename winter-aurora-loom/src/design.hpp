#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::aurora_loom {
inline Drawing paint(int n) {
    Drawing d;
    auto edge = [](double x, int band) {
        return .16 + .075 * std::sin(7 * x + band * .45) + .03 * std::sin(13 * x) + band * .047;
    };
    for (int i = 0; i < 3 * n; ++i) {
        double x = double(i) / (3 * n), u = double(i + 1) / (3 * n);
        for (int b = 0; b < 3; ++b)
            d.line({x, edge(x, b)}, {u, edge(u, b)}, .008 + b * .002, b);
        d.line({x, edge(x, 0)}, {x + .012, edge(x, 2)}, .006, 2);
    }
    return d;
}
} // namespace winter::workshop::aurora_loom
