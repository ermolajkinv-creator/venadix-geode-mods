#include "panel.hpp"
#include "training.hpp"
#include "level-tools.hpp"
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <deque>
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/file.hpp>

using namespace geode::prelude;
using training::Mode;
using training::Input;

namespace {
constexpr std::array<float,9> speeds{.25f,.5f,.75f,.9f,1.f,1.25f,1.5f,2.f,3.f};
constexpr int normal=4;
struct Options {
    std::array<bool,leveltools::total> flags{};
    int clickRate=std::clamp(Mod::get()->getSavedValue<int>("click-rate-preset",1),0,int(leveltools::clickRates.size()-1));
    int delay=std::clamp(Mod::get()->getSavedValue<int>("respawn-preset",1),0,int(leveltools::delays.size()-1));
    Options() {
        for (int i=0;i<leveltools::total;++i) {
            auto const& entry=leveltools::entries[i];
            flags[i]=Mod::get()->getSavedValue<bool>(entry.key,entry.defaultOn);
        }
    }
    void set(leveltools::Tool tool,bool on) {
        flags[tool]=on;
        Mod::get()->setSavedValue(leveltools::entries[tool].key,on);
        auto other=leveltools::exclusive(tool);
        if (on && other!=leveltools::total && flags[other]) set(other,false);
    }
    int rate=std::clamp(Mod::get()->getSavedValue<int>("speed-index",normal),0,int(speeds.size()-1));
};
Options& options() { static Options o; return o; }

struct Session {
    training::Attempt attempt;
    Mode mode=Mode::off, requested=Mode::off;
    bool restart=false, switching=false, ownTestFlag=false, injecting=false, finished=false;
    std::vector<Ref<StartPosObject>> starts;
    training::Recording tape;
    size_t cursor=0;
    std::array<bool,6> held{};
    training::RouteSearch search;
    double score=-std::numeric_limits<double>::infinity();
    float musicFactor=1.f;
    bool startsSorted=false, fullRestart=false, loadedCheckpoint=false;
    CCLabelBMFont* hud=nullptr;
    unsigned shownReasons=0, shownTrial=0;
    bool shownSafe=false;
    unsigned scoreTick=0;
    unsigned selectedSlot=0, recordingSlot=0;
    CCMenu* quickMenu=nullptr;
    CCLabelBMFont* quickLabel=nullptr;
    StartPosObject* shownStart=nullptr;
    size_t shownStarts=0;
    std::string levelKey;
    CCLabelBMFont* runStats=nullptr;
    CCDrawNode* breadcrumbs=nullptr;
    std::deque<std::array<CCRect,2>> history;
    unsigned lastTrailTick=0, inputCount=0;
    bool debugOwned=false, debugVisibleBefore=false, visibilityOverride=false, practiceChecked=false;
    std::array<bool,2> nativeVisibility{true,true};
    std::string lastStats;
    bool manualJump=false, autoJump=false;
    double nextClick=0;
    unsigned hits=0;
    std::array<GameObject*,2> lastHazard{};
    std::array<unsigned,2> lastHitTick{};
};
}

class $modify(VenadixRun,PlayLayer) {
    struct Fields { Session session; };
    Session& run() { return m_fields->session; }
    unsigned tick() { return m_gameState.m_currentProgress; }

    void musicSpeed(float factor) {
        auto& previous=run().musicFactor;
        if (factor==previous) return;
        auto* group=FMODAudioEngine::sharedEngine()->m_backgroundMusicChannel;
        float pitch=1;
        if (group && group->getPitch(&pitch)==FMOD_OK && group->setPitch(pitch*factor/previous)==FMOD_OK)
            previous=factor;
    }
    unsigned enabledReasons(Mode mode) {
        auto& o=options();
        unsigned reasons=0;
        if (o.flags[leveltools::noclip] && mode!=Mode::search) reasons |= training::noclip;
        if (o.rate!=normal) reasons |= training::speed;
        if (mode==Mode::play) reasons |= training::replay;
        if (mode==Mode::search) reasons |= training::route;
        if (m_startPosObject) reasons |= training::startPos;
        if (o.flags[leveltools::boxes] || o.flags[leveltools::trail]) reasons |= training::hitboxView;
        if (o.flags[leveltools::noMirror] || o.flags[leveltools::instantMirror]) reasons |= training::mirror;
        if (o.flags[leveltools::showPlayer]) reasons |= training::visiblePlayer;
        if (o.flags[leveltools::gravity]) reasons |= training::gravityGuide;
        if (o.flags[leveltools::autoClick] && mode==Mode::off) reasons |= training::autoClick;
        return reasons;
    }
    void mark() {
        auto& s=run();
        s.attempt.note(enabledReasons(s.mode),options().flags[leveltools::safe]);
        if (s.attempt.protectedRun && !m_isTestMode) {
            m_isTestMode=true;
            s.ownTestFlag=true;
        }
    }

