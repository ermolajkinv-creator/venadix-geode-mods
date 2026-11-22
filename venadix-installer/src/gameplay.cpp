#include "panel.hpp"
#include "training.hpp"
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
    bool noclip=Mod::get()->getSavedValue<bool>("noclip",false);
    bool safe=Mod::get()->getSavedValue<bool>("auto-safe",true);
    bool quickStarts=Mod::get()->getSavedValue<bool>("quick-starts",true);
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
        if (o.noclip && mode!=Mode::search) reasons |= training::noclip;
        if (o.rate!=normal) reasons |= training::speed;
        if (mode==Mode::play) reasons |= training::replay;
        if (mode==Mode::search) reasons |= training::route;
        if (m_startPosObject) reasons |= training::startPos;
        return reasons;
    }
    void mark() {
        auto& s=run();
        s.attempt.note(enabledReasons(s.mode),options().safe);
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
        bool visible=options().quickStarts && !s.starts.empty() && !m_levelEndAnimationStarted && !m_hasCompletedLevel;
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
        bool checkpoint=s.loadedCheckpoint || (!fromStart && hasCheckpoint);
        if (s.ownTestFlag && wasProtected && !checkpoint) {
            m_isTestMode=m_startPosObject!=nullptr;
            s.ownTestFlag=false;
        }
        s.attempt.restart(checkpoint);
        mark();
    }
    void retrySearch() {
        auto& s=run();
        if (s.restart) return;
        s.search.finish(s.score,s.scoreTick);
        s.requested=Mode::search;
        s.restart=true;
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
            if (options().noclip) return;
        }
        finishRecording();
        PlayLayer::destroyPlayer(player,object);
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
    void processCommands(float dt,bool half,bool last) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this) p->stepBot();
        GJBaseGameLayer::processCommands(dt,half,last);
    }
    void handleButton(bool down,int button,bool p1) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this && button>=1 && button<=3) {
            auto& s=p->run();
            if (!s.injecting && (s.mode==Mode::play || s.mode==Mode::search)) return;
            if (!s.injecting && s.mode==Mode::record && !s.restart && !s.finished) {
                if (s.tape.events.size()==training::maxInputs) p->finishRecording();
                else s.tape.events.push_back({p->tick(),button,down,p1});
            }
        }
        GJBaseGameLayer::handleButton(down,button,p1);
    }
};
class $modify(VenadixResults,EndLevelLayer) {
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
class TrainingPanel final : public Popup {
    enum Tab { game, replays };
    int building=-1;
    Tab current=game;
    std::array<std::vector<CCNode*>,2> controls;
    std::array<CCMenuItemSpriteExtra*,2> tabs{};
    CCLabelBMFont *status=nullptr,*hint=nullptr,*rate=nullptr,*start=nullptr,*slot=nullptr,*details=nullptr;
    CCMenuItemSpriteExtra *clip=nullptr,*safe=nullptr,*quick=nullptr,*playTake=nullptr,*playRoute=nullptr;
    void track(CCNode* node) {
        if (building>=0) controls[building].push_back(node);
    }
    CCLabelBMFont* label(float x,float y,float scale,char const* text="") {
        auto* node=CCLabelBMFont::create(text,"bigFont.fnt");
        node->setPosition({x,y}); node->setScale(scale);
        m_mainLayer->addChild(node);
        track(node);
        return node;
    }
    CCMenuItemSpriteExtra* button(char const* text,float x,float y,int width,SEL_MenuHandler handler,int tag=0,bool enabled=true) {
        auto* sprite=ButtonSprite::create(text,width,0,.58f,true);
        auto* item=CCMenuItemSpriteExtra::create(sprite,this,handler);
        item->setPosition({x,y}); item->setScale(.88f); item->setTag(tag);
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
        face(clip)->setString(o.noclip ? "Noclip: ON":"Noclip: OFF");
        face(safe)->setString(o.safe ? "Auto Safe: ON":"Auto Safe: OFF");
        face(quick)->setString(o.quickStarts ? "On-screen arrows: ON":"On-screen arrows: OFF");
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
        if (current==game) gameState(p);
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
            } else if (pending && options().safe) {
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
        } else text=options().safe ? "Auto Safe enabled" : "Auto Safe disabled";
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
        message(!active() ? "Open this panel in pause to train on a level." :
            tab==replays ? "Record or play from the selected StartPos." : "");
        refresh();
    }
    void onTab(CCObject* node) { select(static_cast<Tab>(static_cast<CCNode*>(node)->getTag())); }
    void onClip(CCObject*) {
        auto& o=options();
        o.noclip=!o.noclip; Mod::get()->setSavedValue("noclip",o.noclip);
        refresh();
    }
    void onSafe(CCObject*) {
        auto& o=options();
        o.safe=!o.safe; Mod::get()->setSavedValue("auto-safe",o.safe);
        if (auto* p=active()) p->run().attempt.note(0,o.safe);
        refresh();
    }
    void onQuick(CCObject*) {
        auto& o=options();
        o.quickStarts=!o.quickStarts;
        Mod::get()->setSavedValue("quick-starts",o.quickStarts);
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
        if (!Popup::init(340,292)) return false;
        auto screen=CCDirector::get()->getWinSize();
        auto scale=std::min({1.f,(screen.width-26.f)/340.f,(screen.height-18.f)/292.f});
        if (scale<1.f) { m_noElasticity=true; m_mainLayer->setScale(scale); }
        setTitle("VenadixMod","goldFont.fnt",.80f,15);
        auto* p=active();
        tabs[game]=button("Gameplay",98,245,145,menu_selector(TrainingPanel::onTab),game);
        tabs[replays]=button("Replays",242,245,145,menu_selector(TrainingPanel::onTab),replays);
        status=label(170,218,.43f);
        hint=label(170,54,.35f);
        button("My Mods",170,25,124,menu_selector(TrainingPanel::onMods));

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
        select(game);
        return true;
    }
public:
    static void open() {
        auto* popup=new TrainingPanel;
        if (popup->setup()) { popup->autorelease(); popup->show(); }
        else delete popup;
    }
};

}
void openVenadixPanel() { TrainingPanel::open(); }

class $modify(VenadixPausePanel,PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("VenadixMod",.5f),this,menu_selector(VenadixPausePanel::openPanel));
        item->setID("training-panel"_spr); item->setScale(.78f);
        auto* bar=typeinfo_cast<CCMenu*>(getChildByIDRecursive("left-button-menu"));
        if (bar && bar->getLayout()) { bar->addChild(item); bar->updateLayout(); }
        else {
            auto* menu=CCMenu::create();
            menu->setPosition({44,CCDirector::get()->getWinSize().height-35});
            menu->addChild(item); addChild(menu,13);
        }
    }
    void openPanel(CCObject*) { openVenadixPanel(); }
};
