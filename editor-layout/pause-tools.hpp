#pragma once
#include <Geode/Geode.hpp>

#include <Geode/ui/Popup.hpp>
namespace winter::pause_tools {
using namespace geode::prelude;
inline void add(EditorPauseLayer* pause, char const* title, char const* id, SEL_MenuHandler action) {
    auto menu=typeinfo_cast<CCMenu*>(pause->getChildByID("top-menu"));
    if (!menu) {
        constexpr char fallback[]="winter/editor-pause-tools";
        menu=typeinfo_cast<CCMenu*>(pause->getChildByID(fallback));
        if (!menu) {
            menu=CCMenu::create();
            auto win=CCDirector::get()->getWinSize();
            menu->setID(fallback);
            menu->setPosition({win.width*.5f,win.height-20});
            menu->setContentSize({154,32});
            menu->setLayout(RowLayout::create()->setGap(5));
            pause->addChild(menu,5);
        }
    }
    auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create(title,.49f),pause,action);
    item->setID(id);
    menu->addChild(item);
    menu->updateLayout();
}
inline CCMenuItemSpriteExtra* button(Popup* popup,CCMenu* menu,char const* title,int tag,
                                      float x,float y,SEL_MenuHandler callback) {
    auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create(title,.5f),popup,callback);
    item->setTag(tag);
    item->setPosition({x,y});
    menu->addChild(item);
    return item;
}
}
