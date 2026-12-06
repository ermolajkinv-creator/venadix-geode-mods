#include "../../winter-workshop/report-popup.hpp"
#include "analysis.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterGapFinderPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 11, "Gap Finder", menu_selector(WinterGapFinderPause::list),
            menu_selector(WinterGapFinderPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { winter::workshop::ReportPopup::open(m_editorLayer, gap_finder::tool); }
};
