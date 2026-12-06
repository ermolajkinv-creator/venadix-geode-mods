#include "../../winter-workshop/brush-popup.hpp"
#include "design.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterStarChartPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 3, "Star Chart", menu_selector(WinterStarChartPause::list),
            menu_selector(WinterStarChartPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { BrushPopup::open(m_editorLayer, "Star Chart", star_chart::paint); }
};
