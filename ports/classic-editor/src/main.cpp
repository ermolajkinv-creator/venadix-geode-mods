#include "fit.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/ui/Layout.hpp>
#include <Geode/utils/general.hpp>
#include <array>
#include <optional>

using namespace geode::prelude;
using classic_editor::Span;

namespace {
// Keep existing CCMenuItem objects, native callbacks and Tinker's ButtonSprite children.
class ClassicModes final : public Layout {
public:
    void apply(CCNode* menu) override {
        auto size = menu->getContentSize();
        if (size.width <= 4.f || size.height <= 6.f) return;
        std::array<CCNode*, 3> left{menu->getChildByID("build-button"),
                                    menu->getChildByID("edit-button"),
                                    menu->getChildByID("delete-button")};
        std::vector<CCNode*> right;
        for (auto item : CCArrayExt<CCNode*>(menu->getChildren())) {
            if (item->isVisible() && std::find(left.begin(), left.end(), item) == left.end())
                right.push_back(item);
        }
        auto place = [&](CCNode* node, unsigned i) {
            if (!node) return;
            auto cell = classic_editor::slot(i, right.size(), size.width, size.height);
            auto box = node->getContentSize();
            if (box.width <= 0.f || box.height <= 0.f) return;
            float scale = std::min({1.f, (cell.width - 1.f) / box.width, (cell.height - 1.f) / box.height});
            if (scale <= 0.f) return;
            node->setScale(scale);
            if (auto btn = typeinfo_cast<CCMenuItemSpriteExtra*>(node)) btn->m_baseScale = scale;
            auto offset = node->getAnchorPoint() - CCPoint{.5f, .5f};
            node->setPosition({cell.x + offset.x * box.width * scale, cell.y + offset.y * box.height * scale});
        };
        for (unsigned i = 0; i < left.size(); ++i) place(left[i], i);
        for (unsigned i = 0; i < right.size(); ++i) place(right[i], i + 3);
    }
    CCSize getSizeHint(CCNode* menu) const override { return menu->getContentSize(); }
};

struct Box { Span x, y; };
std::optional<Box> buttonBounds(CCNode* menu, CCNode* parent) {
    std::optional<Box> bounds;
    for (auto child : CCArrayExt<CCNode*>(menu->getChildren())) {
        auto item = typeinfo_cast<CCMenuItem*>(child);
        if (!item || !item->isVisible()) continue;
        if (item->isSelected()) return {}; // never move the touch target under a finger
        auto r = item->boundingBox();
        if (r.size.width <= 0.f || r.size.height <= 0.f) continue;
        for (float x : {r.getMinX(), r.getMaxX()}) for (float y : {r.getMinY(), r.getMaxY()}) {
            auto p = parent->convertToNodeSpace(menu->convertToWorldSpace({x, y}));
            if (!bounds) bounds = Box{{p.x, p.x}, {p.y, p.y}};
            bounds->x = {std::min(bounds->x.min, p.x), std::max(bounds->x.max, p.x)};
            bounds->y = {std::min(bounds->y.min, p.y), std::max(bounds->y.max, p.y)};
        }
    }
    return bounds;
}

void fitMenu(CCNode* menu, EditorUI* editor, Box safe) {
    if (!menu || !menu->isVisible()) return;
    auto bounds = buttonBounds(menu, editor);
    if (!bounds) return;
    float factor = classic_editor::shrink(bounds->x, bounds->y, safe.x, safe.y);
    if (factor < .999f) {
        menu->setScaleX(menu->getScaleX() * factor);
        menu->setScaleY(menu->getScaleY() * factor);
        bounds = buttonBounds(menu, editor);
        if (!bounds) return;
    }
    CCPoint delta{classic_editor::shift(bounds->x, safe.x), classic_editor::shift(bounds->y, safe.y)};
    if (std::abs(delta.x) > .25f || std::abs(delta.y) > .25f)
        menu->setPosition(menu->getPosition() + delta);
}
}

class $modify(WinterClassicEditor, EditorUI) {
    struct Fields {
        std::vector<WeakRef<CCNode>> panels;
    };
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;
        // Tabs, Node IDs and Tinker finish setting up their controls before the first tick.
        scheduleOnce(schedule_selector(WinterClassicEditor::setUpPanels), 0.f);
        return true;
    }

    void setUpPanels(float) {
        if (Mod::get()->getSettingValue<bool>("classic-modes")) {
            auto modes = getChildByID("toolbar-categories-menu");
            if (modes && m_buildModeBtn && m_editModeBtn && m_deleteModeBtn &&
                modes->getChildByID("build-button") == m_buildModeBtn &&
                modes->getChildByID("edit-button") == m_editModeBtn &&
                modes->getChildByID("delete-button") == m_deleteModeBtn) {
                auto layout = new ClassicModes;
                layout->autorelease();
                modes->setLayout(layout);
            }
        }
        if (!Mod::get()->getSettingValue<bool>("fit-menus")) return;
        for (auto id : {"editor-buttons-menu", "toolbar-categories-menu", "toolbar-toggles-menu",
                        "undo-menu", "playback-menu", "playtest-menu", "zoom-menu", "link-menu",
                        "layer-menu", "lock-layer-menu", "settings-menu"}) {
            if (auto menu = getChildByID(id)) m_fields->panels.emplace_back(menu);
        }
        fitPanels(0.f);
        schedule(schedule_selector(WinterClassicEditor::fitPanels), .25f);
    }

    void fitPanels(float) {
        if (!isVisible() || m_uiHidden || !m_editorLayer || m_editorLayer->m_playbackMode != PlaybackMode::Not) return;
        auto rect = geode::utils::getSafeAreaRect();
        auto size = CCDirector::get()->getWinSize();
        if (rect.size.width <= 0.f || rect.size.height <= 0.f) rect = {0, 0, size.width, size.height};
        auto lo = convertToNodeSpace(rect.origin);
        auto hi = convertToNodeSpace({rect.getMaxX(), rect.getMaxY()});
        Box safe{{lo.x + 1.f, hi.x - 1.f}, {lo.y + 1.f, hi.y - 1.f}};
        if (!safe.x.valid() || !safe.y.valid()) return;
        for (auto& weak : m_fields->panels) {
            if (auto menu = weak.lock(); menu && menu->getParent() == this) fitMenu(menu.data(), this, safe);
        }
    }

    void createMoveMenu() {
        if (!Mod::get()->getSettingValue<bool>("classic-move")) {
            EditorUI::createMoveMenu();
            return;
        }
        // Scope the preference to construction. Preserve the player's saved layout for other sessions.
        auto manager = GameManager::get();
        bool saved = manager->getGameVariable(GameVar::LegacyMoveMenu);
        if (!saved) manager->setGameVariable(GameVar::LegacyMoveMenu, true);
        m_legacyMoveMenu = true;
        EditorUI::createMoveMenu();
        if (!saved) manager->setGameVariable(GameVar::LegacyMoveMenu, false);
    }
};
