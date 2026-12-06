#include "../../winter-workshop/report-popup.hpp"
#include "analysis.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterDensityMapPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 10, "Density Map", menu_selector(WinterDensityMapPause::list),
            menu_selector(WinterDensityMapPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { winter::workshop::ReportPopup::open(m_editorLayer, density_map::tool); }
};
