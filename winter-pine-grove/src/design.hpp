#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::pine_grove {
inline Drawing paint(int n) {
    Drawing d;
    for (int i = 0; i < n; ++i) {
        double x = (i + .5) / n;
        double height = .16 + .18 * noise(i, 1);
        double width = .78 / n;
        d.line({x, 0}, {x, height * .90}, .016, 2);
        for (int tier = 0; tier < 3; ++tier) {
            double foot = .045 + tier * height * .22, top = foot + height * .48;
            double radius = width * (1 - .23 * tier);
            d.line({x - radius, foot}, {x, top}, .011, i % 2);
            d.line({x, top}, {x + radius, foot}, .011, i % 2);
            d.line({x + radius, foot}, {x - radius, foot}, .007, 2);
        }
    }
    return d;
}
} // namespace winter::workshop::pine_grove
