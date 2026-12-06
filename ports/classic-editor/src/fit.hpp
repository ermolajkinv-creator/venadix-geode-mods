#pragma once
#include <algorithm>
#include <cmath>

namespace classic_editor {
struct Span {
    float min, max;
    float length() const { return max - min; }
    bool valid() const { return std::isfinite(min) && std::isfinite(max) && max > min; }
};

// Called again after scaling so the delta is always computed from live bounds.
inline float shrink(Span x, Span y, Span safeX, Span safeY) {
    if (!x.valid() || !y.valid() || !safeX.valid() || !safeY.valid()) return 1.f;
    return std::min({1.f, safeX.length() / x.length(), safeY.length() / y.length()});
}
inline float shift(Span occupied, Span safe) {
    if (!occupied.valid() || !safe.valid()) return 0.f;
    return std::max(0.f, safe.min - occupied.min) - std::max(0.f, occupied.max - safe.max);
}

struct Slot { float x, y, width, height; };
inline Slot slot(unsigned index, unsigned extraCount, float width, float height) {
    float row = height / 3.f;
    if (index < 3) return {width * .34f, row * (2.5f - index), width * .65f, row};
    unsigned rows = std::max(3u, extraCount);
    float h = height / rows;
    return {width * .84f, height - (index - 3 + .5f) * h, width * .31f, h};
}
}
