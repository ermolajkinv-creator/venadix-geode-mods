#include "../../winter-worlds/editor.hpp"
using namespace geode::prelude;
using namespace winter::world;

class $modify(WinterWorldWeatherPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;
        registerTool(this,Tool::Weather,menu_selector(WinterWorldWeatherPause::list),menu_selector(WinterWorldWeatherPause::open));
        return true;
    }
    void list(CCObject*) { Toolbox::open(getChildByID(registryID)); }
    void open(CCObject*) { WorldEditor::open(m_editorLayer,Tool::Weather); }
};
