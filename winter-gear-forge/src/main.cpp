#include "../../winter-workshop/brush-popup.hpp"
#include "design.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterGearForgePause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 7, "Gear Forge", menu_selector(WinterGearForgePause::list),
            menu_selector(WinterGearForgePause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { BrushPopup::open(m_editorLayer, "Gear Forge", gear_forge::paint); }
};
