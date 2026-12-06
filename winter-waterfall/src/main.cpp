#include "../../winter-workshop/brush-popup.hpp"
#include "design.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterWaterfallPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 4, "Waterfall", menu_selector(WinterWaterfallPause::list),
            menu_selector(WinterWaterfallPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { BrushPopup::open(m_editorLayer, "Waterfall", waterfall::paint); }
};
