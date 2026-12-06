#pragma once
#include "../../winter-workshop/report.hpp"

namespace winter::workshop::grid_check {
inline Finding inspect(std::vector<Record> const& rows, int mode) {
    if (rows.empty())
        return {"No grid origin.", {}};
    double step = std::array{30., 15., 7.5}[mode];
    auto origin = std::pair{rows.front().x, rows.front().y};
    Finding f;
    double worst = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        double dx = std::remainder(rows[i].x - origin.first, step),
               dy = std::remainder(rows[i].y - origin.second, step);
        double offset = std::hypot(dx, dy);
        worst = std::max(worst, offset);
        if (offset > .10)
            f.matches.push_back(i);
    }
    f.summary = "Grid relative to (" + decimal(origin.first) + ", " + decimal(origin.second) +
                ")\nLargest offset: " + decimal(worst) + " units";
    return f;
}
inline constexpr Analyzer tool{"Grid Check", {"Full block", "Half block", "Quarter block"}, inspect};
} // namespace winter::workshop::grid_check