    void updateHUD() {
        auto& s=run();
        unsigned trial=s.mode==Mode::search ? s.search.trial : 0;
        if (!m_uiLayer || (s.shownReasons==s.attempt.used && s.shownSafe==s.attempt.protectedRun && s.shownTrial==trial)) return;
        s.shownReasons=s.attempt.used; s.shownSafe=s.attempt.protectedRun; s.shownTrial=trial;
        if (!s.hud && !s.shownReasons) return;
        if (!s.hud) {
            s.hud=CCLabelBMFont::create("","bigFont.fnt");
            s.hud->setID("assists-hud"_spr);
            s.hud->setAnchorPoint({0,1});
            auto screen=CCDirector::get()->getWinSize();
            s.hud->setPosition({9,screen.height-27});
            s.hud->setColor({255,215,145});
            m_uiLayer->addChild(s.hud,10);
        }
        s.hud->setVisible(s.shownReasons!=0);
        auto text=(s.shownSafe ? "Safe Mode  |  " : "")+training::reasons(s.shownReasons);
        if (trial) text+=fmt::format("  #{}",trial);
        s.hud->setString(text.c_str());
        s.hud->limitLabelWidth(CCDirector::get()->getWinSize().width*.56f,.34f,.22f);
    }
    std::filesystem::path tapePath(bool generated,unsigned slot) {
        auto& key=run().levelKey;
        if (key.empty()) {
            // Include level data so an edited copy cannot play an older route.
            uint64_t hash=14695981039346656037ull;
            for (unsigned char c:std::string_view(m_level->m_levelString.c_str(),m_level->m_levelString.size())) hash=(hash^c)*1099511628211ull;
            key=fmt::format("{}-{}-{:x}",m_level->m_levelID.value(),m_level->m_levelVersion,hash);
        }
        return Mod::get()->getSaveDir()/fmt::format("{}-{}-{}",key,startIndex(),training::tapeSuffix(generated,slot));
    }
    void saveTape(bool generated,training::Recording const& recording) {
        auto saved=utils::file::writeStringSafe(tapePath(generated,run().recordingSlot),training::encode(recording));
        if (!saved) Notification::create("Could not save replay",NotificationIcon::Error)->show();
    }
    void finishRecording() {
        auto& s=run();
        if (s.mode!=Mode::record) return;
        s.mode=Mode::off;
        s.tape.duration=std::max(tick(),s.tape.events.empty() ? 0u : s.tape.events.back().tick);
        if (s.tape.duration || !s.tape.events.empty()) saveTape(false,s.tape);
    }
    size_t startIndex() {
        auto& s=run();
        auto& starts=s.starts;
        if (!s.startsSorted) {
            std::stable_sort(starts.begin(),starts.end(),[](auto const& a,auto const& b){
                return a->getPositionX()<b->getPositionX();
            });
            s.startsSorted=true;
        }
        for (size_t i=0;i<starts.size();++i) if (starts[i].data()==m_startPosObject) return i+1;
        return 0;
    }
    std::string startTitle() {
        auto index=startIndex();
        auto text=fmt::format("{} / {}",index,run().starts.size());
        auto percent=training::startPercent(m_startPosObject ? m_startPosObject->getPositionX() : 0.f,m_levelLength,m_isPlatformer);
        if (percent) text+=fmt::format("  ~{}%",*percent);
        return text;
    }
    void onQuickStart(CCObject* sender) {
        if (!m_isPaused && !m_hasCompletedLevel && !m_levelEndAnimationStarted)
            switchStart(static_cast<CCNode*>(sender)->getTag());
    }
    void updateQuickStarts() {
        auto& s=run();
        bool visible=options().flags[leveltools::starts] && !s.starts.empty() && !m_levelEndAnimationStarted && !m_hasCompletedLevel;
        if (!m_uiLayer) return;
        if (!visible && !s.quickMenu) return;
        if (!s.quickMenu) {
            s.quickMenu=CCMenu::create();
            auto screen=CCDirector::get()->getWinSize();
            s.quickMenu->setPosition({screen.width*.5f,32});
            s.quickMenu->setID("quick-starts"_spr);
            m_uiLayer->addChild(s.quickMenu,12);
            // Give a tap on an arrow to its button before the level reads it as a jump.
            auto* dispatcher=CCTouchDispatcher::get();
            auto* gameTouch=dispatcher->findHandler(m_uiLayer);
            auto* menuTouch=dispatcher->findHandler(s.quickMenu);
            if (gameTouch && menuTouch && gameTouch->getPriority()<=menuTouch->getPriority() &&
                gameTouch->getPriority()>std::numeric_limits<int>::min())
                s.quickMenu->setHandlerPriority(gameTouch->getPriority()-1);
            for (int direction : {-1,1}) {
                auto* sprite=ButtonSprite::create(direction<0 ? "<" : ">",38,0,.65f,true);
                auto* item=CCMenuItemSpriteExtra::create(sprite,this,menu_selector(VenadixRun::onQuickStart));
                item->setScale(.88f);
                item->setPosition({direction*59.f,0});
                item->setTag(direction);
                s.quickMenu->addChild(item);
            }
            s.quickLabel=CCLabelBMFont::create("","bigFont.fnt");
            s.quickLabel->setPosition(s.quickMenu->getPosition());
            m_uiLayer->addChild(s.quickLabel,12);
        }
        s.quickMenu->setVisible(visible);
        s.quickMenu->setEnabled(visible);
        s.quickLabel->setVisible(visible);
        if (visible && (s.shownStart!=m_startPosObject || s.shownStarts!=s.starts.size())) {
            s.quickLabel->setString(startTitle().c_str());
            s.quickLabel->limitLabelWidth(80,.43f,.26f);
            s.shownStart=m_startPosObject;
            s.shownStarts=s.starts.size();
        }
    }
    bool switchStart(int delta) {
        auto& s=run();
        if (s.starts.empty() || m_hasCompletedLevel || m_levelEndAnimationStarted) return false;
        finishRecording();
        auto next=training::cycleIndex(startIndex(),s.starts.size(),delta);
        stopBot();
        setStartPosObject(next ? s.starts[next-1].data() : nullptr);
        s.switching=true;
        s.requested=Mode::off;
        s.restart=true;
        return true;
    }
    void sendInput(Input e) {
        auto& s=run();
        s.injecting=true;
        handleButton(e.down,e.button,e.p1);
        s.injecting=false;
        s.held[(e.p1?0:3)+e.button-1]=e.down;
    }
    void stopBot() {
        auto& s=run();
        finishRecording();
        for (int i=0;i<6;++i) if (s.held[i]) sendInput({tick(),i%3+1,false,i<3});
        s.autoJump=false;
        s.nextClick=0;
        s.mode=s.requested=Mode::off;
        s.restart=s.switching;
    }
    bool chooseMode(Mode mode,bool generated=false) {
        if (m_hasCompletedLevel) return false;
        auto& s=run();
        std::optional<training::Recording> loaded;
        if (mode==Mode::play) {
            if (s.mode==Mode::record) finishRecording();
            auto path=tapePath(generated,s.selectedSlot);
            std::error_code ec;
            if (std::filesystem::file_size(path,ec)>training::maxRecordingBytes || ec) return false;
            auto bytes=utils::file::readString(path);
            if (!bytes || !(loaded=training::decode(bytes.unwrap()))) return false;
        }
        stopBot();
        if (mode==Mode::record) s.recordingSlot=s.selectedSlot;
        if (loaded) s.tape=std::move(*loaded);
        if (mode==Mode::search) s.search=training::RouteSearch(std::random_device{}());
        s.requested=mode;
        s.restart=true;
        return true;
    }

