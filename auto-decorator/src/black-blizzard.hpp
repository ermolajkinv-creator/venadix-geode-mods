#pragma once

#include "styles.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace styles::blizzard {
    struct Glint {
        int col, row, turns;
    };

    // Three consecutive patches of sprite 504 on channel 7 from Black Blizzard 2.
    // The source is spaced 10 units across and 20 up. Rotations are clockwise.
    inline constexpr std::array west{
        Glint{0,0,3}, Glint{4,0,2}, Glint{6,0,3}, Glint{0,2,0},
        Glint{4,2,1}, Glint{6,2,0}, Glint{3,3,3}, Glint{7,3,2}
    };
    inline constexpr std::array middle{
        Glint{2,0,2}, Glint{4,0,3}, Glint{2,2,1}, Glint{4,2,0},
        Glint{1,3,3}, Glint{5,3,2}, Glint{7,3,3}
    };
    inline constexpr std::array east{
        Glint{0,0,2}, Glint{2,0,3}, Glint{6,0,2}, Glint{0,2,1},
        Glint{2,2,0}, Glint{6,2,1}, Glint{3,3,2}, Glint{5,3,3}
    };
    inline constexpr std::array<std::span<Glint const>,3> patches{west, middle, east};

    constexpr int patchIndex(std::int64_t col, std::int64_t row) {
        auto value = (col % 3 + 2 * (row % 3)) % 3;
        return static_cast<int>(value < 0 ? value + 3 : value);
    }

    template<class Canvas, class Corner>
    void draw(Canvas& c, Theme const& t, int patch, Corner corner) {
        c.box(0, 0, 1, 1, t.face, 0);
        // Opposing facets and a dark edge wash echo the level's 694/503 panels.
        float seam = .32f + .12f * patch;
        c.poly({{0,0},{1,0},{1,.14f},{0,seam}}, t.frame, 1);
        c.poly({{0,seam},{1,.14f},{.71f,.55f}}, t.secondary, 1);
        c.wash(0, 0, 1, .20f, t.face, 2);
        for (auto g : patches[patch]) {
            float x = .06f + .88f * (g.col + .5f) / 8;
            float y = (g.row + .5f) / 4;
            corner(x, y, .21f, g.turns * 90.f, t.glow, 3);
        }
    }
}
