#include "../../winter-workshop/report-popup.hpp"
#include "analysis.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterOverlapFinderPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 15, "Overlap Finder", menu_selector(WinterOverlapFinderPause::list),
            menu_selector(WinterOverlapFinderPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { winter::workshop::ReportPopup::open(m_editorLayer, overlap_finder::tool); }
};
