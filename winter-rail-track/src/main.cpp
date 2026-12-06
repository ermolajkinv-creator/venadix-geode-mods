#include "../../winter-workshop/brush-popup.hpp"
#include "design.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterRailTrackPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 5, "Rail Track", menu_selector(WinterRailTrackPause::list),
            menu_selector(WinterRailTrackPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { BrushPopup::open(m_editorLayer, "Rail Track", rail_track::paint); }
};
