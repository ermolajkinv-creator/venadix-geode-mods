#pragma once

#include "image.hpp"
#include <algorithm>
#include <span>

namespace friendicon {
inline mosaic::Image cropVisible(std::span<const mosaic::Pixel> source, int width, int height,
                                 int minimumAlpha) {
    if (width < 1 || height < 1 || source.size() != size_t(width)*height) return {};
    int left = width, top = height, right = -1, bottom = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (source[size_t(y)*width+x].a < minimumAlpha) continue;
            left = std::min(left,x);
            right = std::max(right,x);
            top = std::min(top,y);
            bottom = std::max(bottom,y);
        }
    }
    if (right < left) return {};
    mosaic::Image result{right-left+1, bottom-top+1, {}};
    result.pixels.reserve(size_t(result.width)*result.height);
    for (int y = top; y <= bottom; ++y) {
        auto row = source.subspan(size_t(y)*width+left,result.width);
        result.pixels.insert(result.pixels.end(),row.begin(),row.end());
    }
    return result;
}

inline mosaic::Plan iconPlan(std::span<const mosaic::Pixel> framebuffer, int width, int height) {
    auto icon = cropVisible(framebuffer,width,height,4);
    if (icon.pixels.empty()) return {};

    // The framebuffer stores premultiplied RGB. The shared area filter expects straight RGBA.
    for (auto& pixel : icon.pixels) {
        if (pixel.a == 0 || pixel.a == 255) continue;
        auto straight = [alpha=pixel.a](int value) {
            return static_cast<uint8_t>(std::min(255,(value*255+alpha/2)/alpha));
        };
        pixel = {straight(pixel.r),straight(pixel.g),straight(pixel.b),pixel.a};
    }
    auto sampled = mosaic::resized(icon,72);
    // Every partial opacity needs one GD group. Share it across all pixels at that opacity.
    constexpr int alphaSteps = 32;
    for (auto& pixel : sampled.pixels) {
        int step = (pixel.a*alphaSteps+127)/255;
        pixel.a = static_cast<uint8_t>((step*255+alphaSteps/2)/alphaSteps);
    }
    // Faint tips can disappear during sampling. Size the block to the actual placed tiles.
    return mosaic::sourcePlan(cropVisible(sampled.pixels,sampled.width,sampled.height,1),0);
}

inline float blockPixelSize(mosaic::Plan const& plan) {
    constexpr float block = 30.f;
    int longestSide = std::max(plan.canvasWidth,plan.canvasHeight);
    return longestSide > 0 ? block/longestSide : 0.f;
}
}
