#include "../../editor-layout/route-popup.hpp"
#include "carry.hpp"
#include "lift.hpp"
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;
namespace winterlift {
class LiftPopup final : public wintertools::RouteEditor {
    void insert() override {
        auto ed = editor.lock();
        venadix::selection_edit::EditBatch batch(ed.data());
        if (auto error = batch.prepare(picked.data()); !error.empty()) {
            message(error);
            return;
        }
        auto object = static_cast<GameObject*>(picked->firstObject());
        auto box = object->getObjectRect();
        float width = box.size.width;
        float top = box.getMaxY();
        float x = box.getMidX();
        if (width <= 0 || box.size.height <= 0) {
            auto size = object->getScaledContentSize();
            width = std::max(30.f, std::abs(size.width));
            top = object->getPositionY() + std::abs(size.height) * .5f;
            x = object->getPositionX();
        }
        int group = batch.groupFor(picked.data());
        if (!group) {
            message("No free group for this object.");
            return;
        }
        std::vector<int> legs;
        if (route.steps.size() > 1) {
            for (size_t i = 0; i < route.steps.size(); ++i) {
                int id = batch.freeGroup();
                if (!id) {
                    message("No free group for all lift keys.");
                    return;
                }
                legs.push_back(id);
            }
        }
        auto lift = generate(x + batch.fileShift.x, top + batch.fileShift.y, width, route.steps,
                             !ed->m_levelSettings->m_platformerMode, batch.layer, group, legs);
        if (!lift.count) {
            message("Move at least one key by one level unit.");
            return;
        }
        complete(batch.commit(lift.records, lift.count), "Player lift added");
    }

  public:
    static void open(LevelEditorLayer* ed, GameObject* selected) {
        auto p = new LiftPopup;
        if (!p->initRoute(ed, selected, false, 0, liftSpeed())) {
            delete p;
            return;
        }
        p->autorelease();
        p->show();
    }
};
} // namespace winterlift
class $modify(WinterLiftEditor, EditorUI) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorUI::init(ed))
            return false;
        wintertools::addButton(this, "venadix.winter-move-player/lift-menu", "Lift",
                               menu_selector(WinterLiftEditor::openLift));
        return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        if (auto n = getChildByID("lift-menu"_spr))
            n->setVisible(show);
    }
    void openLift(CCObject*) {
        auto o = wintertools::single(this);
        if (!o ||
            (o->m_objectType != GameObjectType::Solid && o->m_objectType != GameObjectType::Decoration &&
             o->m_objectType != GameObjectType::Slope)) {
            Notification::create("Select one block, slope or decoration.", NotificationIcon::Info)->show();
            return;
        }
        winterlift::LiftPopup::open(m_editorLayer, o);
    }
};
