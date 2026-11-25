#pragma once
#include "image.hpp"
#include <cmath>

namespace friendicon {
inline mosaic::Plan avatarPlan(mosaic::Image const& capture) {
    if (capture.width != capture.height || capture.width <= 0) return {};
    // Keep neighbouring ice facets mergeable while retaining outlines and name strokes.
    for (int side : {144, 128, 112, 96}) {
        auto sampled = mosaic::resized(capture,side);
        for (auto& pixel : sampled.pixels) {
            auto tone = [](unsigned c) { return static_cast<uint8_t>(((c*31+127)/255)*255/31); };
            pixel = {tone(pixel.r),tone(pixel.g),tone(pixel.b),255};
        }
        auto plan = mosaic::nativePlan(sampled);
        if (plan.tiles.size() <= 4800 || side == 96) return plan;
    }
    return {};
}

inline bool isAvatarRim(mosaic::Tile const& t, int side) {
    if (!side || t.color.g < 140 || t.color.b < 145) return false;
    float x=(t.x+t.width*.5f)/side-.5f, y=(t.y+t.height*.5f)/side-.5f;
    float radius2=x*x+y*y;
    return radius2 >= .446f*.446f && radius2 <= .468f*.468f;
}
}
