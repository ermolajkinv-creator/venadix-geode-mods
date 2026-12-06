#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::circuit_weaver {
inline Drawing paint(int n) {
    Drawing d;
    for (int lane = 0; lane < n; ++lane) {
        double y = lane * .034, bend = .18 + .54 * lane / n;
        d.line({.03, y}, {bend, y}, .008, 2);
        d.line({bend, y}, {bend + .11, y + .11}, .010);
        d.line({bend + .11, y + .11}, {.95, y + .11}, .008, 1);
        d.ring({.95, y + .11}, .015, 6, 0, .005);
        d.dot({.03, y}, .016, 1);
    }
    return d;
}
} // namespace winter::workshop::circuit_weaver
