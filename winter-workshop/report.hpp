#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace winter::workshop {
struct Record {
    double x = 0, y = 0, angle = 0, sx = 1, sy = 1;
    int id = 1, layer = 0, secondary = 0, zLayer = 0, zOrder = 0;
    bool trigger = false, flipX = false, flipY = false;
    std::vector<int> groups;
};
struct Finding {
    std::string summary;
    std::vector<size_t> matches;
};
using Inspect = Finding (*)(std::vector<Record> const&, int);
struct Analyzer {
    char const* title;
    std::array<char const*, 3> modes;
    Inspect inspect;
    bool groups = false;
};
inline std::string decimal(double value) {
    std::ostringstream s;
    s << std::fixed << std::setprecision(1) << value;
    return s.str();
}
inline auto ranked(std::map<int, unsigned> const& counts) {
    std::vector<std::pair<int, unsigned>> rows(counts.begin(), counts.end());
    std::sort(rows.begin(), rows.end(),
              [](auto a, auto b) { return a.second == b.second ? a.first < b.first : a.second > b.second; });
    return rows;
}
} // namespace winter::workshop
