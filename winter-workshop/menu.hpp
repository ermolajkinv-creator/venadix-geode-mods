#pragma once
#include "../editor-layout/pause-tools.hpp"
#include <Geode/modify/EditorPauseLayer.hpp>
#include <algorithm>
#include <vector>

namespace winter::workshop {
using namespace geode::prelude;
inline constexpr char registryKey[] = "winter/workshop-registry";

class Menu final : public Popup {
    Ref<CCNode> registry;
    std::vector<CCMenuItem*> actions;
    CCMenu* grid = nullptr;
    CCLabelBMFont* pageLabel = nullptr;
    CCMenuItemSpriteExtra *back = nullptr, *next = nullptr;
    int page = 0;
    static constexpr int pageSize = 8;

    void render() {
        grid->removeAllChildrenWithCleanup(true);
        int start = page * pageSize;
        for (int i = start; i < std::min(start + pageSize, int(actions.size())); ++i) {
            int slot = i - start;
            auto sprite = ButtonSprite::create(std::string(actions[i]->getID()).c_str(), 126, 0, .52f, true);
            auto btn = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(Menu::choose));
            btn->setTag(i);
            btn->setPosition({85.f + 149 * (slot % 2), 162.f - 32 * (slot / 2)});
            grid->addChild(btn);
        }
        pageLabel->setString(
            fmt::format("{} / {}", page + 1, (actions.size() + pageSize - 1) / pageSize).c_str());
        back->setVisible(page > 0);
        next->setVisible(start + pageSize < int(actions.size()));
    }
    void turn(CCObject* sender) {
        page += static_cast<CCNode*>(sender)->getTag();
        render();
    }
    void choose(CCObject* sender) {
        Ref<CCMenuItem> action = actions.at(static_cast<CCNode*>(sender)->getTag());
        onClose(nullptr);
        action->activate();
    }

  public:
    static void open(CCNode* list) {
        if (!list || !list->getChildrenCount())
            return;
        auto p = new Menu;
        if (!p->init(320, 216)) {
            delete p;
            return;
        }
        p->autorelease();
        p->registry = list;
        for (auto item : CCArrayExt<CCMenuItem*>(list->getChildren()))
            p->actions.push_back(item);
        std::sort(p->actions.begin(), p->actions.end(),
                  [](auto a, auto b) { return a->getTag() < b->getTag(); });
        p->setTitle("Winter Workshop");
        p->grid = CCMenu::create();
        p->grid->setAnchorPoint({0, 0});
        p->grid->setContentSize(p->m_size);
        p->grid->setPosition({0, 0});
        p->m_mainLayer->addChild(p->grid);
        p->back = pause_tools::button(p, p->m_buttonMenu, "Prev", -1, 85, 27, menu_selector(Menu::turn));
        p->next = pause_tools::button(p, p->m_buttonMenu, "Next", 1, 234, 27, menu_selector(Menu::turn));
        p->pageLabel = CCLabelBMFont::create("", "chatFont.fnt");
        p->pageLabel->setScale(.6f);
        p->pageLabel->setPosition({160, 27});
        p->m_mainLayer->addChild(p->pageLabel);
        p->render();
        p->show();
    }
};

// The pause layer owns one shared button. Each installed package provides its
// own native menu action; the chooser lists the actions currently registered.
inline void add(EditorPauseLayer* pause, int order, const char* title, SEL_MenuHandler list,
                SEL_MenuHandler open) {
    auto root = pause->getChildByID(registryKey);
    if (!root) {
        root = CCNode::create();
        root->setID(registryKey);
        root->setVisible(false);
        pause->addChild(root);
        pause_tools::add(pause, "Workshop", "winter/workshop", list);
    }
    auto action = CCMenuItem::create(pause, open);
    action->setID(title);
    action->setTag(order);
    root->addChild(action);
}
} // namespace winter::workshop