    void addObject(GameObject* obj) {
        PlayLayer::addObject(obj);
        if (obj && obj->m_objectID==31) {
            run().starts.emplace_back(static_cast<StartPosObject*>(obj));
            run().startsSorted=false;
        }
    }
    void resetLevelFromStart() {
        auto& s=run();
        bool previous=s.fullRestart;
        s.fullRestart=true;
        PlayLayer::resetLevelFromStart();
        s.fullRestart=previous;
    }
    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        if (checkpoint) run().loadedCheckpoint=true;
        PlayLayer::loadFromCheckpoint(checkpoint);
    }
    void resetLevel() {
        auto& s=run();
        bool wasProtected=s.attempt.protectedRun;
        bool fromStart=s.fullRestart || s.restart;
        bool hasCheckpoint=(m_isPracticeMode || m_isPlatformer) &&
            (m_currentCheckpoint || m_activatedCheckpoint || (m_checkpointArray && m_checkpointArray->count()));
        s.loadedCheckpoint=false;
        finishRecording();
        if (s.mode==Mode::search && !s.restart) s.search.finish(s.score,s.scoreTick);
        bool switched=s.switching;
        s.switching=false;
        if (s.restart) s.mode=s.requested;
        s.restart=false;
        for (int i=0;i<6;++i) if (s.held[i]) sendInput({tick(),i%3+1,false,i<3});
        s.cursor=0; s.finished=false;
        s.score=-std::numeric_limits<double>::infinity(); s.scoreTick=0;
        if (s.mode==Mode::record) s.tape={};
        if (s.mode==Mode::search) s.search.begin(m_isPlatformer);
        // Native reset may finalize the old attempt. Keep its save guard until it returns.
        if (switched) { m_isTestMode=m_startPosObject!=nullptr; s.ownTestFlag=false; }
        PlayLayer::resetLevel();
        s.history.clear(); s.inputCount=0; s.hits=0; s.lastHazard={};
        s.manualJump=false; s.autoJump=false; s.nextClick=0;
        if (s.breadcrumbs) s.breadcrumbs->clear();
        bool checkpoint=s.loadedCheckpoint || (!fromStart && hasCheckpoint);
        if (s.ownTestFlag && wasProtected && !checkpoint) {
            m_isTestMode=m_startPosObject!=nullptr;
            s.ownTestFlag=false;
        }
        s.attempt.restart(checkpoint);
        mark();
    }
    void showDebugGeometry() {
        auto const& f=options().flags;
        auto& s=run();
        if (!m_debugDrawNode) return;
        bool draw=f[leveltools::boxes] || (f[leveltools::deathBoxes] && m_playerDied);
        if (draw) {
            if (!s.debugOwned) { s.debugVisibleBefore=m_debugDrawNode->isVisible(); s.debugOwned=true; }
            bool original=m_isDebugDrawEnabled;
            m_isDebugDrawEnabled=true;
            updateDebugDraw();
            m_isDebugDrawEnabled=original;
            m_debugDrawNode->setVisible(true);
        } else if (s.debugOwned) {
            m_debugDrawNode->clear();
            m_debugDrawNode->setVisible(shouldDebugDraw() || s.debugVisibleBefore);
            s.debugOwned=false;
        }
    }
    void drawTrail() {
        auto& s=run();
        if (!options().flags[leveltools::trail]) {
            if (s.breadcrumbs && s.breadcrumbs->isVisible()) {
                s.breadcrumbs->clear(); s.breadcrumbs->setVisible(false); s.history.clear();
            }
            return;
        }
        if (!m_objectLayer || !m_player1 || m_playerDied) return;
        if (!s.breadcrumbs) {
            s.breadcrumbs=CCDrawNode::create();
            m_objectLayer->addChild(s.breadcrumbs,1000);
        }
        s.breadcrumbs->setVisible(true);
        if (!s.history.empty() && tick()-s.lastTrailTick<6) return;
        s.lastTrailTick=tick();
        CCRect other{};
        if (m_gameState.m_isDualMode && m_player2) other=m_player2->getObjectRect();
        s.history.push_back({m_player1->getObjectRect(),other});
        if (s.history.size()>16) s.history.pop_front();
        s.breadcrumbs->clear();
        unsigned i=0;
        for (auto const& pair:s.history) {
            float alpha=.12f+.65f*++i/s.history.size();
            for (auto const& rect:pair) if (rect.size.width>0)
                s.breadcrumbs->drawRect(rect,{0,0,0,0},.7f,{.35f,.95f,1.f,alpha});
        }
    }
    void playerVisibility() {
        auto& s=run();
        bool on=options().flags[leveltools::hidePlayer] || options().flags[leveltools::showPlayer];
        if (!on && !s.visibilityOverride) return;
        bool before=s.visibilityOverride;
        s.visibilityOverride=on;
        std::array players{m_player1,m_player2};
        for (size_t i=0;i<players.size();++i) {
            auto* obj=players[i];
            if (!obj) continue;
            if (on && !before) s.nativeVisibility[i]=obj->isVisible();
            bool desired=s.nativeVisibility[i];
            if (options().flags[leveltools::hidePlayer]) desired=false;
            else if (options().flags[leveltools::showPlayer] && !obj->m_isDead && (i==0 || m_gameState.m_isDualMode)) desired=true;
            if (obj->isVisible()!=desired) obj->setVisible(s.nativeVisibility[i]);
        }
    }
    void updateRunStats() {
        auto& s=run();
        auto const& f=options().flags;
        if (!m_uiLayer || !m_player1) return;
        if (!(f[leveltools::precise] || f[leveltools::classic] || f[leveltools::best] ||
              f[leveltools::gravity] || f[leveltools::timer] || f[leveltools::attempts] || f[leveltools::clicks] || f[leveltools::noclipHits])) {
            if (s.runStats) s.runStats->setVisible(false);
            return;
        }
        if (!s.runStats) {
            s.runStats=CCLabelBMFont::create("","bigFont.fnt");
            s.runStats->setAnchorPoint({0,1});
            s.runStats->setPosition({9,CCDirector::get()->getWinSize().height-44});
            s.runStats->setColor({200,236,255});
            m_uiLayer->addChild(s.runStats,10);
        }
        std::string line;
        auto append=[&](std::string value) {
            if (!line.empty()) line+="  |  ";
            line+=value;
        };
        if (!m_isPlatformer) {
            if (f[leveltools::precise]) append(fmt::format("{:.2f}%",getCurrentPercent()));
            if (f[leveltools::classic] && m_levelLength>0)
                append(fmt::format("{}%",int(std::clamp(m_player1->getPositionX()/m_levelLength,0.f,1.f)*100)));
            if (f[leveltools::best]) append(fmt::format("Best {}%",m_level->getNormalPercent()));
        }
        if (f[leveltools::attempts]) append(fmt::format("Att {}",m_attempts));
        if (f[leveltools::timer]) append(fmt::format("{:.1f}s",std::max(0.,m_attemptTime)));
        if (f[leveltools::noclipHits]) append(fmt::format("Hits {}",s.hits));
        if (f[leveltools::clicks]) append(fmt::format("Inputs {}",s.inputCount));
        if (f[leveltools::gravity]) append(m_player1->m_isUpsideDown ? "Gravity ^" : "Gravity v");
        s.runStats->setVisible(!line.empty());
        if (s.lastStats!=line) {
            s.lastStats=line;
            s.runStats->setString(line.c_str());
            s.runStats->limitLabelWidth(CCDirector::get()->getWinSize().width*.77f,.37f,.22f);
        }
    }
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        showDebugGeometry(); drawTrail(); playerVisibility(); updateRunStats();
    }

    void retrySearch() {
        auto& s=run();
        if (s.restart) return;
        s.search.finish(s.score,s.scoreTick);
        s.requested=Mode::search;
        s.restart=true;
    }
    void stepClicker() {
        auto& s=run();
        bool enabled=options().flags[leveltools::autoClick] && s.mode==Mode::off &&
            !s.restart && !s.finished && m_player1 && !m_playerDied && isGameplayActive() && !m_levelEndAnimationStarted;
        if (!enabled || s.manualJump) {
            if (s.autoJump && !s.manualJump) sendInput({tick(),1,false,true});
            s.autoJump=false; s.nextClick=0;
            return;
        }
        if (m_gameState.m_levelTime<s.nextClick) return;
        s.autoJump=!s.autoJump;
        sendInput({tick(),1,s.autoJump,true});
        s.nextClick=m_gameState.m_levelTime+.5/leveltools::clickRates[options().clickRate];
    }
    void stepBot() {
        auto& s=run();
        if (s.restart || s.finished || !m_player1 || !isGameplayActive() || m_levelEndAnimationStarted) return;
        unsigned frame=tick();
        auto send=[&](Input e){sendInput(e);};
        if (s.mode==Mode::play) {
            training::advance(s.tape.events,s.cursor,frame,send);
            if (frame>s.tape.duration) stopBot();
        } else if (s.mode==Mode::search) {
            double progress=getCurrentPercent();
            if (m_isPlatformer) {
                auto pos=m_player1->getPosition();
                auto goal=m_platformerEndTrigger ? m_platformerEndTrigger->getPosition() : getEndPosition();
                if (m_platformerEndTrigger || goal.x || goal.y)
                    progress=-std::hypot(double(pos.x-goal.x),double(pos.y-goal.y));
                else {
                    auto origin=m_startPosObject ? m_startPosObject->getPosition() : m_player1->getStartPos();
                    progress=std::hypot(double(pos.x-origin.x),double(pos.y-origin.y));
                }
            }
            if (frame==0 || !s.scoreTick || progress>s.score+.001) {
                s.score=progress; s.scoreTick=std::max(1u,frame);
            }
            if (frame>s.scoreTick+1200 && m_isPlatformer) { retrySearch(); return; }
            s.search.step(frame,send);
        }
    }
    void destroyPlayer(PlayerObject* player,GameObject* object) {
        auto& s=run();
        mark();
        if (object && object!=m_anticheatSpike && !m_levelEndAnimationStarted) {
            if (s.mode==Mode::search) { retrySearch(); return; }
            if (options().flags[leveltools::noclip]) {
                size_t i=player==m_player2 ? 1 : 0;
                if (s.lastHazard[i]!=object || tick()-s.lastHitTick[i]>1) ++s.hits;
                s.lastHazard[i]=object; s.lastHitTick[i]=tick();
                return;
            }
        }
        finishRecording();
        bool alreadyDead=m_playerDied;
        PlayLayer::destroyPlayer(player,object);
        if (alreadyDead || !m_playerDied) return;
        showDebugGeometry();
        auto& o=options();
        constexpr int nativeRespawnAction=0x10;
        if ((o.flags[leveltools::instantRestart] || o.flags[leveltools::respawn]) && getActionByTag(nativeRespawnAction)) {
            float delay=o.flags[leveltools::instantRestart] ? 0.f : leveltools::delays[o.delay];
            stopActionByTag(nativeRespawnAction);
            auto* retry=CCSequence::create(CCDelayTime::create(delay),
                CCCallFunc::create(this,callfunc_selector(PlayLayer::delayedResetLevel)),nullptr);
            retry->setTag(nativeRespawnAction); runAction(retry);
        }
    }
    void levelComplete() {
        auto& s=run();
        if (s.finished && s.attempt.protectedRun) return;
        mark();
        s.finished=true;
        if (s.mode==Mode::search) saveTape(true,{tick(),s.search.current});
        finishRecording();
        if (!s.attempt.protectedRun) { PlayLayer::levelComplete(); return; }
        // The native completion routine grants rewards and verifies local levels.
        // Present the native results screen directly for a protected attempt.
        m_hasCompletedLevel=true;
        m_endLayerStars=false; m_orbs=0; m_diamonds=0; m_secretKey=false;
        showEndLayer();
    }
    void onExit() { musicSpeed(1.f); PlayLayer::onExit(); }
    void onQuit() {
        finishRecording();
        musicSpeed(1.f);
        PlayLayer::onQuit();
    }
};
namespace {
VenadixRun* active() { return static_cast<VenadixRun*>(PlayLayer::get()); }
bool protectedLevel(GJGameLevel* level) {
    auto* p=active();
    return p && p->m_level==level && p->run().attempt.protectedRun;
}
}
class $modify(VenadixLevelData,GJGameLevel) {
    void savePercentage(int percent,bool practice,int clicks,int attempts,bool valid) {
        if (!protectedLevel(this)) GJGameLevel::savePercentage(percent,practice,clicks,attempts,valid);
    }
    void storeNewLocalScore(int value,int type) {
        if (!protectedLevel(this)) GJGameLevel::storeNewLocalScore(value,type);
    }
    void saveNewScore(int value,int type,int a,int b,int c,gd::string data,bool flag) {
        if (!protectedLevel(this)) GJGameLevel::saveNewScore(value,type,a,b,c,data,flag);
    }
};
class $modify(VenadixStats,GameStatsManager) {
    void completedLevel(GJGameLevel* level) {
        if (!protectedLevel(level)) GameStatsManager::completedLevel(level);
    }
};
class $modify(VenadixPhysics,GJBaseGameLayer) {
    void update(float dt) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this && !p->m_isPaused) {
            auto& s=p->run();
            if (!s.practiceChecked && p->m_started && p->m_player1) {
                s.practiceChecked=true;
                if (options().flags[leveltools::autoPractice] && !p->m_isPracticeMode && !p->m_hasCompletedLevel)
                    p->togglePracticeMode(true);
            }
            if (s.restart) p->resetLevelFromStart();
            p->mark();
            p->updateHUD();
            p->updateQuickStarts();
            auto rate=speeds[options().rate];
            p->musicSpeed(rate);
            dt*=rate;
        }
        GJBaseGameLayer::update(dt);
    }
    void shakeCamera(float duration,float strength,float interval) {
        if (static_cast<GJBaseGameLayer*>(active())==this && options().flags[leveltools::noShake]) return;
        GJBaseGameLayer::shakeCamera(duration,strength,interval);
    }
    void toggleFlipped(bool flip,bool noEffects) {
        if (static_cast<GJBaseGameLayer*>(active())==this) {
            if (options().flags[leveltools::noMirror]) { flip=false; noEffects=true; }
            if (options().flags[leveltools::instantMirror]) noEffects=true;
        }
        GJBaseGameLayer::toggleFlipped(flip,noEffects);
    }
    void processCommands(float dt,bool half,bool last) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this) { p->stepClicker(); p->stepBot(); }
        GJBaseGameLayer::processCommands(dt,half,last);
    }
    void handleButton(bool down,int button,bool p1) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this && button>=1 && button<=3) {
            auto& s=p->run();
            if (!s.injecting && (s.mode==Mode::play || s.mode==Mode::search)) return;
            if (!s.injecting && p1 && button==1) {
                s.manualJump=down;
                if (down && s.autoJump) { s.autoJump=false; s.held[0]=false; }
            }
            if (down && !s.finished && !s.restart) ++s.inputCount;
            if (!s.injecting && s.mode==Mode::record && !s.restart && !s.finished) {
                if (s.tape.events.size()==training::maxInputs) p->finishRecording();
                else s.tape.events.push_back({p->tick(),button,down,p1});
            }
        }
        GJBaseGameLayer::handleButton(down,button,p1);
    }
};
class $modify(VenadixPlayerAppearance,PlayerObject) {
    void setVisible(bool visible) {
        auto* p=active();
        if (p && p->run().visibilityOverride && (this==p->m_player1 || this==p->m_player2)) {
            p->run().nativeVisibility[this==p->m_player1 ? 0 : 1]=visible;
            if (options().flags[leveltools::hidePlayer]) visible=false;
            if (options().flags[leveltools::showPlayer] && !m_isDead && (this==p->m_player1 || p->m_gameState.m_isDualMode)) visible=true;
        }
        PlayerObject::setVisible(visible);
    }
};
class $modify(VenadixResults,EndLevelLayer) {
    void showLayer(bool instant) { EndLevelLayer::showLayer(instant || options().flags[leveltools::fastEnd]); }
    void customSetup() {
        EndLevelLayer::customSetup();
        auto* p=static_cast<VenadixRun*>(m_playLayer);
        if (!p || !p->run().attempt.used) return;
        auto& a=p->run().attempt;
        auto text=(a.protectedRun ? "SAFE MODE  |  " : "Assists  |  ")+training::reasons(a.used);
        auto* label=CCLabelBMFont::create(text.c_str(),"bigFont.fnt");
        auto win=CCDirector::get()->getWinSize();
        label->setID("attempt-assists"_spr);
        label->limitLabelWidth(win.width-70,.55f,.24f);
        label->setColor({255,203,108});
        label->setPosition({win.width/2,win.height-15});
        m_mainLayer->addChild(label,100);
    }
};

