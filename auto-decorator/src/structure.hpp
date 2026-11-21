#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <map>
#include <vector>
#include <utility>
#include <tuple>

namespace structure {
    struct Cell {
        double x, y, side;
        int layer, secondLayer;
    };

    struct Neighbors {
        bool left, right, bottom, top;
        // Index by the signs of the horizontal and vertical offsets.
        std::array<bool, 4> insideCorners{};
        static constexpr int cornerIndex(int dx, int dy) {
            return (dx > 0 ? 1 : 0) + (dy > 0 ? 2 : 0);
        }
        bool connected() const { return left || right || bottom || top; }
    };

    class Selection {
        using Key = std::tuple<std::int64_t, std::int64_t, std::int64_t, int, int>;
        std::set<Key> cells;
        using Line = std::tuple<int, int, std::int64_t, int, int>;
        std::map<Line, std::vector<std::pair<double, double>>> slopeLegs;

        bool occupied(Cell cell, int dx, int dy) const {
            if (cells.contains(key(cell, dx, dy))) return true;
            double const line = dx ? cell.x + dx * cell.side / 2 : cell.y + dy * cell.side / 2;
            auto it = slopeLegs.find({dx, dy, std::llround(line * 100), cell.layer, cell.secondLayer});
            if (it == slopeLegs.end()) return false;
            double const mid = dx ? cell.y : cell.x;
            for (auto [lo, hi] : it->second) {
                if (lo <= mid - cell.side / 2 + 0.01 && hi >= mid + cell.side / 2 - 0.01) return true;
            }
            return false;
        }

        static Key key(Cell cell, int dx, int dy) {
            return {
                std::llround((cell.x + dx * cell.side) * 100),
                std::llround((cell.y + dy * cell.side) * 100),
                std::llround(cell.side * 100), cell.layer, cell.secondLayer
            };
        }

    public:
        void add(Cell cell) { cells.insert(key(cell, 0, 0)); }

        void addSlopeLeg(double x, double y, double length, double nx, double ny, int layer, int layer2) {
            int const dx = static_cast<int>(std::round(nx));
            int const dy = static_cast<int>(std::round(ny));
            if (std::abs(nx-dx) > 0.0001 || std::abs(ny-dy) > 0.0001) return;
            double const mid = dx ? y : x;
            slopeLegs[{dx, dy, std::llround((dx ? x : y) * 100), layer, layer2}].emplace_back(
                mid - length / 2, mid + length / 2);
        }

        Neighbors neighbors(Cell cell) const {
            Neighbors result{
                occupied(cell, -1, 0), occupied(cell, 1, 0),
                occupied(cell, 0, -1), occupied(cell, 0, 1)
            };
            for (int dx : {-1, 1}) for (int dy : {-1, 1}) {
                if (!(dx < 0 ? result.left : result.right) || !(dy < 0 ? result.bottom : result.top)) continue;
                result.insideCorners[Neighbors::cornerIndex(dx, dy)] =
                    cells.contains(key(cell, dx, 0)) && cells.contains(key(cell, 0, dy)) &&
                    !cells.contains(key(cell, dx, dy));
            }
            return result;
        }
    };

    struct Face {
        float x, y, width, height;
    };

    // Insets belong to exposed edges only. Faces on touching cells meet exactly.
    inline Face face(float width, float height, Neighbors n, float stroke) {
        float const left = n.left ? 0.f : stroke;
        float const right = n.right ? 0.f : stroke;
        float const bottom = n.bottom ? 0.f : stroke;
        float const top = n.top ? 0.f : stroke;
        return {(left - right) / 2.f, (bottom - top) / 2.f,
                width - left - right, height - bottom - top};
    }
}
