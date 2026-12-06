#include "../../winter-worlds/editor.hpp"
using namespace geode::prelude;
using namespace winter::world;

class $modify(WinterCavePainterPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;
        registerTool(this,Tool::Caverns,menu_selector(WinterCavePainterPause::list),menu_selector(WinterCavePainterPause::open));
        return true;
    }
    void list(CCObject*) { Toolbox::open(getChildByID(registryID)); }
    void open(CCObject*) { WorldEditor::open(m_editorLayer,Tool::Caverns); }
};
