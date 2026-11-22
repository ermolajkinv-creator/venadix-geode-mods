#pragma once

#include "image.hpp"
#include <algorithm>
#include <cmath>
#include <span>

namespace friendicon {
// Crop the rendered icon and sample its premultiplied framebuffer before converting to
// straight RGBA for the image planner. Keep a small set of alpha levels for edge detail.
inline mosaic::Image iconImage(std::span<const mosaic::Pixel> source, int width, int height) {
    if (width < 1 || height < 1 || source.size() != size_t(width)*height) return {};
    int left = width, top = height, right = -1, bottom = -1;
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        if (source[size_t(y)*width+x].a < 8) continue;
        left = std::min(left, x); right = std::max(right, x);
        top = std::min(top, y); bottom = std::max(bottom, y);
    }
    if (right < left) return {};
    int w = right-left+1, h = bottom-top+1;
    double ratio = std::min(1., 48./std::max(w,h));
    mosaic::Image out;
    out.width = std::max(1, int(std::lround(w*ratio)));
    out.height = std::max(1, int(std::lround(h*ratio)));
    out.pixels.resize(out.width*out.height);
    for (int y = 0; y < out.height; ++y) for (int x = 0; x < out.width; ++x) {
        int x0 = x*w/out.width, x1 = (x+1)*w/out.width;
        int y0 = y*h/out.height, y1 = (y+1)*h/out.height;
        int r=0, g=0, b=0, a=0;
        for (int v=y0; v<y1; ++v) for (int u=x0; u<x1; ++u) {
            auto p = source[size_t(top+v)*width+left+u];
            r+=p.r; g+=p.g; b+=p.b; a+=p.a;
        }
        if (!a) continue;
        auto straight = [a](int channel) { return uint8_t(std::min(255,(channel*255+a/2)/a)); };
        int samples=(x1-x0)*(y1-y0);
        int opacity=int(std::lround(8.*a/(255.*samples)));
        if (opacity) out.pixels[y*out.width+x] = {
            straight(r),straight(g),straight(b),uint8_t((opacity*255+4)/8)};
    }
    return out;
}
}
