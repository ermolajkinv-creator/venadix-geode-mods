#pragma once
#include "image.hpp"
#include <algorithm>
#include <cmath>
#include <fmt/format.h>

namespace mosaic {
inline std::string tint(mosaic::Pixel c, bool precise) {
    int high = std::max({c.r,c.g,c.b}), low = std::min({c.r,c.g,c.b});
    int range = high-low;
    double hue = 0.;
    if (range) {
        if (high == c.r) hue = double(c.g-c.b)/range;
        else if (high == c.g) hue = 2.+double(c.b-c.r)/range;
        else hue = 4.+double(c.r-c.g)/range;
    }
    double degrees = precise ? hue*60. : std::round(hue*60.);
    if (degrees > 180.) degrees -= 360.;
    return fmt::format("{:.{}f}a{:.5f}a{:.5f}a1a1",degrees,precise ? 5 : 0,
        high ? double(range)/high : 0.,high/255.-1.);
}
}
