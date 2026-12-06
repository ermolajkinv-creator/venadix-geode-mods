#pragma once
#include "../../winter-workshop/report.hpp"

namespace winter::workshop::gap_finder {
inline Finding inspect(std::vector<Record> const& rows, int mode) {
    std::vector<size_t> order;
    for (size_t i = 0; i < rows.size(); ++i)
        if (mode == 0 || rows[i].trigger == (mode == 2))
            order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return rows[a].x < rows[b].x; });
    double gap = 0;
    std::vector<size_t> pair;
    for (size_t i = 1; i < order.size(); ++i) {
        double distance = rows[order[i]].x - rows[order[i - 1]].x;
        if (distance > gap) {
            gap = distance;
            pair = {order[i - 1], order[i]};
        }
    }
    if (pair.empty())
        return {"Need two different X positions.", {}};
    return {"Largest centre-to-centre gap: " + decimal(gap / 30) + " blocks\nFrom X " +
                decimal(rows[pair[0]].x) + " to " + decimal(rows[pair[1]].x),
            pair};
}
inline constexpr Analyzer tool{"Gap Finder", {"All objects", "Non-triggers", "Triggers"}, inspect};
} // namespace winter::workshop::gap_finder
