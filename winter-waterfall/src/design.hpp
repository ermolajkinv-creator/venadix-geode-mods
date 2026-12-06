#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::waterfall {
inline Drawing paint(int n) {
    Drawing d;
    for (int i = 0; i < n; ++i) {
        double x = (i + .5) / n, lip = .40 + .04 * noise(i, 3);
        d.line({x - .035, lip}, {x, lip}, .012, 2);
        d.line({x, lip}, {x + .015, lip - .05}, .014);
        d.line({x + .015, lip - .05}, {x + .023, .055 + noise(i, 5) * .11}, .008, 1);
        for (int k = 0; k < 3; ++k)
            d.dot({x + (noise(3 * i + k, 8) - .5) * .07, .03 + noise(3 * i + k, 9) * .055},
                  .015 + .025 * noise(i + k, 4), k % 2);
    }
    d.line({0, .025}, {1, .025}, .014, 2);
    return d;
}
} // namespace winter::workshop::waterfall
