#pragma once
#include "../../winter-workshop/drawing.hpp"

namespace winter::workshop::mosaic_tiles {
inline Drawing paint(int n) {
    Drawing d;
    int rows = std::max(2, n / 3);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < rows; ++j) {
            double x = double(i) / n, y = double(j) / n, w = 1. / n;
            d.line({x, y}, {x + w, y}, .006, 2);
            d.line({x, y}, {x, y + w}, .006, 2);
            if (i == n - 1)
                d.line({x + w, y}, {x + w, y + w}, .006, 2);
            if (j == rows - 1)
                d.line({x, y + w}, {x + w, y + w}, .006, 2);
            bool slash = (i + j) % 2;
            d.line({x, y + (slash ? 0 : w)}, {x + w, y + (slash ? w : 0)}, .012, slash ? 1 : 0);
            d.dot({x + w * .5, y + w * .5}, .022, 1);
        }
    return d;
}
} // namespace winter::workshop::mosaic_tiles
