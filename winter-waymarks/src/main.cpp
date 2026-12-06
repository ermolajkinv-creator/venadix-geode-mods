#include "../../winter-worlds/editor.hpp"
using namespace geode::prelude;
using namespace winter::world;

class $modify(WinterWaymarksPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;
        registerTool(this,Tool::Waymarks,menu_selector(WinterWaymarksPause::list),menu_selector(WinterWaymarksPause::open));
        return true;
    }
    void list(CCObject*) { Toolbox::open(getChildByID(registryID)); }
    void open(CCObject*) { WorldEditor::open(m_editorLayer,Tool::Waymarks); }
};
