#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::cable_bridge {
inline Drawing paint(int n) {
    Drawing d;
    auto cable = [](double x) { return .08 + 1.00 * (x - .5) * (x - .5); };
    d.line({0, 0}, {1, 0}, .018, 2);
    for (int i = 0; i <= n; ++i) {
        double x = double(i) / n;
        d.line({x, 0}, {x, cable(x)}, .008, 2);
        if (i)
            d.line({x - 1. / n, cable(x - 1. / n)}, {x, cable(x)}, .013);
        d.dot({x, cable(x)}, .023, 1);
    }
    for (double x : {0., 1.})
        d.line({x, -.035}, {x, .38}, .022);
    return d;
}
} // namespace winter::workshop::cable_bridge
