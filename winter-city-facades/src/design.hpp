#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::city_facades {
inline Drawing paint(int n) {
    Drawing d;
    for (int i = 0; i < n; ++i) {
        double a = double(i) / n + .006, b = (i + 1.) / n - .006;
        double h = .09 + noise(i, 24) * .27, mid = (a + b) / 2;
        d.line({a, 0}, {a, h}, .008, 2);
        d.line({a, h}, {b, h}, .010, 0);
        d.line({b, h}, {b, 0}, .008, 2);
        if (i % 3 == 0)
            d.line({mid, h}, {mid, h + .045}, .006, 1);
        for (int row = 1; row < int(h / .041); ++row)
            for (int col = 0; col < 2; ++col) {
                if (noise(i * 30 + row * 2 + col, 2) < .3)
                    continue;
                double x = a + (b - a) * (.25 + .50 * col);
                d.line({x - .008, row * .040}, {x + .008, row * .040}, .011, 1);
            }
    }
    return d;
}
} // namespace winter::workshop::city_facades
