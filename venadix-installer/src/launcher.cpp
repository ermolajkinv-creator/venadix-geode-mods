#include "panel.hpp"
#include "suite.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/loader/Setting.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <algorithm>

using namespace geode::prelude;
namespace {
class TouchDots final : public CCLayer {
    void registerWithTouchDispatcher() override { CCTouchDispatcher::get()->addTargetedDelegate(this,-10001,false); }
    bool ccTouchBegan(CCTouch* touch,CCEvent*) override {
        if (!suite::options().flags[leveltools::touches]) return false;
        auto* dot=CCDrawNode::create();
        dot->drawDot({0,0},6,{.65f,.87f,1.f,.55f});
        dot->drawDot({0,0},2.5f,{1,1,1,.9f});
        int id=touch->getID();
        if (auto* stale=getChildByTag(id)) stale->removeFromParent();
        dot->setPosition(convertToNodeSpace(touch->getLocation()));
        addChild(dot,0,id);
        return true; // The dispatcher lets the same touch through to the game.
    }
    void ccTouchMoved(CCTouch* touch,CCEvent*) override {
        if (auto* dot=getChildByTag(touch->getID())) dot->setPosition(convertToNodeSpace(touch->getLocation()));
    }
    void ccTouchEnded(CCTouch* touch,CCEvent*) override {
        if (auto* dot=getChildByTag(touch->getID())) dot->removeFromParent();
    }
    void ccTouchCancelled(CCTouch* touch,CCEvent* event) override { ccTouchEnded(touch,event); }
    void visit() override {
        if (suite::options().flags[leveltools::touches]) CCLayer::visit();
    }
    void onExit() override { removeAllChildrenWithCleanup(true); CCLayer::onExit(); }
public:
    CREATE_FUNC(TouchDots);
    bool init() override { if (!CCLayer::init()) return false; setTouchEnabled(true); return true; }
};
class Launcher final : public CCLayer {
    CircleButtonSprite* badge=nullptr;
    CCSize viewport{};
    CCPoint fraction{}, down{}, original{};
    bool dragging=false;
    float radius=17, lastScale=0;
    CCPoint target{};
    int finger=-1;

