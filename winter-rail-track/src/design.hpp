#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::rail_track {
inline Drawing paint(int n) {
    Drawing d;
    for (double y : {.065, .205}) {
        d.line({0, y}, {1, y}, .020, 0);
        d.line({0, y + .01}, {1, y + .01}, .005, 1);
    }
    for (int i = 0; i <= 2 * n; ++i) {
        double x = double(i) / (2 * n);
        d.line({x, .025}, {x, .243}, .019, 2);
        for (double y : {.065, .205})
            d.dot({x, y}, .012, 1);
    }
    return d;
}
} // namespace winter::workshop::rail_track
