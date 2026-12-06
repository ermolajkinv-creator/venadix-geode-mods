#include "../../winter-workshop/brush-popup.hpp"
#include "design.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterPineGrovePause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 1, "Pine Grove", menu_selector(WinterPineGrovePause::list),
            menu_selector(WinterPineGrovePause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { BrushPopup::open(m_editorLayer, "Pine Grove", pine_grove::paint); }
};
