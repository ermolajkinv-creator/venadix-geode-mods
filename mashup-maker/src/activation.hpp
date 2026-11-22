#pragma once

#include <set>
#include <string>

namespace mashup {
using RowIds = std::set<std::string>;
enum class Activation { NoChange, Selected, SelectManually };

// Jukebox inserts the new local row synchronously during Add. Its unique ID
// stays the same if two mixes have the same title or the list is reordered.
template <class Rows, class Save, class Select>
Activation saveAndUse(bool isRenderedMix, Rows rows, Save save, Select select) {
    auto before = isRenderedMix ? rows() : RowIds{};
    if (!save() || !isRenderedMix) return Activation::NoChange;
    std::string added;
    for (auto const& id : rows()) {
        if (before.contains(id)) continue;
        if (!added.empty()) return Activation::SelectManually;
        added = id;
    }
    if (added.empty() || !select(added)) return Activation::SelectManually;
    return Activation::Selected;
}
}
