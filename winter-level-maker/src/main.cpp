#include "../../winter-worlds/editor.hpp"
#include "beat-playtest.hpp"
using namespace geode::prelude;
using namespace winter::world;

class $modify(WinterLevelMakerPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;
        registerTool(this,Tool::Route,menu_selector(WinterLevelMakerPause::list),menu_selector(WinterLevelMakerPause::open));
        return true;
    }
    void list(CCObject*) { Toolbox::open(getChildByID(registryID)); }
    void open(CCObject*) { WorldEditor::open(m_editorLayer,Tool::Route,winter::clicks::armPlaytest); }
};
