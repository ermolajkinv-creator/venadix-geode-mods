#include "../../editor-layout/route-popup.hpp"
#include "path.hpp"
#include "player.hpp"
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;
namespace winterdash {
class RoutePopup final : public wintertools::RouteEditor {
    void insert() override {
        auto mode = route.keyframes ? Mode::Keyframes : Mode::Moves;
        auto ed = editor.lock();
        venadix::selection_edit::EditBatch batch(ed.data());
        if (auto error = batch.prepare(picked.data()); !error.empty()) {
            message(error);
            return;
        }
        auto orb = static_cast<GameObject*>(picked->firstObject());
        auto pos = orb->getPosition() + batch.fileShift;
        bool fresh = orb->m_groupCount < 10;
        int target = fresh ? batch.freeGroup() : batch.groupFor(picked.data());
        int start = batch.freeGroup(), launch = batch.freeGroup();
        if (!target || !start || !launch) {
            message("No free group for this orb.");
            return;
        }
        if (fresh)
            batch.changes->assignments.push_back({target, picked.data()});
        std::vector<int> timers;
        if (mode == Mode::Moves) {
            for (size_t i = 0; i < route.steps.size(); ++i) {
                auto id = batch.freeGroup();
                if (!id) {
                    message("No free group for all steps.");
                    return;
                }
                timers.push_back(id);
            }
        }
        int animation = std::max(1, ed->m_keyframeGroup);
        if (mode == Mode::Keyframes && ed->m_keyframeGroups)
            while (ed->m_keyframeGroups->objectForKey(animation))
                ++animation;
        auto path = generate({pos.x, pos.y}, route.steps, mode, batch.layer, target, start, animation, timers,
                             launch, route.travelSeconds);
        auto error = batch.commit(path.records, path.count);
        if (error.empty() && mode == Mode::Keyframes)
            ed->m_keyframeGroup = std::max(ed->m_keyframeGroup, animation + 1);
        complete(error, "Hold the dash orb to ride the path");
    }

  public:
    static void open(LevelEditorLayer* ed, GameObject* orb) {
        auto p = new RoutePopup;
        if (!p->initRoute(ed, orb, true)) {
            delete p;
            return;
        }
        p->autorelease();
        p->show();
    }
};
} // namespace winterdash
class $modify(WinterDashEditor, EditorUI) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorUI::init(ed))
            return false;
        wintertools::addButton(this, "venadix.winter-dash-orb/dash-menu", "Dash Orb",
                               menu_selector(WinterDashEditor::openPath));
        return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        if (auto n = getChildByID("dash-menu"_spr))
            n->setVisible(show);
    }
    void openPath(CCObject*) {
        auto o = wintertools::single(this);
        if (!o || (o->m_objectType != GameObjectType::DashRing &&
                   o->m_objectType != GameObjectType::GravityDashRing)) {
            Notification::create("Select one green or pink dash orb.", NotificationIcon::Info)->show();
            return;
        }
        winterdash::RoutePopup::open(m_editorLayer, o);
    }
};
