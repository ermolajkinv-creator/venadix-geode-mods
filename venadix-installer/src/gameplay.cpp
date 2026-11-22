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
    void mark() {
        auto& s=run();
        auto& o=options();
        unsigned reasons=0;
        if (o.noclip && s.mode!=Mode::search) reasons |= training::noclip;
        if (o.rate!=normal) reasons |= training::speed;
        if (s.mode==Mode::play) reasons |= training::replay;
        if (s.mode==Mode::search) reasons |= training::route;
        if (m_startPosObject) reasons |= training::startPos;
        s.attempt.note(reasons,o.safe);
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
    std::filesystem::path tapePath(bool generated) {
        auto& key=run().levelKey;
        if (key.empty()) {
            // Include level data so an edited copy cannot play an older route.
            uint64_t hash=14695981039346656037ull;
            for (unsigned char c:std::string_view(m_level->m_levelString.c_str(),m_level->m_levelString.size())) hash=(hash^c)*1099511628211ull;
            key=fmt::format("{}-{}-{:x}",m_level->m_levelID.value(),m_level->m_levelVersion,hash);
        }
        return Mod::get()->getSaveDir()/fmt::format("{}-{}-{}.vnr",key,startIndex(),generated ? "route":"manual");
    }
    void saveTape(bool generated,training::Recording const& recording) {
        auto saved=utils::file::writeStringSafe(tapePath(generated),training::encode(recording));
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
    bool switchStart(int delta) {
        auto& s=run();
        if (s.starts.empty()) return false;
        finishRecording();
        int count=static_cast<int>(s.starts.size())+1;
        int next=(int(startIndex())+delta+count)%count;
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
            auto path=tapePath(generated);
            std::error_code ec;
            if (std::filesystem::file_size(path,ec)>16*1024*1024 || ec) return false;
            auto bytes=utils::file::readString(path);
            if (!bytes || !(loaded=training::decode(bytes.unwrap()))) return false;
        }
        stopBot();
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
    CCLabelBMFont* state=nullptr;
    CCLabelBMFont* start=nullptr;
    CCLabelBMFont* hint=nullptr;
    ButtonSprite* clip=nullptr;
    ButtonSprite* safe=nullptr;
    CCLabelBMFont* rate=nullptr;

    CCLabelBMFont* label(char const* text,float x,float y,float scale) {
        auto* node=CCLabelBMFont::create(text,"bigFont.fnt");
        node->setPosition({x,y}); node->setScale(scale);
        m_mainLayer->addChild(node);
        return node;
    }
    ButtonSprite* button(char const* text,float x,float y,float w,SEL_MenuHandler handler,int tag=0,bool enabled=true) {
        auto* sprite=ButtonSprite::create(text,int(w),0,.58f,true);
        auto* item=CCMenuItemSpriteExtra::create(sprite,this,handler);
        item->setScale(.83f); item->setPosition({x,y}); item->setTag(tag);
        item->setEnabled(enabled);
        if (!enabled) sprite->setColor({125,125,125});
        m_buttonMenu->addChild(item);
        return sprite;
    }
    void refresh() {
        auto& o=options();
        clip->setString(o.noclip ? "Noclip: ON":"Noclip: OFF");
        safe->setString(o.safe ? "Auto Safe: ON":"Auto Safe: OFF");
        rate->setString(fmt::format("{:.2f}x",speeds[o.rate]).c_str());
        auto* p=active();
        if (!p) { state->setString("Bot"); start->setString("StartPos"); return; }
        auto& s=p->run();
        auto mode=s.restart ? s.requested : s.mode;
        std::string status="Bot: idle";
        if (mode==Mode::record) status="Recording";
        if (mode==Mode::play) status="Playing replay";
        if (mode==Mode::search) status=fmt::format("Auto Route  |  Try {}",s.search.trial+(s.restart?1:0));
        if (s.attempt.protectedRun) status+="  |  Safe Mode";
        state->setString(status.c_str());
        start->setString(fmt::format("StartPos  {} / {}",p->startIndex(),s.starts.size()).c_str());
    }
    void message(std::string const& text) {
        hint->setString(text.c_str()); hint->limitLabelWidth(293,.35f,.22f);
    }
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
    void onRate(CCObject* node) {
        auto& o=options();
        o.rate=std::clamp(o.rate+static_cast<CCNode*>(node)->getTag(),0,int(speeds.size()-1));
        Mod::get()->setSavedValue("speed-index",o.rate);
        refresh();
    }
    void onBot(CCObject* node) {
        auto* p=active();
        if (!p) return;
        int which=static_cast<CCNode*>(node)->getTag();
        if (which==0) {
            bool recorded=p->run().mode==Mode::record;
            p->stopBot();
            message(recorded ? "Recording stopped." : "Bot stopped.");
        } else {
            auto mode=which==1 ? Mode::record : which==3 ? Mode::search : Mode::play;
            if (!p->chooseMode(mode,which==4)) {
                message(which==4 ? "No solved route for this start." : "No saved replay for this start.");
            } else message("Resume to restart from the selected start.");
        }
        refresh();
    }
    void onStart(CCObject* sender) {
        if (auto* p=active(); p && p->switchStart(static_cast<CCNode*>(sender)->getTag()))
            message("Resume to play from this start.");
        refresh();
    }
    void onMods(CCObject*) { openVenadixCatalog(); }
    bool setup() {
        if (!Popup::init(320,274)) return false;
        setTitle("VenadixMod","goldFont.fnt",.8f,17);
        auto* p=active();
        clip=button("Noclip: OFF",86,225,137,menu_selector(TrainingPanel::onClip));
        safe=button("Auto Safe: ON",233,225,143,menu_selector(TrainingPanel::onSafe));
        label("Speedhack",82,191,.47f);
        rate=label("1.00x",222,191,.48f);
        button("-",164,191,30,menu_selector(TrainingPanel::onRate),-1);
        button("+",278,191,30,menu_selector(TrainingPanel::onRate),1);
        bool hasStarts=p && !p->run().starts.empty();
        start=label("StartPos",160,158,.44f);
        button("<",46,158,34,menu_selector(TrainingPanel::onStart),-1,hasStarts);
        button(">",274,158,34,menu_selector(TrainingPanel::onStart),1,hasStarts);
        state=label("Bot",160,132,.44f);
        button("Record",58,108,90,menu_selector(TrainingPanel::onBot),1,p);
        button("Play replay",160,108,102,menu_selector(TrainingPanel::onBot),2,p);
        button("Stop",262,108,90,menu_selector(TrainingPanel::onBot),0,p);
        button("Auto Route",102,79,117,menu_selector(TrainingPanel::onBot),3,p);
        button("Play route",218,79,117,menu_selector(TrainingPanel::onBot),4,p);
        hint=label("",160,54,.35f);
        message(p ? "Record and Auto Route start a new attempt." : "Open this panel in pause to use the bot and StartPos.");
        button("My Mods",160,26,122,menu_selector(TrainingPanel::onMods));
        refresh();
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
