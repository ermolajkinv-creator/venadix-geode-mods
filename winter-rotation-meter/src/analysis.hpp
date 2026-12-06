#pragma once
#include "../../winter-workshop/report.hpp"

namespace winter::workshop::rotation_meter {
inline Finding inspect(std::vector<Record> const& rows, int mode) {
    double step = std::array{90., 45., 15.}[mode];
    Finding f;
    double worst = 0;
    for (size_t i = 0; i < rows.size(); ++i) {
        double delta = std::abs(std::remainder(rows[i].angle, step));
        worst = std::max(worst, delta);
        if (delta > 1.)
            f.matches.push_back(i);
    }
    f.summary = "Largest angular offset: " + decimal(worst) + " degrees\nSelects offsets over 1 degree.";
    return f;
}
inline constexpr Analyzer tool{"Rotation Meter", {"90 degrees", "45 degrees", "15 degrees"}, inspect};
} // namespace winter::workshop::rotation_meter
