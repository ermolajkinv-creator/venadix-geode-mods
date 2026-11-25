#pragma once
#include "pulse.hpp"
#include "../../editor-layout/selection-edit.hpp"

namespace winterbeat {
using namespace geode::prelude;
using venadix::selection_edit::EditBatch;

inline std::string insert(LevelEditorLayer* ed, CCArray* targets, Take const& take, ccColor3B color,
                          double offset) {
    EditBatch batch(ed);
    if (auto error = batch.prepare(targets); !error.empty())
        return error;
    int group = batch.groupFor(targets);
    if (!group)
        return "No free group or an object already uses 10 groups.";
    std::ostringstream records;
    records.imbue(std::locale::classic());
    auto row = static_cast<GameObject*>(targets->firstObject())->getPositionY() + 60.f;
    for (auto ms : take.taps) {
        int channel = 0;
        auto p = batch.timed(float(levelTime(ms, offset)), row, channel);
        if (!p)
            return "Could not map a beat to the level.";
        writePulse(records, p->x, p->y, batch.layer, color.r, color.g, color.b, group, channel);
    }
    return batch.commit(records.str(), take.taps.size());
}
} // namespace winterbeat
