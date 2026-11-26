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
                             launch, route.travelSeconds, normalPace);
        auto error = batch.commit(path.records, path.count);
        if (error.empty() && mode == Mode::Keyframes)
            ed->m_keyframeGroup = std::max(ed->m_keyframeGroup, animation + 1);
        complete(error, "Hold the dash orb to ride the path");
    }

    // Estimate the entry speed for the editor. Gameplay uses the player's active speed portal and the ring multiplier.
    static double previewPace(LevelEditorLayer* ed, GameObject* orb) {
        if (!Mod::get()->getSettingValue<bool>("normal-dash-speed"))
            return 0;
        auto settings = ed->m_levelSettings;
        float speed = LevelTools::valueForSpeedMod(settings ? static_cast<int>(settings->m_startSpeed) : 0);
        auto ring = typeinfo_cast<DashRingObject*>(orb);
        if (ring && settings && !settings->m_platformerMode && ed->m_drawGridLayer) {
            auto timeAt = [&](CCPoint position) {
                return ed->m_drawGridLayer->timeForPos(position, ring->m_ordValue, ring->m_channelValue, false,
                                                       true, true, orb->m_uniqueID);
            };
            auto position = orb->getPosition();
            float interval = timeAt(position + CCPoint{3, 0}) - timeAt(position);
            if (interval > 0 && std::isfinite(interval)) {
                float local = 3.f / interval;
                if (local >= 245 && local <= 585)
                    speed = local;
            }
        }
        if (ring && std::isfinite(ring->m_dashSpeed) && ring->m_dashSpeed > 0)
            speed *= ring->m_dashSpeed;
        return speed / 30.;
    }

  public:
    static void open(LevelEditorLayer* ed, GameObject* orb) {
        auto p = new RoutePopup;
        if (!p->initRoute(ed, orb, true, previewPace(ed, orb))) {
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
