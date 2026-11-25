#include "../../editor-layout/movement-popup.hpp"
#include "lift.hpp"
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;
namespace winterlift {
class LiftPopup final : public wintertools::MovementPopup {
    TextInput *height, *duration;
    ButtonSprite* direction;
    bool up = true;
    void flip(CCObject*) {
        up = !up;
        direction->setString(up ? "Up" : "Down");
    }
    void apply(CCObject*) {
        auto h = number(height), t = number(duration);
        if (!h || *h < .04 || *h > 100) {
            message("Height must be 0.04 to 100 blocks.");
            return;
        }
        if (!t || *t < .1 || *t > 60) {
            message("Use 0.1 to 60 seconds.");
            return;
        }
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
        auto lift = generate(x + batch.fileShift.x, top + batch.fileShift.y, width, up ? *h : -*h, *t,
                             !ed->m_levelSettings->m_platformerMode, batch.layer, group);
        if (lift.empty()) {
            message("Could not read this object's bounds.");
            return;
        }
        complete(batch.commit(lift, 2), "Player lift added");
    }

  public:
    static void open(LevelEditorLayer* ed, GameObject* selected) {
        auto p = new LiftPopup;
        if (!p->init(290, 164, "GJ_square05.png")) {
            delete p;
            return;
        }
        p->autorelease();
        p->editor = ed;
        p->picked->addObject(selected);
        p->setTitle("WinterMovePlayer");
        p->height = p->input("Height (blocks)", "3", 92, 95);
        p->duration = p->input("Seconds", "1.5", 198, 95);
        p->direction = p->button("Up", 75, 145, 63, menu_selector(LiftPopup::flip));
        p->status = p->label("Step onto the top to start the lift.", 145, 39, .35f);
        p->button("Apply", 95, 145, 17, menu_selector(LiftPopup::apply));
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
