#pragma once
#include <Geode/Geode.hpp>

namespace venadix::selection_edit {
using namespace geode::prelude;

inline std::optional<CCPoint> fileOffset(GameObject* anchor, LevelEditorLayer* ed) {
    std::string text = anchor->getSaveString(ed);
    if (text.empty())
        return {};
    if (text.back() == ';')
        text.pop_back();
    auto fields = geode::utils::string::split(text, ",");
    CCPoint saved{};
    for (size_t i = 0; i + 1 < fields.size(); i += 2) {
        if (fields[i] != "2" && fields[i] != "3")
            continue;
        auto v = numFromString<float>(fields[i + 1]);
        if (!v || !std::isfinite(v.unwrap()))
            return {};
        (fields[i] == "2" ? saved.x : saved.y) = v.unwrap();
    }
    return saved - anchor->getPosition();
}

// Roll back a partial insertion before exposing a single Paste undo command.
template <class PrepareUndo>
std::string insertPaste(LevelEditorLayer* ed, std::string const& records, size_t count,
                        PrepareUndo prepareUndo) {
    if (!count)
        return "Nothing to place.";
    auto added = ed->createObjectsFromString(records, true, false);
    auto rollback = [&] {
        if (added)
            for (auto object : CCArrayExt<GameObject*>(added))
                ed->removeObject(object, true);
    };
    if (!added || added->count() != count) {
        rollback();
        return "Could not insert every object.";
    }
    auto undo = UndoObject::createWithArray(added, UndoCommand::Paste);
    if (!undo) {
        rollback();
        return "Could not create an Undo entry.";
    }
    auto error = prepareUndo(undo);
    if (!error.empty()) {
        rollback();
        return error;
    }
    ed->addToUndoList(undo, false);
    ed->m_editorUI->updateButtons();
    ed->m_editorUI->updateObjectInfoLabel();
    return {};
}

inline std::string insertPaste(LevelEditorLayer* ed, std::string const& records, size_t count) {
    return insertPaste(ed, records, count, [](UndoObject*) { return std::string{}; });
}
} // namespace venadix::selection_edit
