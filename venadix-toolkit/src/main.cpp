#include "../../editor-layout/editor-menu.hpp"
#include "structure-picker.hpp"
#include "editor-tools.hpp"
#include "move-preview.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/general.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    std::string elapsedText(int seconds) {
        return fmt::format("{}:{:02}", seconds / 60, seconds % 60);
    }

    // The clock belongs to this visit to a level and survives retries and practice checkpoints.
    class SessionClock final : public CCNode {
        PlayLayer* play = nullptr;
        Ref<CCLabelBMFont> hud;
        double elapsed = 0.;
        int lastSecond = -1, lastAttempt = -1;

    public:
        static SessionClock* get(PlayLayer* play) {
            return static_cast<SessionClock*>(play->getChildByID("session-clock"_spr));
        }

        static void attach(PlayLayer* layer) {
            auto* clock = new SessionClock;
            if (!clock->init()) { delete clock; return; }
            clock->autorelease();
            clock->play = layer;
            clock->setID("session-clock"_spr);
            layer->addChild(clock);
            if (layer->m_uiLayer && Mod::get()->getSettingValue<bool>("show-session-hud")) {
                auto* caption = CCLabelBMFont::create("", "bigFont.fnt");
                caption->setID("session-hud"_spr);
                auto win = CCDirector::get()->getWinSize();
                caption->setPosition({win.width / 2, win.height - 26.f});
                caption->setScale(.37f);
                caption->setOpacity(190);
                layer->m_uiLayer->addChild(caption, 5);
                clock->hud = caption;
            }
            clock->scheduleUpdate();
        }

        int seconds() const { return static_cast<int>(elapsed); }

        void update(float dt) override {
            if (!play->m_isPaused && !play->m_hasCompletedLevel && std::isfinite(dt) && dt > 0.f) {
                elapsed += dt;
            }
            if (!hud) return;
            int const second = seconds(), attempt = std::max(1, play->m_attempts);
            if (second == lastSecond && attempt == lastAttempt) return;
            lastSecond = second;
            lastAttempt = attempt;
            hud->setString(fmt::format("Attempt {}  |  {}", attempt, elapsedText(second)).c_str());
        }
    };

    // Stored on the editor instance, including for local levels without a published ID.
    class CameraBookmark final : public CCObject {
    public:
        CCPoint center;
        float zoom = 1.f;

        static CameraBookmark* get(LevelEditorLayer* editor) {
            return static_cast<CameraBookmark*>(editor->getUserObject("camera-bookmark"_spr));
        }

        static bool save(LevelEditorLayer* editor) {
            auto* layer = editor->m_objectLayer;
            float const scale = layer->getScale();
            if (!std::isfinite(scale) || scale <= 0.f) return false;
            auto win = CCDirector::get()->getWinSize();
            CCPoint const screenCenter{win.width * .5f, win.height * .5f};
            auto const center = (screenCenter - layer->getPosition()) / scale;
            if (!std::isfinite(center.x) || !std::isfinite(center.y)) return false;
            auto* mark = get(editor);
            if (!mark) {
                mark = new CameraBookmark;
                mark->autorelease();
                editor->setUserObject("camera-bookmark"_spr, mark);
            }
            mark->center = center;
            mark->zoom = scale;
            return true;
        }

        void restore(LevelEditorLayer* editor) const {
            auto* ui = editor->m_editorUI;
            auto* layer = editor->m_objectLayer;
            ui->updateZoom(zoom);
            auto win = CCDirector::get()->getWinSize();
            CCPoint const screenCenter{win.width * .5f, win.height * .5f};
            layer->setPosition(screenCenter - center * layer->getScale());
            ui->constrainGameLayerPosition();
            ui->updateSlider();
        }
    };

    class ToolkitPopup final : public Popup {
        Ref<LevelEditorLayer> m_editor;
        CCLabelBMFont* status = nullptr;
        CCMenuItemSpriteExtra* returnButton = nullptr;
        std::string name;
        int levelID = 0;

        CCLabelBMFont* caption(std::string const& value, float y, float scale, ccColor3B color) {
            auto* node = CCLabelBMFont::create(value.c_str(), "bigFont.fnt");
            node->setColor(color);
            node->setPosition({160.f, y});
            node->limitLabelWidth(286.f, scale, .12f);
            m_mainLayer->addChild(node, 2);
            return node;
        }

        CCMenuItemSpriteExtra* button(char const* text, char const* id, float x, float y, SEL_MenuHandler cb, int width = 128) {
            auto* sprite = ButtonSprite::create(text, width, 0, .54f, true);
            auto* item = CCMenuItemSpriteExtra::create(sprite, this, cb);
            item->setID(id);
            item->setScale(.85f);
            item->setPosition({x,y});
            m_buttonMenu->addChild(item);
            return item;
        }

        void enable(CCMenuItemSpriteExtra* item, bool on) {
            item->setEnabled(on);
            static_cast<ButtonSprite*>(item->getNormalImage())->setColor(on ? ccWHITE : ccc3(125,125,125));
        }

        void message(char const* text) {
            status->setString(text);
            status->limitLabelWidth(m_editor ? 172.f : 286.f, .36f, .20f);
        }

        bool setup(PlayLayer* play, LevelEditorLayer* editor) {
            m_editor = editor;
            auto* level = editor ? editor->m_level : (play ? play->m_level : nullptr);
            if (!level || (editor && (!editor->m_editorUI || !editor->m_objectLayer))) return false;
            float const height = editor ? 285.f : 176.f;
            if (!Popup::init(320.f, height, "GJ_square05.png")) return false;
            setTitle("Winter Toolkit", "goldFont.fnt", .75f, 20.f);
            name.assign(level->m_levelName.data(), level->m_levelName.size());
            levelID = level->m_levelID.value();
            caption(name.empty() ? "Untitled level" : name, height - 50.f, .58f, ccWHITE);
            caption(levelID > 0 ? fmt::format("ID {}", levelID) : "No level ID", height - 67.f, .37f, {132,213,223});
            std::string stats;
            if (editor) {
                auto* all = editor->getAllObjects();
                auto* selected = editor->m_editorUI->getSelectedObjects();
                stats = fmt::format("{} objects   |   {} selected", all ? all->count() : 0, selected ? selected->count() : 0);
                if (editor->m_currentLayer >= 0)
                    stats += fmt::format("   |   Layer {}{}", static_cast<int>(editor->m_currentLayer),
                        editor->isLayerLocked(editor->m_currentLayer) ? " (locked)" : "");
                else stats += "   |   All layers";
            } else {
                stats = fmt::format("Attempt {}", std::max(1, play->m_attempts));
                if (auto* clock = SessionClock::get(play)) stats += fmt::format("   |   Session {}", elapsedText(clock->seconds()));
            }
            caption(stats, height - 90.f, .46f, ccWHITE);
            auto* copyName = button("Copy name", "copy-name", 92, height - 121.f, menu_selector(ToolkitPopup::onName));
            auto* copyID = button("Copy ID", "copy-id", 228, height - 121.f, menu_selector(ToolkitPopup::onID));
            enable(copyName, !name.empty());
            enable(copyID, levelID > 0);
            status = caption("", 19.f, .36f, {203,218,226});
            if (editor) {
                status->setPosition({160.f, 13.f});
                button("Move Preview", "move-preview", 92, 37, menu_selector(ToolkitPopup::onPreview), 119);
                button("Structures", "structures", 228, 37, menu_selector(ToolkitPopup::onStructures), 119);
                button("Mark view", "mark-view", 92, 117, menu_selector(ToolkitPopup::onMark));
                returnButton = button("Go to mark", "go-to-mark", 228, 117, menu_selector(ToolkitPopup::onReturn));
                bool const marked = CameraBookmark::get(editor) != nullptr;
                enable(returnButton, marked);
                auto* fit = button("Fit view", "fit-selection", 59, 76, menu_selector(ToolkitPopup::onFit), 91);
                auto* next = button("Next same", "next-same", 160, 76, menu_selector(ToolkitPopup::onNext), 91);
                auto* all = button("All same", "select-same", 261, 76, menu_selector(ToolkitPopup::onAllSame), 91);
                auto* selected = editor->m_editorUI->getSelectedObjects();
                auto count = selected ? selected->count() : 0;
                enable(fit, count > 0);
                enable(next, count == 1);
                enable(all, count == 1);
                if (!count) message("Select objects to use the selection tools.");
                else if (count != 1) message("Select one object to find others like it.");
                else message(marked ? "Camera bookmark saved." : "Search matches by object ID.");
            }
            return true;
        }

        void onName(CCObject*) {
            if (!name.empty()) message(clipboard::write(name) ? "Level name copied." : "Clipboard unavailable.");
        }
        void onID(CCObject*) {
            if (levelID > 0) message(clipboard::write(std::to_string(levelID)) ? "Level ID copied." : "Clipboard unavailable.");
        }
        void onPreview(CCObject*) {
            auto editor = m_editor;
            onClose(nullptr);
            move_preview::Preview::open(editor);
        }
        void onStructures(CCObject*) {
            auto editor = m_editor;
            onClose(nullptr);
            venadix::structures::Picker::open(editor);
        }
        void onMark(CCObject*) {
            if (CameraBookmark::save(m_editor)) {
                enable(returnButton, true);
                message("Position and zoom saved.");
            } else message("Could not read the camera position.");
        }
        void onReturn(CCObject*) {
            if (auto* mark = CameraBookmark::get(m_editor)) {
                mark->restore(m_editor);
                onClose(nullptr);
            }
        }
        void onFit(CCObject*) {
            auto* editor = m_editor.data();
            if (editor_tools::frameSelection(editor, editor->m_editorUI->getSelectedObjects())) onClose(nullptr);
            else message("Select an object to frame.");
        }
        void selectMatches(bool all) {
            auto* editor = m_editor.data();
            auto* ui = editor->m_editorUI;
            auto* selection = ui->getSelectedObjects();
            if (!selection || selection->count() != 1) return message("Select one object first.");
            auto* source = static_cast<GameObject*>(selection->objectAtIndex(0));
            auto* matches = editor_tools::matchingObjects(editor, source, all);
            if (!matches->count() || (matches->count() == 1 && matches->objectAtIndex(0) == source)) {
                return message("No other matches on this layer.");
            }
            ui->changeSelectedObjects(matches, false);
            ui->updateButtons();
            if (!all) {
                ui->centerCameraOnObject(static_cast<GameObject*>(matches->objectAtIndex(0)));
                ui->updateSlider();
            }
            onClose(nullptr);
        }
        void onNext(CCObject*) { selectMatches(false); }
        void onAllSame(CCObject*) { selectMatches(true); }
    public:
        static void open(PlayLayer* play, LevelEditorLayer* editor) {
            auto* popup = new ToolkitPopup;
            if (popup->setup(play, editor)) { popup->autorelease(); popup->show(); }
            else delete popup;
        }
    };

    CCMenuItemSpriteExtra* toolkitButton(CCLayer* owner, SEL_MenuHandler cb) {
        auto* item = CCMenuItemSpriteExtra::create(ButtonSprite::create("Toolkit", .5f), owner, cb);
        item->setID("open-toolkit"_spr);
        item->setScale(.82f);
        return item;
    }
}