    void place(CCPoint p) {
        auto bound=[this](float v,float limit) {
            float margin=std::min(radius,limit*.5f);
            return std::clamp(v,margin,limit-margin);
        };
        badge->setPosition({bound(p.x,viewport.width),bound(p.y,viewport.height)});
    }
    void update(float dt) override {
        auto& o=suite::options();
        using controls::Screen;
        auto screen=Screen::Menu;
        if (auto* p=PlayLayer::get(); p && p->isRunning()) {
            if (p->m_hasCompletedLevel || p->m_levelEndAnimationStarted) screen=Screen::Finish;
            else screen=p->m_isPaused ? Screen::Pause : Screen::Game;
        } else if (auto* ed=LevelEditorLayer::get(); ed && ed->isRunning()) screen=Screen::Editor;
        auto* scene=CCDirector::get()->getRunningScene();
        bool hubOpen=scene && scene->getChildByID("suite-hub"_spr);
        badge->setVisible(!hubOpen && controls::showLauncher(screen,o.flags[leveltools::hideV],o.flags[leveltools::inEditor],o.flags[leveltools::inLevel],o.flags[leveltools::inResults]));
        auto size=CCDirector::get()->getWinSize();
        if (size.width!=viewport.width || size.height!=viewport.height || lastScale!=o.buttonScale) {
            viewport=size; lastScale=o.buttonScale; radius=std::max(13.f,17.f*lastScale);
            badge->setScale(28.f*lastScale/badge->getContentWidth());
            place({fraction.x*size.width,fraction.y*size.height});
        }
        if (dragging && finger!=-1 && o.flags[leveltools::drag] && o.flags[leveltools::smooth])
            place(badge->getPosition()+(target-badge->getPosition())*(1.f-std::exp(-32.f*dt)));
    }
    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this,-10000,true);
    }
    bool ccTouchBegan(CCTouch* touch,CCEvent*) override {
        auto* scene=CCDirector::get()->getRunningScene();
        if (!badge->isVisible() || finger!=-1 || !scene || typeinfo_cast<CCTransitionScene*>(scene)) return false;
        auto p=touch->getLocation();
        if (p.getDistance(badge->getPosition())>radius) return false;
        original=badge->getPosition(); down=p; dragging=false; finger=touch->getID();
        badge->setOpacity(245);
        return true;
    }
    void ccTouchMoved(CCTouch* touch,CCEvent*) override {
        if (finger!=touch->getID()) return;
        auto p=touch->getLocation();
        dragging |= p.getDistance(down)>5.f;
        if (dragging && suite::options().flags[leveltools::drag]) {
            target=original+p-down;
            if (!suite::options().flags[leveltools::smooth]) place(target);
        }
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
        if (!suite::options().flags[leveltools::drag]) return;
        place(target);
        if (viewport.width>0 && viewport.height>0) {
            fraction=CCPoint{badge->getPositionX()/viewport.width,badge->getPositionY()/viewport.height};
            if (!suite::options().flags[leveltools::remember]) return;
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
        if (!suite::options().flags[leveltools::remember]) fraction=CCPoint{.91f,.19f};
        update(0); scheduleUpdate(); setTouchEnabled(true);
        setID("floating-v"_spr);
        return true;
    }
public:
    static void install() {
        auto* overlay=OverlayManager::get();
        if (overlay->getChildByID("floating-v"_spr)) return;
        auto* launcher=new Launcher;
        if (launcher->init()) { overlay->addChild(launcher,100); launcher->release(); overlay->addChild(TouchDots::create(),99); }
        else delete launcher;
    }
};
}
class $modify(VenadixLauncherMenu,MenuLayer) {
    struct Fields { CCMenu* recovery=nullptr; CCParticleSnow* snow=nullptr; };
    void onOpen(CCObject*) { openVenadixPanel(); }
    void refreshSuite(float) {
        auto& f=*m_fields.self();
        f.recovery->setVisible(suite::options().flags[leveltools::hideV]);
        bool showSnow=suite::options().flags[leveltools::snow];
        if (showSnow && !f.snow) {
            f.snow=CCParticleSnow::create();
            if (f.snow) {
                auto size=CCDirector::get()->getWinSize();
                f.snow->setPosition({size.width/2,size.height+8});
                f.snow->setPosVar({size.width/2,0}); f.snow->setEmissionRate(14);
                addChild(f.snow,3);
            }
        } else if (!showSnow && f.snow) { f.snow->removeFromParent(); f.snow=nullptr; }
    }
    bool init() {
        if (!MenuLayer::init()) return false;
        Launcher::install();
        auto* menu=CCMenu::create();
        auto size=CCDirector::get()->getWinSize();
        menu->setPosition({27,size.height-25}); addChild(menu,10);
        auto* sprite=CircleButtonSprite::create(CCLabelBMFont::create("V","bigFont.fnt"),CircleBaseColor::DarkAqua,CircleBaseSize::MediumAlt);
        auto* item=CCMenuItemSpriteExtra::create(sprite,this,menu_selector(VenadixLauncherMenu::onOpen));
        item->setScale(.64f); menu->addChild(item); m_fields->recovery=menu;
        refreshSuite(0); schedule(schedule_selector(VenadixLauncherMenu::refreshSuite),.2f);
        return true;
    }
};

$on_game(Loaded) {
    listenForKeybindSettingPresses("toggle-panel", [](Keybind const&, bool down, bool repeat, double) -> bool {
        static bool handled = false;
        if (!down) {
            handled = false;
            return false;
        }
        if (repeat) return handled;
        handled = false;
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || typeinfo_cast<CCTransitionScene*>(scene) || scene->getChildByType<LoadingLayer>(0)) return false;
        auto hub = scene->getChildByID("suite-hub"_spr);
        for (auto child : CCArrayExt<CCNode*>(scene->getChildren())) {
            if (child != hub && child->isVisible() && typeinfo_cast<FLAlertLayer*>(child)) return false;
        }
        if (hub) {
            closeVenadixHub();
            handled = true;
        } else {
            openVenadixPanel();
            handled = scene->getChildByID("suite-hub"_spr) != nullptr;
        }
        return handled;
    });
}
