#pragma once
#include <array>
#include <cmath>
#include <string_view>

namespace venadix::structures {
    // Rows run from the top down. Slashes are floor slopes; L and R are left- and right-supported ceiling slopes.
    struct Pattern {
        char const* name;
        std::array<std::string_view, 6> rows;

        constexpr int width() const { return static_cast<int>(rows[0].size()); }
        constexpr int height() const {
            int n = 0;
            for (auto row : rows) if (!row.empty()) ++n;
            return n;
        }
    };

    inline constexpr std::array patterns{
        Pattern{"Arch",       {"./###\\.", "/##.##\\", "##...##", "##...##"}},
        Pattern{"Stairway",   {".....#", "....##", "...###", "..####", ".#####", "######"}},
        Pattern{"Viaduct",    {"###########", "##L.R#L.R##", "##...#...##", "##...#...##"}},
        Pattern{"Tower",      {"#.#.#", "#####", ".#.#.", ".###.", ".#.#.", "#####"}},
        Pattern{"Ring",       {"./##\\.", "/#..#\\", "##..##", "##..##", "######"}},
        Pattern{"Islands",    {".......###", "...###..#.", "##..#.....", ".#........"}},
        Pattern{"Overhang",   {".######", ".###...", ".##....", ".#.....", "###...."}},
        Pattern{"Switchback", {"..#####", "......#", "#######", "#......", "#####.."}},
        Pattern{"Pyramid",    {".../\\...", "../##\\..", "./####\\.", "/######\\"}},
        Pattern{"Spike pit",  {"###...###", ".#.^.^.#.", ".#######."}},
        Pattern{"Twin peaks", {"./\\.../\\.", "/##\\./##\\", "#########"}},
        Pattern{"Underpass",  {"#########", "##L...R##", "#...^...#", "#########"}}
    };

    constexpr bool validPatterns() {
        for (auto const& p : patterns) {
            if (!p.width() || !p.height()) return false;
            bool end = false, occupied = false;
            for (auto row : p.rows) {
                if (row.empty()) { end = true; continue; }
                if (end || static_cast<int>(row.size()) != p.width()) return false;
                for (char c : row) {
                    if (std::string_view(".#/\\^LR").find(c) == std::string_view::npos) return false;
                    occupied |= c != '.';
                }
            }
            if (!occupied) return false;
        }
        return true;
    }
    static_assert(validPatterns());

    struct Tile { int x, y, id; bool flipX, flipY; };
    template <class F>
    bool forEachTile(Pattern const& pattern, F emit) {
        for (int r = 0; r < pattern.height(); ++r) {
            for (int x = 0; x < pattern.width(); ++x) {
                char c = pattern.rows[r][x];
                if (c == '.') continue;
                int id = c == '#' ? 1 : c == '^' ? 8 : 371;
                if (!emit(Tile{x, pattern.height() - r - 1, id, c == '\\' || c == 'L', c == 'L' || c == 'R'})) return false;
            }
        }
        return true;
    }

    // Use native editor world coordinates. Every tile center is at 15 + 30*n.
    inline float firstCenter(float viewCenter, int cells) {
        return 30.f * std::round((viewCenter - 15.f * cells) / 30.f) + 15.f;
    }
}
