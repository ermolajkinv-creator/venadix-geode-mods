#pragma once
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace winterrainbow {
struct RGB {
    uint8_t r, g, b;
    bool operator==(RGB const &) const = default;
};
struct Point {
    float x, y;
};
enum class Axis { Across, Up };
struct Palette {
    bool rainbow = true;
    RGB start{67, 213, 255}, end{205, 93, 255};
    bool reverse = false;
    RGB at(float t) const {
        if (reverse) t = 1.f - t;
        t = std::clamp(t, 0.f, 1.f);
        RGB a = start, b = end;
        if (rainbow) {
            constexpr std::array<RGB, 7> stops{{{255, 51, 82},
                                                {255, 151, 40},
                                                {255, 232, 60},
                                                {59, 225, 94},
                                                {48, 215, 247},
                                                {64, 97, 255},
                                                {183, 71, 253}}};
            float pos = t * (stops.size() - 1);
            size_t i = std::min<size_t>(size_t(pos), stops.size() - 2);
            a = stops[i];
            b = stops[i + 1];
            t = pos - i;
        }
        auto mix = [t](int x, int y) { return uint8_t(std::lround(x + (y - x) * t)); };
        return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
    }
};

struct Band {
    float phase;
    std::vector<size_t> members;
};
// Tint is uniform on one GD object. Bin nearby centres so a detailed selection
// needs at most 49 native tints, including both palette endpoints.
inline std::vector<Band> split(std::vector<Point> const &points, Axis axis) {
    if (points.empty())
        return {};
    auto coord = [axis](Point p) { return axis == Axis::Across ? p.x : p.y; };
    float lo = coord(points.front()), hi = lo;
    for (auto p : points) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y))
            return {};
        lo = std::min(lo, coord(p));
        hi = std::max(hi, coord(p));
    }
    std::map<int, Band> occupied;
    constexpr int intervals = 48;
    for (size_t i = 0; i < points.size(); ++i) {
        float t = hi > lo ? (coord(points[i]) - lo) / (hi - lo) : 0.f;
        int k = int(std::lround(t * intervals));
        auto &band = occupied[k];
        band.phase = float(k) / intervals;
        band.members.push_back(i);
    }
    std::vector<Band> result;
    for (auto &[key, band] : occupied)
        result.push_back(std::move(band));
    return result;
}

// Only the first 999 IDs are ordinary level colour channels.
struct Channels {
    std::bitset<1000> used;
    void reserve(int id) {
        if (id > 0 && id < 1000)
            used.set(id);
    }
    int next() {
        for (int id = 999; id > 0; --id)
            if (!used.test(id)) {
                used.set(id);
                return id;
            }
        return 0;
    }
};
} // namespace winterrainbow
