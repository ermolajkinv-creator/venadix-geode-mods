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
    void change(LevelEditorLayer* ed, bool add, std::unordered_set<GameObject*> const& live) const {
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
struct GroupChanges {
    std::vector<Membership> assignments;
    void change(LevelEditorLayer* ed, bool add) const {
        std::unordered_set<GameObject*> live;
        for (auto o : CCArrayExt<GameObject*>(ed->getAllObjects()))
            live.insert(o);
        for (auto const& item : assignments)
            item.change(ed, add, live);
    }
};
// The native undo stack may move an entry or make a new one for redo.
class BeatJournal final : public CCObject {
    struct Entry {
        WeakRef<UndoObject> command;
        std::shared_ptr<GroupChanges> edit;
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
    void attach(UndoObject* command, std::shared_ptr<GroupChanges> edit) {
        std::erase_if(entries, [](auto& entry) { return !entry.command.lock(); });
        entries.push_back({command, std::move(edit)});
    }
    std::shared_ptr<GroupChanges> take(UndoObject* command) {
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

// All generators preflight their complete selection before adding objects to the editor.
struct EditBatch {
    LevelEditorLayer* ed;
    CCPoint fileShift{};
    short layer = 0;
    std::unordered_set<GameObject*> live;
    std::unordered_set<int> reserved;
    std::shared_ptr<GroupChanges> changes = std::make_shared<GroupChanges>();
    explicit EditBatch(LevelEditorLayer* editor) : ed(editor) {}

    std::string prepare(CCArray* targets) {
        if (!ed || ed != LevelEditorLayer::get() || ed->m_playbackMode != PlaybackMode::Not || !targets ||
            !targets->count() || !ed->getAllObjects())
            return "Stop playback and select objects.";
        layer = std::max<short>(0, ed->m_currentLayer);
        if (ed->isLayerLocked(layer))
            return "Unlock the current layer.";
        for (auto o : CCArrayExt<GameObject*>(ed->getAllObjects()))
            live.insert(o);
        for (auto o : CCArrayExt<GameObject*>(targets))
            if (!live.contains(o) || ed->isLayerLocked(o->m_editorLayer) ||
                (o->m_editorLayer2 && ed->isLayerLocked(o->m_editorLayer2)))
                return "Selection changed or is locked.";
        auto shift = fileOffset(static_cast<GameObject*>(targets->firstObject()), ed);
        if (!shift)
            return "Could not locate the selection.";
        fileShift = *shift;
        ed->m_drawGridLayer->sortSpeedObjects();
        return {};
    }
    int freeGroup() {
        int id = ed->getNextFreeGroupID(reserved);
        if (id < 1 || id > 9999 || !reserved.insert(id).second)
            return 0;
        return id;
    }
    int groupFor(CCArray* targets) {
        std::unordered_set<GameObject*> selected;
        for (auto o : CCArrayExt<GameObject*>(targets))
            selected.insert(o);
        auto first = static_cast<GameObject*>(targets->firstObject());
        for (int i = 0; i < first->m_groupCount; ++i) {
            int id = first->getGroupID(i);
            if (id > 0 && std::all_of(live.begin(), live.end(),
                                      [&](auto o) { return inGroup(o, id) == selected.contains(o); }))
                return id;
        }
        for (auto o : selected)
            if (o->m_groupCount >= 10)
                return 0;
        int id = freeGroup();
        if (id)
            changes->assignments.push_back({id, targets});
        return id;
    }
    std::optional<CCPoint> timed(float t, float row, int& channel) const {
        auto point = LevelTools::posForTime(t, ed->m_drawGridLayer->m_speedObjects,
                                            int(ed->m_levelSettings->m_startSpeed), false, channel);
        if (!std::isfinite(point.x) || !std::isfinite(point.y))
            return {};
        if (!channel && !ed->m_levelSettings->m_rotateGameplay)
            point.y = row;
        return point + fileShift;
    }
    std::string commit(std::string const& records, size_t count) {
        if (!count)
            return "Nothing to place.";
        auto added = ed->createObjectsFromString(records, true, false);
        auto rollback = [&] {
            if (added)
                for (auto o : CCArrayExt<GameObject*>(added))
                    ed->removeObject(o, true);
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
        for (auto const& item : changes->assignments) {
            for (auto o : CCArrayExt<GameObject*>(item.targets.data())) {
                ed->addObjectToGroup(o, item.group);
                if (!inGroup(o, item.group)) {
                    changes->change(ed, false);
                    rollback();
                    return "Could not group all objects.";
                }
            }
        }
        if (!changes->assignments.empty())
            BeatJournal::get(ed, true)->attach(undo, changes);
        ed->addToUndoList(undo, false);
        ed->m_editorUI->updateButtons();
        ed->m_editorUI->updateObjectInfoLabel();
        return {};
    }
};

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
