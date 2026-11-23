#pragma once
#include <Geode/Geode.hpp>

namespace hud {
inline cocos2d::CCSprite* makeCheatIndicator() {
    auto* dot=cocos2d::CCSprite::create("cheat-indicator.png"_spr);
    if (dot) dot->getTexture()->setAntiAliasTexParameters();
    return dot;
}

inline void styleCheatIndicator(cocos2d::CCSprite* dot,float diameter,bool assisted) {
    dot->setScale(diameter/dot->getContentWidth());
    dot->setColor(assisted ? cocos2d::ccColor3B{255,56,66} : cocos2d::ccColor3B{38,255,31});
}
}
