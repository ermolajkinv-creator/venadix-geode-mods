#include "../../winter-worlds/editor.hpp"
using namespace geode::prelude;
using namespace winter::world;

class $modify(WinterSkylinePause, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;
        registerTool(this,Tool::Skyline,menu_selector(WinterSkylinePause::list),menu_selector(WinterSkylinePause::open));
        return true;
    }
    void list(CCObject*) { Toolbox::open(getChildByID(registryID)); }
    void open(CCObject*) { WorldEditor::open(m_editorLayer,Tool::Skyline); }
};
