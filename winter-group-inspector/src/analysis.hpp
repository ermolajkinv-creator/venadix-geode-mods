#pragma once
#include "../../winter-workshop/report.hpp"

namespace winter::workshop::group_inspector {
inline Finding inspect(std::vector<Record> const& rows, int mode) {
    std::map<int, unsigned> counts;
    for (auto const& r : rows)
        for (auto g : r.groups)
            ++counts[g];
    auto groups = ranked(counts);
    if (size_t(mode) >= groups.size())
        return {"No group at that rank.", {}};
    auto [id, count] = groups[mode];
    Finding f{"Group " + std::to_string(id) + " has " + std::to_string(count) +
                  " members.\nGroups in scope: " + std::to_string(groups.size()),
              {}};
    for (size_t i = 0; i < rows.size(); ++i)
        if (std::find(rows[i].groups.begin(), rows[i].groups.end(), id) != rows[i].groups.end())
            f.matches.push_back(i);
    return f;
}
inline constexpr Analyzer tool{
    "Group Inspector", {"Top group", "Second group", "Third group"}, inspect, true};
} // namespace winter::workshop::group_inspector
