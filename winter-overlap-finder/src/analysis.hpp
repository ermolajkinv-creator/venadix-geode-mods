#pragma once
#include "../../winter-workshop/report.hpp"

namespace winter::workshop::overlap_finder {
inline Finding inspect(std::vector<Record> const& rows, int mode) {
    using Key = std::array<long long, 12>;
    std::map<Key, unsigned> seen;
    Finding f;
    unsigned stacks = 0;
    auto quant = [](double v) { return std::llround(v * 100); };
    for (size_t i = 0; i < rows.size(); ++i) {
        auto const& r = rows[i];
        Key key{quant(r.x), quant(r.y), r.layer, r.secondary};
        if (mode < 2)
            key[4] = r.id;
        if (mode == 0) {
            key[5] = (quant(std::fmod(r.angle, 360.)) + 36000) % 36000;
            key[6] = quant(r.sx);
            key[7] = quant(r.sy);
            key[8] = r.flipX;
            key[9] = r.flipY;
            key[10] = r.zLayer;
            key[11] = r.zOrder;
        }
        auto& n = seen[key];
        if (n == 1)
            ++stacks;
        if (n++)
            f.matches.push_back(i);
    }
    f.summary =
        std::to_string(stacks) + " stacks on matching editor layers.\nSelects extra objects in each stack.";
    return f;
}
inline constexpr Analyzer tool{"Overlap Finder", {"Same pose", "Same type", "Any type"}, inspect};
} // namespace winter::workshop::overlap_finder
