#pragma once
#include "../../winter-workshop/report.hpp"

namespace winter::workshop::layer_ledger {
inline Finding inspect(std::vector<Record> const& rows, int mode) {
    std::map<int, unsigned> counts;
    for (auto const& r : rows) {
        if (mode != 1)
            ++counts[r.layer];
        if (mode != 0 && r.secondary && (mode == 1 || r.secondary != r.layer))
            ++counts[r.secondary];
    }
    auto layers = ranked(counts);
    if (layers.empty())
        return {"No objects on a secondary editor layer.", {}};
    auto [id, count] = layers.front();
    Finding f{"Busiest editor layer: " + std::to_string(id) + " (" + std::to_string(count) + ")", {}};
    if (layers.size() > 1)
        f.summary +=
            "\nRunner-up: " + std::to_string(layers[1].first) + " (" + std::to_string(layers[1].second) + ")";
    for (size_t i = 0; i < rows.size(); ++i)
        if ((mode != 1 && rows[i].layer == id) ||
            (mode != 0 && rows[i].secondary != 0 && rows[i].secondary == id))
            f.matches.push_back(i);
    return f;
}
inline constexpr Analyzer tool{"Layer Ledger", {"Primary", "Secondary", "Either layer"}, inspect};
} // namespace winter::workshop::layer_ledger
