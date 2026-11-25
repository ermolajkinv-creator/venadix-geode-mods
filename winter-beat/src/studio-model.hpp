#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace winterbeat::studio {
struct Point {
    float x = 0, y = 0;
    Point operator+(Point p) const { return {x + p.x, y + p.y}; }
    Point operator-(Point p) const { return {x - p.x, y - p.y}; }
    Point operator*(float s) const { return {x * s, y * s}; }
};
inline float dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
inline float length(Point v) { return std::hypot(v.x, v.y); }
inline Point rotate(Point p, float clockwise) {
    float angle = clockwise * .01745329252f, c = std::cos(angle), s = std::sin(angle);
    return {p.x * c + p.y * s, p.y * c - p.x * s};
}
struct Frame {
    float time;
    Point offset;
    float angle;
};
inline Frame pose(std::vector<Frame> const& frames, float t) {
    if (t <= 0)
        return frames.front();
    auto next = std::upper_bound(frames.begin(), frames.end(), t,
                                 [](float time, Frame const& f) { return time < f.time; });
    if (next == frames.end())
        return frames.back();
    auto a = std::prev(next);
    float u = (t - a->time) / (next->time - a->time);
    return {t, a->offset + (next->offset - a->offset) * u, a->angle + (next->angle - a->angle) * u};
}
struct Stamp {
    Point pos;
    float angle, scale;
};
inline std::vector<Stamp> stamps(std::vector<Point> const& path, float spacing, float size, float scatter,
                                 size_t limit) {
    std::vector<Stamp> result;
    if (path.empty() || !(spacing > 0) || !limit)
        return result;
    auto append = [&](Point pos) {
        unsigned n = static_cast<unsigned>(result.size()) + 1;
        n ^= n >> 16;
        n *= 0x7feb352du;
        n ^= n >> 15;
        n *= 0x846ca68bu;
        n ^= n >> 16;
        float random = float(n & 65535) / 32767.5f - 1;
        result.push_back({pos, random * scatter, size});
    };
    append(path.front());
    float remaining = spacing;
    for (size_t i = 1; i < path.size(); ++i) {
        Point step = path[i] - path[i - 1];
        float segment = length(step);
        if (segment < .0001f)
            continue;
        float d = remaining;
        while (d <= segment && result.size() < limit) {
            append(path[i - 1] + step * (d / segment));
            d += spacing;
        }
        if (result.size() == limit)
            break;
        remaining = d - segment;
    }
    return result;
}
struct Edge {
    Point a, b;
    float power;
};
inline std::vector<Edge> lighting(std::vector<Point> const& polygon, Point lamp, float radius) {
    std::vector<Edge> result;
    if (radius <= 0 || polygon.size() < 3)
        return result;
    float area = 0;
    for (size_t i = 0; i < polygon.size(); ++i) {
        auto a = polygon[i], b = polygon[(i + 1) % polygon.size()];
        area += a.x * b.y - a.y * b.x;
    }
    for (size_t i = 0; i < polygon.size(); ++i) {
        auto a = polygon[i], b = polygon[(i + 1) % polygon.size()], ab = b - a;
        float len = length(ab);
        if (len < .01f)
            continue;
        auto unit = ab * (1 / len);
        auto normal = Point{unit.y, -unit.x} * (area < 0 ? -1.f : 1.f);
        auto foot = a + unit * std::clamp(dot(lamp - a, unit), 0.f, len), v = lamp - foot;
        float distance = length(v);
        if (distance >= radius || distance < .001f)
            continue;
        float power = dot(v, normal) / distance * (1 - distance / radius);
        if (power > .015f)
            result.push_back({a, b, power});
    }
    return result;
}
inline float wavePhase(Point p, Point from, Point to, bool outward) {
    auto d = to - from;
    float square = dot(d, d);
    if (square < .001f)
        return 0;
    float t = std::clamp(dot(p - from, d) / square, 0.f, 1.f);
    return outward ? std::abs(2 * t - 1) : t;
}
} // namespace winterbeat::studio