namespace {
class LevelOptionsList final : public ScrollLayer {
    std::array<CCSprite*,leveltools::total> checks{};
    CCLabelBMFont *delaySetting=nullptr,*rateSetting=nullptr;
    std::function<void()> changed;
    CCPoint pressed{};
    bool moved=false;
    int finger=-1;
    explicit LevelOptionsList(std::function<void()> callback)
      : ScrollLayer({0,0,leveltools::listWidth,leveltools::listHeight},true,true),changed(std::move(callback)) {}
    bool inside(CCPoint world) {
        return CCRect{0,0,leveltools::listWidth,leveltools::listHeight}.containsPoint(convertToNodeSpace(world));
    }
    bool ccTouchBegan(CCTouch* touch,CCEvent* event) override {
        if (finger!=-1 || !inside(touch->getLocation()) || !ScrollLayer::ccTouchBegan(touch,event)) return false;
        finger=touch->getID(); moved=false; pressed=touch->getLocation();
        return true;
    }
    void ccTouchMoved(CCTouch* touch,CCEvent* event) override {
        if (finger!=touch->getID()) return;
        moved |= pressed.getDistance(touch->getLocation())>4.f;
        ScrollLayer::ccTouchMoved(touch,event);
    }
    void ccTouchEnded(CCTouch* touch,CCEvent* event) override {
        if (finger!=touch->getID()) return;
        finger=-1;
        auto world=touch->getLocation();
        auto point=m_contentLayer->convertToNodeSpace(world);
        auto tool=leveltools::toolAt(point.x,point.y);
        ScrollLayer::ccTouchEnded(touch,event);
        if (moved || pressed.getDistance(world)>4.f || !inside(world) || !tool) return;
        auto& o=options();
        float xInColumn=std::fmod(point.x,leveltools::listWidth/2);
        if (*tool==leveltools::respawn && xInColumn>leveltools::listWidth/2-46) {
            o.delay=(o.delay+1)%int(leveltools::delays.size());
            Mod::get()->setSavedValue("respawn-preset",o.delay);
            o.set(*tool,true);
        } else if (*tool==leveltools::autoClick && xInColumn>leveltools::listWidth/2-46) {
            o.clickRate=(o.clickRate+1)%int(leveltools::clickRates.size());
            Mod::get()->setSavedValue("click-rate-preset",o.clickRate);
            o.set(*tool,true);
        } else o.set(*tool,!o.flags[*tool]);
        if (*tool==leveltools::safe && active()) active()->run().attempt.note(0,o.flags[*tool]);
        changed();
    }
    void ccTouchCancelled(CCTouch* touch,CCEvent* event) override {
        if (finger==touch->getID()) { finger=-1; ScrollLayer::ccTouchCancelled(touch,event); }
    }
    void populate() {
        using namespace leveltools;
        m_contentLayer->setContentSize({listWidth,contentHeight});
        for (int i=0;i<total;++i) {
            float width=listWidth/columns;
            auto* row=CCLayerColor::create(i/2%2 ? ccc4(40,34,50,246) : ccc4(33,28,41,246),width-2,rowHeight-1);
            row->setPosition({(i%columns)*width,contentHeight-(i/columns+1)*rowHeight});
            m_contentLayer->addChild(row);
            auto* off=CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
            auto* on=CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
            for (auto* icon:{off,on}) {
                icon->setScale(21.f/icon->getContentWidth());
                icon->setPosition({14,rowHeight/2}); row->addChild(icon);
            }
            checks[i]=on;
            auto* title=CCLabelBMFont::create(entries[i].title,"bigFont.fnt");
            title->setAnchorPoint({0,.5f}); title->setPosition({29,rowHeight/2});
            title->limitLabelWidth(width-(i==respawn || i==autoClick ? 81 : 35),.43f,.24f); row->addChild(title);
            if (i==respawn || i==autoClick) {
                auto*& setting=i==respawn ? delaySetting : rateSetting;
                setting=CCLabelBMFont::create("","goldFont.fnt");
                setting->setPosition({width-25,rowHeight/2});
                row->addChild(setting);
            }
        }
        refresh(); scrollToTop();
    }
public:
    static LevelOptionsList* create(std::function<void()> cb) {
        auto* list=new LevelOptionsList(std::move(cb));
        list->populate(); list->autorelease(); return list;
    }
    void refresh() {
        auto& o=options();
        for (int i=0;i<leveltools::total;++i) checks[i]->setVisible(o.flags[i]);
        delaySetting->setString(fmt::format("{}s +",leveltools::delays[o.delay]).c_str());
        delaySetting->limitLabelWidth(43,.42f,.25f);
        rateSetting->setString(fmt::format("{}cps +",leveltools::clickRates[o.clickRate]).c_str());
        rateSetting->limitLabelWidth(43,.42f,.23f);
    }
};

class TrainingPanel final : public Popup {
    enum Tab { level, game, replays };
    int building=-1;
    Tab current=level;
    LevelOptionsList* list=nullptr;
    Scrollbar* bar=nullptr;
    std::array<std::vector<CCNode*>,3> controls;
    std::array<CCMenuItemSpriteExtra*,3> tabs{};
    CCLabelBMFont *status=nullptr,*hint=nullptr,*rate=nullptr,*start=nullptr,*slot=nullptr,*details=nullptr;
    CCMenuItemSpriteExtra *clip=nullptr,*safe=nullptr,*quick=nullptr,*playTake=nullptr,*playRoute=nullptr;
    void track(CCNode* node) {
        if (building>=0) controls[building].push_back(node);
    }
    CCLabelBMFont* label(float x,float y,float scale,char const* text="") {
        auto* node=CCLabelBMFont::create(text,"bigFont.fnt");
        node->setPosition({building==game || building==replays ? x+112 : x,y}); node->setScale(scale);
        m_mainLayer->addChild(node);
        track(node);
        return node;
    }
    CCMenuItemSpriteExtra* button(char const* text,float x,float y,int width,SEL_MenuHandler handler,int tag=0,bool enabled=true) {
        auto* sprite=ButtonSprite::create(text,width,0,.58f,true);
        auto* item=CCMenuItemSpriteExtra::create(sprite,this,handler);
        item->setPosition({building==game || building==replays ? x+112 : x,y}); item->setScale(.88f); item->setTag(tag);
        m_buttonMenu->addChild(item);
        enable(item,enabled);
        track(item);
        return item;
    }
    static ButtonSprite* face(CCMenuItemSpriteExtra* item) {
        return static_cast<ButtonSprite*>(item->getNormalImage());
    }
    static void enable(CCMenuItemSpriteExtra* item,bool yes) {
        item->setEnabled(yes);
        face(item)->setColor(yes ? ccColor3B{255,255,255} : ccColor3B{135,135,135});
    }
    void message(std::string const& text) {
        hint->setString(text.c_str()); hint->limitLabelWidth(308,.36f,.23f);
    }
    void gameState(VenadixRun* p) {
        auto& o=options();
        face(clip)->setString(o.flags[leveltools::noclip] ? "Noclip: ON":"Noclip: OFF");
        face(safe)->setString(o.flags[leveltools::safe] ? "Auto Safe: ON":"Auto Safe: OFF");
        face(quick)->setString(o.flags[leveltools::starts] ? "On-screen arrows: ON":"On-screen arrows: OFF");
        rate->setString(fmt::format("{:.2f}x",speeds[o.rate]).c_str());
        if (!p) { start->setString("StartPos"); return; }
        start->setString(("StartPos  "+p->startTitle()).c_str());
        start->limitLabelWidth(220,.44f,.32f);
    }
    void replayState(VenadixRun* p) {
        if (!p) {
            slot->setString("Manual recordings");
            details->setString("Open Replays from a level.");
            return;
        }
        auto& s=p->run();
        auto manual=training::inspectTake(p->tapePath(false,s.selectedSlot));
        auto route=training::inspectTake(p->tapePath(true,0));
        bool recording=s.mode==Mode::record && s.recordingSlot==s.selectedSlot;
        slot->setString(fmt::format("Slot {} / {}",s.selectedSlot+1,training::manualSlots).c_str());
        std::string preview=manual.exists ? "Unreadable recording" : "Empty slot";
        if (manual.info) preview=fmt::format("{} inputs  |  {} ticks",manual.info->count,manual.info->duration);
        if (recording) preview=fmt::format("Recording  |  {} inputs",s.tape.events.size());
        details->setString(preview.c_str());
        details->limitLabelWidth(304,.40f,.28f);
        enable(playTake,manual.info.has_value() || recording);
        enable(playRoute,route.info.has_value());
    }
    void refresh() {
        auto* p=active();
        if (current==level) list->refresh();
        else if (current==game) gameState(p);
        else replayState(p);
        std::string text;
        ccColor3B color{205,220,232};
        if (p) {
            auto& s=p->run();
            auto mode=s.restart ? s.requested : s.mode;
            unsigned pending=p->enabledReasons(mode);
            if (s.attempt.protectedRun) {
                text="Safe Mode  |  "+training::reasons(s.attempt.used);
                color={255,206,122};
            } else if (pending && options().flags[leveltools::safe]) {
                text="Safe on resume  |  "+training::reasons(pending);
                color={255,206,122};
            } else if (s.attempt.used || pending) {
                text="Auto Safe OFF  |  "+training::reasons(s.attempt.used|pending);
                color={255,160,145};
            } else if (p->m_isPracticeMode) text="Practice Mode";
            else if (p->m_isTestMode) text="Test Mode";
            else text="No Venadix assists used";
            if (current==replays && mode==Mode::record) text+=fmt::format("  |  REC {}",s.recordingSlot+1);
            if (current==replays && mode==Mode::search) text+=fmt::format("  |  Try {}",s.search.trial+(s.restart?1:0));
        } else text=options().flags[leveltools::safe] ? "Auto Safe enabled" : "Auto Safe disabled";
        status->setString(text.c_str()); status->setColor(color);
        status->limitLabelWidth(306,.43f,.25f);
    }
    void select(Tab tab) {
        current=tab;
        for (size_t i=0;i<controls.size();++i) {
            for (auto* node:controls[i]) node->setVisible(i==size_t(tab));
            tabs[i]->setEnabled(i!=size_t(tab));
            face(tabs[i])->setColor(i==size_t(tab) ? ccColor3B{255,226,139} : ccColor3B{185,192,210});
        }
        list->enableScrollWheel(tab==level);
        bar->setTarget(tab==level ? list : nullptr);
        message(tab==level ? "" : !active() ? "Open this panel in a level to train." :
            tab==replays ? "Record or play from the selected StartPos." : "");
        refresh();
    }
    void onTab(CCObject* node) { select(static_cast<Tab>(static_cast<CCNode*>(node)->getTag())); }
    void onClip(CCObject*) {
        auto& o=options();
        o.set(leveltools::noclip,!o.flags[leveltools::noclip]);
        refresh();
    }
    void onSafe(CCObject*) {
        auto& o=options();
        o.set(leveltools::safe,!o.flags[leveltools::safe]);
        if (auto* p=active()) p->run().attempt.note(0,o.flags[leveltools::safe]);
        refresh();
    }
    void onQuick(CCObject*) {
        auto& o=options();
        o.set(leveltools::starts,!o.flags[leveltools::starts]);
        refresh();
    }
    void onRate(CCObject* node) {
        auto& o=options();
        o.rate=std::clamp(o.rate+static_cast<CCNode*>(node)->getTag(),0,int(speeds.size()-1));
        Mod::get()->setSavedValue("speed-index",o.rate);
        refresh();
    }
    void onSlot(CCObject* node) {
        auto* p=active();
        if (!p) return;
        auto& slotIndex=p->run().selectedSlot;
        slotIndex=training::cycleIndex(slotIndex,training::manualSlots-1,static_cast<CCNode*>(node)->getTag());
        message(""); refresh();
    }
    void startBot(Mode mode,bool generated=false) {
        auto* p=active();
        if (!p) return;
        if (p->chooseMode(mode,generated)) message("Resume to start a new attempt.");
        else message(generated ? "Could not open this route." : "Could not start this recording.");
        refresh();
    }
    void onBot(CCObject* node) {
        auto* p=active();
        if (!p) return;
        int action=static_cast<CCNode*>(node)->getTag();
        if (action==0) {
            p->stopBot(); message("Stopped."); refresh();
        } else if (action==1) {
            auto& s=p->run();
            if (training::inspectTake(p->tapePath(false,s.selectedSlot)).exists ||
                (s.mode==Mode::record && s.recordingSlot==s.selectedSlot)) {
                createQuickPopup("Replace recording?",fmt::format("Record a new take in slot {} for this StartPos?",s.selectedSlot+1),
                    "Cancel","Record",[self=WeakRef<TrainingPanel>(this)](FLAlertLayer*,bool ok) {
                        if (auto panel=self.lock(); ok && panel && panel->isRunning()) panel->startBot(Mode::record);
                    });
            } else startBot(Mode::record);
        } else startBot(action==3 ? Mode::search : Mode::play,action==4);
    }
    void onStart(CCObject* sender) {
        if (auto* p=active(); p && p->switchStart(static_cast<CCNode*>(sender)->getTag()))
            message("Resume to play from this start.");
        refresh();
    }
    void onMods(CCObject*) { openVenadixCatalog(); }
    bool setup() {
        if (!Popup::init(468,276,"GJ_square05.png")) return false;
        auto screen=CCDirector::get()->getWinSize();
        auto scale=std::min({1.f,(screen.width-22.f)/468.f,(screen.height-18.f)/276.f});
        if (scale<1.f) { m_noElasticity=true; m_mainLayer->setScale(scale); }
        setTitle("VenadixMod","goldFont.fnt",.80f,15);
        auto* p=active();
        auto* rail=CCLayerColor::create({24,21,30,240},91,191);
        rail->setPosition({10,34}); m_mainLayer->addChild(rail);
        tabs[level]=button("Level",56,204,93,menu_selector(TrainingPanel::onTab),level);
        tabs[game]=button("Training",56,165,93,menu_selector(TrainingPanel::onTab),game);
        tabs[replays]=button("Replays",56,126,93,menu_selector(TrainingPanel::onTab),replays);
        button("My Mods",56,65,93,menu_selector(TrainingPanel::onMods));
        status=label(281,235,.43f);
        hint=label(280,23,.35f);
        building=level;
        list=LevelOptionsList::create([this]{refresh();});
        list->setPosition({108,41}); list->setID("level-options"_spr);
        m_mainLayer->addChild(list); track(list);
        bar=Scrollbar::create(list);
        bar->setPosition({454,41+leveltools::listHeight/2});
        m_mainLayer->addChild(bar); track(bar);

        building=game;
        clip=button("Noclip: OFF",88,183,151,menu_selector(TrainingPanel::onClip));
        safe=button("Auto Safe: ON",252,183,151,menu_selector(TrainingPanel::onSafe));
        label(82,147,.46f,"Speedhack");
        rate=label(231,147,.5f);
        button("-",167,147,41,menu_selector(TrainingPanel::onRate),-1);
        button("+",297,147,41,menu_selector(TrainingPanel::onRate),1);
        bool starts=p && !p->run().starts.empty();
        start=label(170,112,.43f);
        button("<",44,112,43,menu_selector(TrainingPanel::onStart),-1,starts);
        button(">",296,112,43,menu_selector(TrainingPanel::onStart),1,starts);
        quick=button("On-screen arrows: ON",170,80,195,menu_selector(TrainingPanel::onQuick));

        building=replays;
        slot=label(170,187,.50f);
        button("<",46,187,43,menu_selector(TrainingPanel::onSlot),-1,p);
        button(">",294,187,43,menu_selector(TrainingPanel::onSlot),1,p);
        details=label(170,161,.40f);
        button("Record",62,127,97,menu_selector(TrainingPanel::onBot),1,p);
        playTake=button("Play replay",170,127,112,menu_selector(TrainingPanel::onBot),2,p);
        button("Stop",278,127,97,menu_selector(TrainingPanel::onBot),0,p);
        button("Auto Route",94,87,143,menu_selector(TrainingPanel::onBot),3,p);
        playRoute=button("Play route",246,87,143,menu_selector(TrainingPanel::onBot),4,p);
        building=-1;
        setID("training-panel"_spr);
        select(level);
        return true;
    }
public:
    static void open() {
        auto* popup=new TrainingPanel;
        if (popup->setup()) {
            popup->autorelease();
            popup->show();
            cocos::handleTouchPriority(popup);
        }
        else delete popup;
    }
};

}
void openVenadixPanel() {
    auto* scene=CCDirector::get()->getRunningScene();
    if (!scene || typeinfo_cast<CCTransitionScene*>(scene) || scene->getChildByID("training-panel"_spr)) return;
    if (auto* play=active(); play && play->isRunning() && !play->m_hasCompletedLevel && !play->m_levelEndAnimationStarted && !play->m_isPaused) {
        play->pauseGame(false);
        if (!play->m_isPaused) return;
    }
    TrainingPanel::open();
}

