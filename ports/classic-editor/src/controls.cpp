#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/binding/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Notification.hpp>

using namespace geode::prelude;

namespace {
using Button = CCMenuItemSpriteExtra* EditorUI::*;
struct Command { char const* title; Button button; };
constexpr Command commands[] = {
    {"Copy", &EditorUI::m_copyBtn}, {"Paste", &EditorUI::m_pasteBtn},
    {"Edit Object", &EditorUI::m_editObjectBtn}, {"Edit Group", &EditorUI::m_editGroupBtn},
    {"Undo", &EditorUI::m_undoBtn}, {"Redo", &EditorUI::m_redoBtn}
};

class ClassicTools final : public Popup {
    WeakRef<EditorPauseLayer> pauseLayer;

    void run(CCObject* sender) {
        auto pause = pauseLayer.lock();
        if (!pause || !pause->m_editorLayer) return;
        auto ui = pause->m_editorLayer->m_editorUI;
        auto index = static_cast<CCNode*>(sender)->getTag();
        if (!ui || index < 0 || size_t(index) > std::size(commands)) return;
        bool reset = size_t(index) == std::size(commands);
        auto button = reset ? nullptr : ui->*commands[index].button;
        if (!reset && (!button || !button->isEnabled())) {
            Notification::create("Action unavailable for this selection", NotificationIcon::Info)->show();
            return;
        }

        // A resume hook can rebuild buttons. Resolve the real command again afterwards.
        WeakRef<EditorUI> editor(ui);
        onClose(nullptr);
        pause->onResume(nullptr);
        auto live = editor.lock();
        if (!live || !live->m_editorLayer || live->m_editorLayer != LevelEditorLayer::get()) return;
        if (reset) {
            if (auto objects = live->m_editorLayer->m_objectLayer) {
                objects->setPosition({0, 0});
                live->updateZoom(1.f);
            }
        } else if (auto target = live.data()->*commands[index].button; target && target->isEnabled()) {
            target->activate();
        }
    }

    void addCommand(char const* title, int tag, CCPoint pos, bool enabled) {
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create(title, .65f), this,
                                                  menu_selector(ClassicTools::run));
        item->setTag(tag);
        item->setPosition(pos);
        item->setEnabled(enabled);
        if (!enabled) item->setOpacity(100);
        m_buttonMenu->addChild(item);
    }
public:
    static void open(EditorPauseLayer* pause) {
        if (!pause || !pause->m_editorLayer || !pause->m_editorLayer->m_editorUI) return;
        auto p = new ClassicTools;
        if (!p->init(276, 188)) { delete p; return; }
        p->autorelease();
        p->pauseLayer = pause;
        p->setTitle("Editor controls");
        auto ui = pause->m_editorLayer->m_editorUI;
        for (size_t i = 0; i < std::size(commands); ++i) {
            auto target = ui->*commands[i].button;
            p->addCommand(commands[i].title, i, {79.f + 116.f * (i % 2), 139.f - 34.f * (i / 2)},
                          target && target->isEnabled());
        }
        p->addCommand("Reset Scroll", std::size(commands), {138, 29}, true);
        p->show();
    }
};
}

class $modify(WinterClassicPause, EditorPauseLayer) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorPauseLayer::init(layer)) return false;
        // A narrow viewport can leave top-menu with zero usable width.
        auto menu = typeinfo_cast<CCMenu*>(getChildByID("settings-menu"));
        if (!menu) menu = typeinfo_cast<CCMenu*>(getChildByID("top-menu"));
        if (!menu) return true;
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create("Controls", .5f), this,
                                                 menu_selector(WinterClassicPause::openControls));
        item->setID("controls-shortcut"_spr);
        menu->addChild(item);
        menu->updateLayout();
        return true;
    }
    void openControls(CCObject*) { ClassicTools::open(this); }
};
