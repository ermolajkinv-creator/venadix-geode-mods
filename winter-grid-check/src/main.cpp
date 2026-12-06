#include "../../winter-workshop/report-popup.hpp"
#include "analysis.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterGridCheckPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 14, "Grid Check", menu_selector(WinterGridCheckPause::list),
            menu_selector(WinterGridCheckPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { winter::workshop::ReportPopup::open(m_editorLayer, grid_check::tool); }
};