class $modify(VenadixPausePanel,PauseLayer) {
    struct Fields { bool approved=false; };
    using Action=void (VenadixPausePanel::*)(CCObject*);
    bool ask(leveltools::Tool setting,char const* text,CCObject* sender,Action action) {
        if (!options().flags[setting] || m_fields->approved) return false;
        createQuickPopup("Confirm",text,"Cancel","Continue",
            [weak=WeakRef<VenadixPausePanel>(this),item=Ref<CCObject>(sender),action](FLAlertLayer*,bool yes) {
                if (auto self=weak.lock(); yes && self && self->isRunning()) {
                    self->m_fields->approved=true;
                    (self.data()->*action)(item.data());
                    self->m_fields->approved=false;
                }
            });
        return true;
    }
    void onRestart(CCObject* sender) {
        if (!ask(leveltools::confirmRestart,"Restart this attempt?",sender,&VenadixPausePanel::onRestart)) PauseLayer::onRestart(sender);
    }
    void onRestartFull(CCObject* sender) {
        if (!ask(leveltools::confirmRestart,"Restart from the beginning?",sender,&VenadixPausePanel::onRestartFull)) PauseLayer::onRestartFull(sender);
    }
    void onPracticeMode(CCObject* sender) {
        if (!ask(leveltools::confirmPractice,"Enter practice mode?",sender,&VenadixPausePanel::onPracticeMode)) PauseLayer::onPracticeMode(sender);
    }
    void onNormalMode(CCObject* sender) {
        if (!ask(leveltools::confirmPractice,"Leave practice mode?",sender,&VenadixPausePanel::onNormalMode)) PauseLayer::onNormalMode(sender);
    }
};