class $modify(ToolkitPlay, PlayLayer) {
    bool init(GJGameLevel* level, bool noObjects) {
        if (!PlayLayer::init(level, noObjects)) return false;
        if (!noObjects) SessionClock::attach(this);
        return true;
    }
};

class $modify(ToolkitPause, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto* item = toolkitButton(this, menu_selector(ToolkitPause::onToolkit));
        auto* bar = typeinfo_cast<CCMenu*>(getChildByIDRecursive("left-button-menu"));
        if (bar && bar->getLayout()) {
            bar->addChild(item);
            bar->updateLayout();
        } else {
            auto* menu = CCMenu::create();
            menu->setID("toolkit-menu"_spr);
            menu->setPosition({36.f, CCDirector::get()->getWinSize().height - 60.f});
            menu->addChild(item);
            addChild(menu, 13);
        }
    }
    void onToolkit(CCObject*) { ToolkitPopup::open(PlayLayer::get(), nullptr); }
};

class $modify(ToolkitEditor, EditorUI) {
    struct Fields {
        bool uiVisible = true;
    };

    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto* menu = CCMenu::create();
        menu->setID("editor-toolkit-menu"_spr);
        menu->addChild(toolkitButton(this, menu_selector(ToolkitEditor::onToolkit)));
        menu->setVisible(m_fields->uiVisible);
        venadix::editor_menu::add(this,menu);
        return true;
    }

    void showUI(bool show) {
        EditorUI::showUI(show);
        m_fields->uiVisible = show;
        if (auto* menu = getChildByID("editor-toolkit-menu"_spr)) menu->setVisible(show);
    }

    void onToolkit(CCObject*) {
        if (!m_isPaused && m_editorLayer && m_editorLayer->m_playbackMode == PlaybackMode::Not) {
            ToolkitPopup::open(nullptr, m_editorLayer);
        }
    }
};
