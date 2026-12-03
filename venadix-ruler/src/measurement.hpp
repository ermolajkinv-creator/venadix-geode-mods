#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>

namespace ruler {
    struct Point { double x, y; };

    struct Bounds {
        double left, bottom, right, top;

        double width() const { return right - left; }
        double height() const { return top - bottom; }
        Point center() const { return {left + width() * .5, bottom + height() * .5}; }
    };

    struct Selection {
        static constexpr std::size_t previewLimit = 96;
        std::array<Bounds, previewLimit> preview{};
        std::size_t count = 0;
        Bounds extent{};

        bool include(Bounds rect) {
            if (!std::isfinite(rect.left) || !std::isfinite(rect.right) ||
                !std::isfinite(rect.bottom) || !std::isfinite(rect.top) ||
                rect.left > rect.right || rect.bottom > rect.top) return false;

            if (count == 0) extent = rect;
            else {
                extent.left = std::min(extent.left, rect.left);
                extent.right = std::max(extent.right, rect.right);
                extent.bottom = std::min(extent.bottom, rect.bottom);
                extent.top = std::max(extent.top, rect.top);
            }
            if (count < preview.size()) preview[count] = rect;
            ++count;
            return true;
        }
    };

    struct PairDistance {
        double centers, gapX, gapY, edgeGap;
        std::optional<double> angleDegrees;
    };

    inline PairDistance measurePair(Bounds a, Bounds b) {
        auto p = a.center(), q = b.center();
        double dx = q.x - p.x, dy = q.y - p.y;
        double gapX = std::max(0., std::max(a.left, b.left) - std::min(a.right, b.right));
        double gapY = std::max(0., std::max(a.bottom, b.bottom) - std::min(a.top, b.top));
        std::optional<double> angle;
        if (dx != 0. || dy != 0.) {
            // A line has the same inclination when the objects are selected in reverse.
            if (dx < 0. || (dx == 0. && dy < 0.)) { dx = -dx; dy = -dy; }
            double degrees = std::atan2(dy, dx) * 180. / std::numbers::pi_v<double>;
            angle = degrees < 0. ? degrees + 180. : std::abs(degrees);
        }
        return {std::hypot(dx, dy), gapX, gapY, std::hypot(gapX, gapY), angle};
    }

    inline double displayLength(double length, bool blocks) {
        return blocks ? length / 30. : length;
    }
}
