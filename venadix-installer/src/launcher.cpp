#include "panel.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <algorithm>

using namespace geode::prelude;
namespace {
class Launcher final : public CCLayer {
    CircleButtonSprite* badge=nullptr;
    CCSize viewport{};
    CCPoint fraction{}, down{}, original{};
    bool dragging=false;
    int finger=-1;

    void place(CCPoint p) {
        auto bound=[](float v,float limit) {
            float margin=std::min(17.f,limit*.5f);
            return std::clamp(v,margin,limit-margin);
        };
        badge->setPosition({bound(p.x,viewport.width),bound(p.y,viewport.height)});
    }
    void update(float) override {
        auto size=CCDirector::get()->getWinSize();
        if (size.width==viewport.width && size.height==viewport.height) return;
        viewport=size;
        place({fraction.x*size.width,fraction.y*size.height});
    }
    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this,-10000,true);
    }
    bool ccTouchBegan(CCTouch* touch,CCEvent*) override {
        auto* scene=CCDirector::get()->getRunningScene();
        if (finger!=-1 || !scene || typeinfo_cast<CCTransitionScene*>(scene)) return false;
        auto p=touch->getLocation();
        if (p.getDistance(badge->getPosition())>17.f) return false;
        original=badge->getPosition(); down=p; dragging=false; finger=touch->getID();
        badge->setOpacity(245);
        return true;
    }
    void ccTouchMoved(CCTouch* touch,CCEvent*) override {
        if (finger!=touch->getID()) return;
        auto p=touch->getLocation();
        dragging |= p.getDistance(down)>5.f;
        if (dragging) place(original+p-down);
    }
    void ccTouchEnded(CCTouch* touch,CCEvent* event) override {
        if (finger!=touch->getID()) return;
        ccTouchMoved(touch,event);
        finger=-1; badge->setOpacity(175);
        if (!dragging) {
            auto scene=WeakRef<CCScene>(CCDirector::get()->getRunningScene());
            queueInMainThread([scene] {
                auto current=scene.lock();
                if (current && current.data()==CCDirector::get()->getRunningScene()) openVenadixPanel();
            });
            return;
        }
        if (viewport.width>0 && viewport.height>0) {
            fraction=CCPoint{badge->getPositionX()/viewport.width,badge->getPositionY()/viewport.height};
            Mod::get()->setSavedValue("launcher-x",fraction.x);
            Mod::get()->setSavedValue("launcher-y",fraction.y);
        }
    }
    void ccTouchCancelled(CCTouch* touch,CCEvent*) override {
        if (finger!=touch->getID()) return;
        finger=-1; badge->setOpacity(175); place(original);
    }
    bool init() override {
        if (!CCLayer::init()) return false;
        setAnchorPoint({0,0}); setPosition({0,0});
        badge=CircleButtonSprite::create(CCLabelBMFont::create("V","bigFont.fnt"),
            CircleBaseColor::DarkAqua,CircleBaseSize::MediumAlt);
        if (!badge) return false;
        badge->setScale(28.f/badge->getContentWidth());
        badge->setCascadeOpacityEnabled(true);
        badge->setOpacity(175);
        addChild(badge);
        fraction=CCPoint{Mod::get()->getSavedValue<float>("launcher-x",.91f),Mod::get()->getSavedValue<float>("launcher-y",.19f)};
        update(0); scheduleUpdate(); setTouchEnabled(true);
        setID("floating-v"_spr);
        return true;
    }
public:
    static void install() {
        auto* overlay=OverlayManager::get();
        if (overlay->getChildByID("floating-v"_spr)) return;
        auto* launcher=new Launcher;
        if (launcher->init()) { overlay->addChild(launcher,100); launcher->release(); }
        else delete launcher;
    }
};
}
class $modify(VenadixLauncherMenu,MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        Launcher::install();
        return true;
    }
};
