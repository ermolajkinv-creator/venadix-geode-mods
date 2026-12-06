#include "../../winter-workshop/report-popup.hpp"
#include "analysis.hpp"
using namespace geode::prelude;
using namespace winter::workshop;

class $modify(WinterRotationMeterPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed))
            return false;
        add(this, 16, "Rotation Meter", menu_selector(WinterRotationMeterPause::list),
            menu_selector(WinterRotationMeterPause::open));
        return true;
    }
    void list(CCObject*) { Menu::open(getChildByID(registryKey)); }
    void open(CCObject*) { winter::workshop::ReportPopup::open(m_editorLayer, rotation_meter::tool); }
};
