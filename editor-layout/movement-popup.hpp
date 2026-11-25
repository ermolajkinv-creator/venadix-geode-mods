#pragma once
#include "editor-menu.hpp"
#include "selection-edit.hpp"
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>

namespace wintertools {
using namespace geode::prelude;
class MovementPopup : public Popup {
  protected:
    WeakRef<LevelEditorLayer> editor;
    Ref<CCArray> picked = CCArray::create();
    CCLabelBMFont* status;
    CCLabelBMFont* label(char const* text, float x, float y, float scale) {
        auto l = CCLabelBMFont::create(text, "bigFont.fnt");
        l->setScale(scale);
        l->setPosition({x, y});
        m_mainLayer->addChild(l);
        return l;
    }
    ButtonSprite* button(char const* text, int width, float x, float y, SEL_MenuHandler action) {
        auto sprite = ButtonSprite::create(text, width, 0, .48f, true);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, action);
        item->setScale(.8f);
        item->setPosition({x, y});
        m_buttonMenu->addChild(item);
        return sprite;
    }
    TextInput* input(char const* title, char const* value, float x, float y) {
        auto field = TextInput::create(77, title);
        field->setScale(.8f);
        field->setFilter("-0123456789.");
        field->setMaxCharCount(8);
        field->setString(value);
        field->setPosition({x, y});
        m_mainLayer->addChild(field, 2);
        label(title, x, y + 21, .33f);
        return field;
    }
    void message(std::string const& text) {
        status->setString(text.c_str());
        status->limitLabelWidth(280, .37f, .23f);
    }
    void complete(std::string const& error, char const* success) {
        if (!error.empty()) {
            message(error);
            return;
        }
        Notification::create(success, NotificationIcon::Success)->show();
        onClose(nullptr);
    }
    static std::optional<double> number(TextInput* field) {
        auto text = field->getString();
        auto v = numFromString<double>(text);
        if (!v || !std::isfinite(v.unwrap()))
            return {};
        return v.unwrap();
    }
};
inline GameObject* single(EditorUI* ui) {
    auto ed = ui->m_editorLayer;
    auto picked = ui->getSelectedObjects();
    if (!ed || !ed->m_levelSettings || !ed->m_drawGridLayer || ed->m_playbackMode != PlaybackMode::Not ||
        ui->m_isPlayingMusic || ui->m_isPaused || !picked || picked->count() != 1)
        return nullptr;
    return static_cast<GameObject*>(picked->firstObject());
}
inline void addButton(EditorUI* ui, char const* id, char const* title, SEL_MenuHandler action) {
    auto menu = CCMenu::create();
    menu->setID(id);
    auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create(title, .46f), ui, action);
    item->setScale(.82f);
    menu->addChild(item);
    venadix::editor_menu::add(ui, menu);
}
} // namespace wintertools
