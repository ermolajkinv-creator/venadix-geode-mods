#pragma once
#include "../../winter-workshop/report.hpp"

namespace winter::workshop::density_map {
inline Finding inspect(std::vector<Record> const& rows, int mode) {
    using Cell = std::pair<int, int>;
    double size = 30 * std::array{4, 8, 16}[mode];
    auto cell = [&](Record const& r) {
        return Cell{int(std::floor(r.x / size)), int(std::floor(r.y / size))};
    };
    std::map<Cell, unsigned> cells;
    for (auto const& r : rows)
        ++cells[cell(r)];
    if (cells.empty())
        return {"No occupied cells.", {}};
    auto peak =
        std::max_element(cells.begin(), cells.end(), [](auto a, auto b) { return a.second < b.second; });
    Finding f{"Peak cell (" + std::to_string(peak->first.first) + ", " + std::to_string(peak->first.second) +
                  ")" + "\nOccupied cells: " + std::to_string(cells.size()),
              {}};
    for (size_t i = 0; i < rows.size(); ++i)
        if (cell(rows[i]) == peak->first)
            f.matches.push_back(i);
    return f;
}
inline constexpr Analyzer tool{"Density Map", {"4 blocks", "8 blocks", "16 blocks"}, inspect};
} // namespace winter::workshop::density_map
