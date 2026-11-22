#pragma once

#include <cstdint>
#include <iterator>
#include <map>
#include <span>

namespace ridges {
    struct Point { int x, y; };
    struct Profile {
        int width, height, base;
        std::span<Point const> crest;
    };

    // Texel coordinates in the full, untrimmed sprite. The low pit has transparent
    // space underneath it, so centering on its visible bounding box misaligns it.
    inline constexpr Point pit1[] = {{0,23},{5,14},{9,20},{17,0},{24,18},{28,13},{32,18},{36,15},{39,16},{44,5},{50,19},{54,11},{60,23}};
    inline constexpr Point pit2[] = {{0,23},{6,16},{11,19},{15,11},{19,20},{27,6},{34,19},{41,13},{47,20},{50,14},{54,20},{56,17},{60,23}};
    inline constexpr Point pit3[] = {{0,23},{4,14},{7,20},{13,12},{18,20},{22,14},{25,19},{32,4},{41,20},{45,16},{48,19},{51,14},{53,19},{57,14},{60,21}};
    inline constexpr Point fringe1[] = {{5,70},{14,45},{24,70},{44,32},{56,52},{73,0},{94,63},{101,45},{110,65},{131,34},{155,70},{174,12},{196,69},{214,32},{233,69},{243,52},{249,67}};
    inline constexpr Point fringe2[] = {{3,63},{11,37},{19,62},{36,22},{48,62},{53,64},{69,50},{84,64},{101,33},{116,64},{137,2},{153,59},{166,30},{178,62},{189,54},{198,64}};
    inline constexpr Point fringe3[] = {{6,46},{12,35},{18,45},{24,44},{40,1},{57,45},{67,31},{78,47},{87,36},{95,42},{107,11},{119,46},{128,26},{139,46}};
    inline constexpr Point fringe4[] = {{3,18},{12,0},{21,18},{24,18},{29,1},{34,16},{40,20},{46,14},{52,20},{55,20},{67,1},{79,19}};

    inline constexpr Profile original[] = {{61,53,38,pit1},{61,52,38,pit2},{61,52,38,pit3}};
    inline constexpr Profile low{61,53,27,pit1};
    inline constexpr Profile fringe[] = {{256,83,74,fringe1},{208,73,66,fringe2},
                                         {146,58,51,fringe3},{84,26,22,fringe4}};

    inline constexpr bool isPit(int id) {
        return id == 9 || id == 365 || id == 1715 || id == 1716;
    }

    // Adjacent selected cells share a native fringe. Keep breaks and isolated pits.
    class Runs {
        std::map<std::int64_t, std::int64_t> intervals;
    public:
        void add(std::int64_t cell) {
            auto right = intervals.upper_bound(cell);
            if (right != intervals.begin()) {
                auto left = std::prev(right);
                if (left->second >= cell) return;
                if (left->second == cell - 1) {
                    left->second = cell;
                    if (right != intervals.end() && right->first == cell + 1) {
                        left->second = right->second;
                        intervals.erase(right);
                    }
                    return;
                }
            }
            auto end = cell;
            if (right != intervals.end() && right->first == cell + 1) {
                end = right->second;
                intervals.erase(right);
            }
            intervals.emplace(cell, end);
        }

        // Divide long runs evenly so the last cell doesn't get a miniature tail.
        int spanStartingAt(std::int64_t cell) const {
            auto it = intervals.upper_bound(cell);
            if (it == intervals.begin()) return 0;
            auto [start, end] = *std::prev(it);
            if (cell > end) return 0;
            auto length = end - start + 1;
            auto chunks = (length + 5) / 6;
            auto offset = cell - start;
            auto chunk = offset * chunks / length;
            auto boundary = [&](auto i) { return (i * length + chunks - 1) / chunks; };
            return boundary(chunk) == offset ? static_cast<int>(boundary(chunk + 1) - offset) : 0;
        }
    };

    inline constexpr Profile const* forID(int id) {
        if (id >= 18 && id <= 21) return &fringe[id-18];
        if (id == 365 || id == 1716) return &low;
        if (id == 9 || id == 1715) return &original[0];
        return nullptr;
    }
}
