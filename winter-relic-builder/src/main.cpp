#include "../../winter-worlds/editor.hpp"
using namespace geode::prelude;
using namespace winter::world;

class $modify(WinterRelicBuilderPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;
        registerTool(this,Tool::Relics,menu_selector(WinterRelicBuilderPause::list),menu_selector(WinterRelicBuilderPause::open));
        return true;
    }
    void list(CCObject*) { Toolbox::open(getChildByID(registryID)); }
    void open(CCObject*) { WorldEditor::open(m_editorLayer,Tool::Relics); }
};
