#pragma once
#include "pulse.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <locale>
#include <sstream>
#include <unordered_set>

namespace winterbeat {
using namespace geode::prelude;
inline bool inGroup(GameObject* obj, int group) {
    for (int i = 0; i < obj->m_groupCount; ++i)
        if (obj->getGroupID(i) == group)
            return true;
    return false;
}
struct Membership {
    int group;
    Ref<CCArray> targets;
    void change(LevelEditorLayer* ed, bool add) const {
        std::unordered_set<GameObject*> live;
        for (auto o : CCArrayExt<GameObject*>(ed->getAllObjects()))
            live.insert(o);
        for (auto o : CCArrayExt<GameObject*>(targets.data())) {
            if (!live.contains(o) || inGroup(o, group) == add)
                continue;
            if (add)
                ed->addObjectToGroup(o, group);
            else {
                o->removeFromGroup(group);
                ed->removeFromGroup(o, group);
            }
        }
    }
};
// The native undo stack may move an entry or make a new one for redo.
class BeatJournal final : public CCObject {
    struct Entry {
        WeakRef<UndoObject> command;
        std::shared_ptr<Membership> edit;
    };
    std::vector<Entry> entries;

public:
    static BeatJournal* get(LevelEditorLayer* ed, bool create = false) {
        constexpr char key[] = "venadix.winter-beat/group-history";
        auto journal = static_cast<BeatJournal*>(ed->getUserObject(key));
        if (!journal && create) {
            journal = new BeatJournal;
            ed->setUserObject(key, journal);
            journal->release();
        }
        return journal;
    }
    void attach(UndoObject* command, std::shared_ptr<Membership> edit) {
        std::erase_if(entries, [](auto& entry) { return !entry.command.lock(); });
        entries.push_back({command, std::move(edit)});
    }
    std::shared_ptr<Membership> take(UndoObject* command) {
        for (auto it = entries.begin(); it != entries.end();) {
            auto live = it->command.lock();
            if (live && live.data() == command) {
                auto edit = std::move(it->edit);
                entries.erase(it);
                return edit;
            }
            if (!live)
                it = entries.erase(it);
            else
                ++it;
        }
        return {};
    }
};
class $modify(BeatHistory, LevelEditorLayer) {
    void step(bool undo) {
        auto src = undo ? m_undoObjects : m_redoObjects, dest = undo ? m_redoObjects : m_undoObjects;
        Ref<UndoObject> top = src ? static_cast<UndoObject*>(src->lastObject()) : nullptr;
        auto journal = BeatJournal::get(this);
        auto edit = journal && top ? journal->take(top.data()) : nullptr;
        Ref<UndoObject> previous = dest ? static_cast<UndoObject*>(dest->lastObject()) : nullptr;
        if (undo)
            LevelEditorLayer::undoLastAction();
        else
            LevelEditorLayer::redoLastAction();
        if (!edit)
            return;
        auto next = dest ? static_cast<UndoObject*>(dest->lastObject()) : nullptr;
        if (next && next != previous.data()) {
            edit->change(this, !undo);
            journal->attach(next, std::move(edit));
        } else
            journal->attach(top.data(), std::move(edit));
    }
    void undoLastAction() { step(true); }
    void redoLastAction() { step(false); }
};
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

inline std::string insert(LevelEditorLayer* ed, CCArray* targets, Take const& take, ccColor3B color,
                          double offset) {
    if (!ed || ed != LevelEditorLayer::get() || ed->m_playbackMode != PlaybackMode::Not || take.taps.empty())
        return "Stop playback and record at least one beat.";
    auto world = ed->getAllObjects();
    if (!world || !targets || !targets->count())
        return "Select the decorations again.";
    auto layer = std::max<short>(0, ed->m_currentLayer);
    if (ed->isLayerLocked(layer))
        return "Unlock the current layer first.";
    std::unordered_set<GameObject*> selected, live;
    for (auto o : CCArrayExt<GameObject*>(world))
        live.insert(o);
    for (auto o : CCArrayExt<GameObject*>(targets)) {
        if (!live.contains(o) || ed->isLayerLocked(o->m_editorLayer) ||
            (o->m_editorLayer2 && ed->isLayerLocked(o->m_editorLayer2)))
            return "The selection changed or is on a locked layer.";
        selected.insert(o);
    }
    auto first = static_cast<GameObject*>(targets->firstObject());
    auto delta = fileOffset(first, ed);
    if (!delta)
        return "Could not locate the selection in the level.";
    // Reuse a group only when its membership exactly matches this selection.
    int group = 0;
    for (int i = 0; i < first->m_groupCount && !group; ++i) {
        int candidate = first->getGroupID(i);
        if (candidate > 0 && std::all_of(live.begin(), live.end(),
                                         [&](auto* o) { return inGroup(o, candidate) == selected.contains(o); }))
            group = candidate;
    }
    bool fresh = !group;
    if (fresh) {
        if (std::any_of(selected.begin(), selected.end(), [](auto* o) { return o->m_groupCount >= 10; }))
            return "A decoration already uses all 10 groups.";
        group = ed->getNextFreeGroupID({});
        if (group <= 0 || group > 9999)
            return "No free group for this selection.";
    }
    std::ostringstream records;
    records.imbue(std::locale::classic());
    auto grid = ed->m_drawGridLayer;
    grid->sortSpeedObjects();
    for (auto ms : take.taps) {
        int channel = 0;
        auto p = LevelTools::posForTime(float(levelTime(ms, offset)), grid->m_speedObjects,
                                        int(ed->m_levelSettings->m_startSpeed), false, channel);
        if (!std::isfinite(p.x) || !std::isfinite(p.y))
            return "Could not map this beat onto the level.";
        // In a horizontal section a separate row keeps the trigger off the artwork.
        // A rotated/reversed timeline keeps both coordinates returned by GD.
        if (!channel && !ed->m_levelSettings->m_rotateGameplay)
            p.y = first->getPositionY() + 60.f;
        p = p + *delta;
        writePulse(records, p.x, p.y, layer, color.r, color.g, color.b, group, channel);
    }
    auto added = ed->createObjectsFromString(records.str(), true, false);
    auto rollback = [&] {
        if (added)
            for (auto o : CCArrayExt<GameObject*>(added))
                ed->removeObject(o, true);
    };
    if (!added || added->count() != take.taps.size()) {
        rollback();
        return "Could not insert all Pulse triggers.";
    }
    auto undo = UndoObject::createWithArray(added, UndoCommand::Paste);
    if (!undo) {
        rollback();
        return "Could not start an Undo entry.";
    }
    if (fresh) {
        auto data = std::make_shared<Membership>(Membership{group, targets});
        for (auto o : selected)
            ed->addObjectToGroup(o, group);
        for (auto o : selected)
            if (!inGroup(o, group)) {
                data->change(ed, false);
                rollback();
                return "Could not group all selected decorations.";
            }
        BeatJournal::get(ed, true)->attach(undo, std::move(data));
    }
    ed->addToUndoList(undo, false);
    ed->m_editorUI->updateButtons();
    ed->m_editorUI->updateObjectInfoLabel();
    return {};
}
} // namespace winterbeat
