#include <asp/fs/std.hpp>
#include "panel.hpp"
#include "cheat-indicator.hpp"
#include "training.hpp"
#include "suite.hpp"
#include <chrono>
#include <ctime>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <deque>
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/GameStatsManager.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/file.hpp>

using namespace geode::prelude;
void applyPlayerAppearance(PlayerObject*);
using WallClock=std::chrono::steady_clock;
using training::Mode;
using training::Input;

namespace {
using suite::options;
const auto sessionStarted=WallClock::now();
struct Session {
    training::Attempt attempt;
    Mode mode=Mode::off, requested=Mode::off;
    bool restart=false, switching=false, ownTestFlag=false, injecting=false, finished=false;
    std::vector<Ref<StartPosObject>> starts;
    std::optional<StartPosObject*> chosenStart;
    training::Recording tape;
    size_t cursor=0;
    std::array<bool,6> held{};
    training::RouteSearch search;
    std::array<std::optional<int>,2> touchedDash{};
    double score=-std::numeric_limits<double>::infinity();
    std::array<CCSprite*,2> gravityArrows{};
    bool startsSorted=false, resetting=false, loadedCheckpoint=false;
    CCLabelBMFont* hud=nullptr;
    unsigned shownReasons=0, shownTrial=0;
    bool shownSafe=false;
    unsigned scoreTick=0;
    unsigned selectedSlot=0, recordingSlot=0;
    CCMenu* quickMenu=nullptr;
    CCMenu* stopRouteMenu=nullptr;
    CCLabelBMFont* quickLabel=nullptr;
    StartPosObject* shownStart=nullptr;
    size_t shownStarts=0;
    std::string levelKey;
    struct HudLine {
        CCLabelBMFont* text=nullptr;
        CCLabelTTF* unicode=nullptr;
        CCSprite* dot=nullptr;
        void hide() const {
            if (text) text->setVisible(false);
            if (unicode) unicode->setVisible(false);
            if (dot) dot->setVisible(false);
        }
    };
    std::vector<HudLine> lines;
    CCLabelBMFont* percent=nullptr;
    CCDrawNode* percentBar=nullptr;
    std::optional<GLubyte> nativePercentOpacity;
    CCDrawNode* breadcrumbs=nullptr;
    std::deque<std::array<CCRect,2>> history;
    WallClock::time_point lastStatsUpdate{};
    std::deque<WallClock::time_point> recentInputs;
    hud::BestRun bestRun;
    float frameSeconds=0;
    bool pauseHidden=false, pauseWasVisible=true;
    unsigned lastTrailTick=0, inputCount=0;
    bool debugOwned=false, debugVisibleBefore=false, visibilityOverride=false, practiceChecked=false;
    std::array<bool,2> nativeVisibility{true,true};
    bool manualJump=false, autoJump=false;
    double nextClick=0;
    training::NoclipContacts contacts;
    unsigned firstTick=0;
};
}

class $modify(VenadixRun,PlayLayer) {
    struct Fields { Session session; };
    Session& run() { return m_fields->session; }
    unsigned tick() { return m_gameState.m_currentProgress; }

    unsigned enabledReasons(Mode mode) {
        auto& o=options();
        unsigned reasons=o.flags[leveltools::manualSafe] ? training::manual : 0u;
        if (o.flags[leveltools::noclip] && mode!=Mode::search) reasons |= training::noclip;
        if (o.factor()!=1.f) reasons |= training::speed;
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
        s.attempt.note(enabledReasons(s.mode),options().flags[leveltools::safe] || options().flags[leveltools::manualSafe]);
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
            s.hud->setAnchorPoint({.5f,0});
            auto screen=CCDirector::get()->getWinSize();
            s.hud->setPosition({screen.width*.5f,49});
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
        return std::filesystem::path(Mod::get()->getSaveDir().native())/fmt::format("{}-{}-{}",key,startIndex(),training::tapeSuffix(generated,slot));
    }
    void saveTape(bool generated,training::Recording const& recording) {
        auto saved=utils::file::writeStringSafe(asp::fs::Path::fromStdPath(tapePath(generated,run().recordingSlot)),training::encode(recording));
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
        for (size_t i=0;i<starts.size();++i) if (starts[i].data()==s.chosenStart.value_or(m_startPosObject)) return i+1;
        return 0;
    }
    std::string startTitle() {
        auto index=startIndex();
        auto text=fmt::format("{} / {}",index,run().starts.size());
        auto percent=training::startPercent(index ? run().starts[index-1]->getPositionX() : 0.f,m_levelLength,m_isPlatformer);
        if (percent) text+=fmt::format("  ~{}%",*percent);
        return text;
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
                auto* item=CCMenuItemExt::createSpriteExtra(sprite,[this,direction](auto*){
                    if (!m_isPaused) switchStart(direction);
                });
                item->setScale(.88f);
                item->setPosition({direction*59.f,0});
                s.quickMenu->addChild(item);
            }
            s.quickLabel=CCLabelBMFont::create("","bigFont.fnt");
            s.quickLabel->setPosition(s.quickMenu->getPosition());
            m_uiLayer->addChild(s.quickLabel,12);
        }
        s.quickMenu->setVisible(visible);
        s.quickMenu->setEnabled(visible);
        s.quickLabel->setVisible(visible);
        auto selected=s.chosenStart.value_or(m_startPosObject);
        if (visible && (s.shownStart!=selected || s.shownStarts!=s.starts.size())) {
            s.quickLabel->setString(startTitle().c_str());
            s.quickLabel->limitLabelWidth(80,.43f,.26f);
            s.shownStart=selected;
            s.shownStarts=s.starts.size();
        }
    }
    bool switchStart(int delta) {
        auto& s=run();
        if (s.starts.empty() || m_hasCompletedLevel || m_levelEndAnimationStarted) return false;
        finishRecording();
        auto next=training::cycleIndex(startIndex(),s.starts.size(),delta);
        stopBot();
        s.chosenStart=next ? s.starts[next-1].data() : nullptr;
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
        s.touchedDash={};
        if (s.mode==Mode::search || s.mode==Mode::play) m_queuedButtons.clear();
        if (s.stopRouteMenu) { s.stopRouteMenu->setEnabled(false); s.stopRouteMenu->setVisible(false); }
        finishRecording();
        for (int i=0;i<6;++i) if (s.held[i]) sendInput({tick(),i%3+1,false,i<3});
        s.autoJump=false;
        s.nextClick=0;
        s.mode=s.requested=Mode::off;
        s.restart=s.switching;
    }
    void onStopRoute(CCObject*) { stopBot(); }
    void updateStopRoute() {
        auto& s=run();
        bool search=s.mode==Mode::search && !s.finished && !m_levelEndAnimationStarted;
        if (!m_uiLayer || (!search && !s.stopRouteMenu)) return;
        if (!s.stopRouteMenu) {
            auto* menu=CCMenu::create();
            auto* item=CCMenuItemSpriteExtra::create(ButtonSprite::create("Stop Auto Route",105,0,.5f,true),
                this,menu_selector(VenadixRun::onStopRoute));
            item->setScale(.78f); menu->addChild(item);
            menu->setID("stop-auto-route"_spr); m_uiLayer->addChild(menu,13);
            auto* dispatcher=CCTouchDispatcher::get();
            auto* game=dispatcher->findHandler(m_uiLayer);
            if (game && game->getPriority()>std::numeric_limits<int>::min())
                menu->setHandlerPriority(game->getPriority()-1);
            s.stopRouteMenu=menu;
        }
        auto size=CCDirector::get()->getWinSize();
        s.stopRouteMenu->setPosition({size.width*.5f,size.height-32});
        s.stopRouteMenu->setEnabled(search); s.stopRouteMenu->setVisible(search);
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
            auto bytes=utils::file::readString(asp::fs::Path::fromStdPath(path));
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
        if (obj && obj->m_objectID==31 && std::none_of(run().starts.begin(),run().starts.end(),[&](auto const& start){return start.data()==obj;})) {
            run().starts.emplace_back(static_cast<StartPosObject*>(obj));
            run().startsSorted=false;
        }
    }
    void resetLevelFromStart() { resetAttempt(true); }
    void resetLevel() { resetAttempt(false); }
    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        if (checkpoint) run().loadedCheckpoint=true;
        PlayLayer::loadFromCheckpoint(checkpoint);
    }
    void resetAttempt(bool full) {
        auto& s=run();
        auto nativeReset=[&]{
            if (full) PlayLayer::resetLevelFromStart();
            else PlayLayer::resetLevel();
        };
        // A full reset can call resetLevel internally. Arm the new mode only once,
        // after both native calls finish releasing the previous attempt's buttons.
        if (s.resetting) { nativeReset(); return; }
        s.resetting=true;
        bool wasProtected=s.attempt.protectedRun;
        bool fromStart=full || s.restart;
        bool hasCheckpoint=(m_isPracticeMode || m_isPlatformer) &&
            (m_lastSavedCheckpoint || m_activatedCheckpoint || (m_checkpointArray && m_checkpointArray->count()));
        s.loadedCheckpoint=false;
        finishRecording();
        if (s.mode==Mode::search && !s.restart) s.search.finish(s.score,s.scoreTick);
        s.switching=false;
        s.chosenStart.reset();
        auto next=s.restart?s.requested:s.mode;
        if (s.restart || s.mode==Mode::play || s.mode==Mode::search) m_queuedButtons.clear();
        s.mode=s.requested=Mode::off;
        s.restart=false;
        for (int i=0;i<6;++i) if (s.held[i]) sendInput({tick(),i%3+1,false,i<3});
        s.cursor=0; s.finished=false; s.touchedDash={};
        s.score=-std::numeric_limits<double>::infinity(); s.scoreTick=0;
        // Native reset may finalize the old attempt. Keep its save guard until it returns.
        nativeReset();
        if (!m_isPlatformer && m_player1) s.bestRun.start=getCurrentPercent();
        s.resetting=false;
        s.mode=next;
        if (next==Mode::record) s.tape={};
        if (next==Mode::search) s.search.begin(m_isPlatformer);
        s.history.clear(); s.recentInputs.clear(); s.inputCount=0; s.contacts={}; s.firstTick=tick();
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
    void progressHud(bool show,CCSize size) {
        auto& s=run();
        if (!show) {
            if (s.percent) { s.percent->setVisible(false); s.percentBar->setVisible(false); }
            if (m_percentageLabel && s.nativePercentOpacity) m_percentageLabel->setOpacity(*s.nativePercentOpacity);
            s.nativePercentOpacity.reset(); return;
        }
        if (m_percentageLabel) {
            if (!s.nativePercentOpacity) s.nativePercentOpacity=m_percentageLabel->getOpacity();
            m_percentageLabel->setOpacity(0);
        }
        if (!s.percent) {
            s.percent=CCLabelBMFont::create("","bigFont.fnt"); s.percent->setID("hud-percent"_spr);
            m_uiLayer->addChild(s.percent,11);
            s.percentBar=CCDrawNode::create(); m_uiLayer->addChild(s.percentBar,10);
        }
        float p=std::clamp(getCurrentPercent(),0.f,100.f);
        auto& flags=options().flags;
        if (flags[leveltools::classic] && m_levelLength>0) p=std::clamp(100*m_player1->getPositionX()/m_levelLength,0.f,100.f);
        int places=flags[leveltools::precise] ? options().percentPlaces : (m_decimalPercentage ? 2 : 0);
        std::string value=places ? fmt::format("{:.{}f}%",p,places) : fmt::format("{}%",int(p));
        if (flags[leveltools::best]) {
            int record=m_isPracticeMode ? m_level->m_practicePercent : m_level->getNormalPercent();
            value+=fmt::format(" / {}%",record);
        }
        s.percent->setString(value.c_str()); s.percent->setVisible(true);
        float left=size.width*.30f,right=size.width*.755f,y=size.height-6;
        bool native=m_progressBar && m_progressBar->isVisible();
        s.percentBar->setVisible(!native);
        if (native) {
            auto bounds=m_progressBar->getContentSize();
            auto edge=m_uiLayer->convertToNodeSpace(m_progressBar->convertToWorldSpace({bounds.width,bounds.height*.5f}));
            right=edge.x; y=edge.y;
        } else {
            auto* bar=s.percentBar; bar->clear();
            bar->drawSegment({left,y},{right,y},3.1f,{1,1,1,1});
            bar->drawSegment({left,y},{right,y},2.1f,{.07f,.06f,.08f,1});
            if (p>0) bar->drawSegment({left,y},{left+(right-left)*p/100,y},1.6f,{.96f,.94f,1,1});
        }
        if (size.width-right<48) { right=size.width*.72f; y-=11; }
        s.percent->setAnchorPoint({0,.5f});
        s.percent->limitLabelWidth(std::max(1.f,size.width-right-5),.48f,.1f);
        s.percent->setPosition({right+3,y});
    }
    void drawHudLines(std::array<std::string,leveltools::total> const& values,CCSize size) {
        auto& s=run(); auto& o=options();
        bool right=o.labelCorner%2,bottom=o.labelCorner>=2;
        int count=0;
        for (auto row:o.order) if (row.visible && o.flags[row.type] && (row.type==leveltools::indicator || !values[row.type].empty())) ++count;
        float gap=std::min(12.8f,(size.height-18)/std::max(1,count));
        float x=right?size.width-1.5f:1.5f,top=bottom?gap*count+3:size.height-1;
        if (right && !bottom && s.percent && s.percent->isVisible()) top-=14;
        size_t index=0;
        for (auto row:o.order) {
            if (!row.visible || !o.flags[row.type]) continue;
            auto t=row.type; auto const& value=values[t];
            if (t!=leveltools::indicator && value.empty()) continue;
            if (s.lines.size()<=index) s.lines.emplace_back();
            auto& line=s.lines[index]; line.hide();
            float y=top-gap*(index++ + .5f);
            if (t==leveltools::indicator) {
                if (!line.dot) {
                    line.dot=hud::makeCheatIndicator();
                    if (!line.dot) continue;
                    m_uiLayer->addChild(line.dot,11);
                }
                hud::styleCheatIndicator(line.dot,std::min(4.2f,gap*.54f),s.attempt.used!=0);
                line.dot->setPosition({x+(right?-2.6f:2.6f),y});
                line.dot->setVisible(true);
                continue;
            }
            CCNode* node=nullptr;
            if (t==leveltools::customLabel && value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,!?-+/:_()")!=std::string::npos) {
                if (!line.unicode) { line.unicode=CCLabelTTF::create("","Arial",24); m_uiLayer->addChild(line.unicode,11); }
                if (value!=line.unicode->getString()) line.unicode->setString(value.c_str());
                node=line.unicode;
            } else {
                if (!line.text) { line.text=CCLabelBMFont::create("","bigFont.fnt"); m_uiLayer->addChild(line.text,11); }
                if (value!=line.text->getString()) line.text->setString(value.c_str());
                node=line.text;
            }
            node->setVisible(true); node->setAnchorPoint({right?1.f:0.f,.5f}); node->setPosition({x,y});
            node->setScale(std::min(.38f*gap/12.8f,size.width*.65f/std::max(1.f,node->getContentWidth())));
        }
        for (;index<s.lines.size();++index) s.lines[index].hide();
    }
    void updateRunStats() {
        auto& s=run();
        auto const& f=options().flags;
        if (!m_uiLayer || !m_player1) return;
        auto now=WallClock::now();
        using namespace std::chrono;
        if (f[leveltools::fps]) {
            auto dt=CCDirector::get()->getActualDeltaTime();
            if (dt>0 && dt<1) s.frameSeconds=s.frameSeconds>0 ? s.frameSeconds*.9f+.1f*dt : dt;
        }
        if (now-s.lastStatsUpdate<milliseconds(90)) return;
        s.lastStatsUpdate=now;
        auto size=CCDirector::get()->getWinSize();
        progressHud(!f[leveltools::hideStats] && !m_isPlatformer &&
            (f[leveltools::precise] || f[leveltools::classic] || f[leveltools::best]),size);
        if (f[leveltools::hideStats]) { for (auto& line:s.lines) line.hide(); return; }
        std::array<std::string,leveltools::total> values;
        auto append=[&](leveltools::Tool t,std::string value){values[t]=std::move(value);};
        if (f[leveltools::attempts]) append(leveltools::attempts,fmt::format("Attempt {}",m_attempts));
        if (f[leveltools::timer]) append(leveltools::timer,fmt::format("{:.1f}s",std::max(0.,m_attemptTime)));
        if (f[leveltools::noclipHits]) append(leveltools::noclipHits,fmt::format("Hits {}",s.contacts.hits));
        if (f[leveltools::clicks]) append(leveltools::clicks,fmt::format("Inputs {}",s.inputCount));
        if (f[leveltools::gravity]) {
            bool up=m_player1->m_isUpsideDown;
            append(leveltools::gravity,m_player1->m_isSideways ? (up ? "Gravity >" : "Gravity <") : (up ? "Gravity ^" : "Gravity v"));
        }
        if (f[leveltools::fps] && s.frameSeconds>0) append(leveltools::fps,fmt::format("{} FPS",int(std::round(1.f/s.frameSeconds))));
        if (f[leveltools::cps]) {
            while (!s.recentInputs.empty() && now-s.recentInputs.front()>=seconds(1)) s.recentInputs.pop_front();
            append(leveltools::cps,fmt::format("{} CPS",s.recentInputs.size()));
        }
        if (f[leveltools::clock]) {
            auto raw=std::time(nullptr);
            if (auto local=std::localtime(&raw)) append(leveltools::clock,fmt::format("{:02}:{:02}:{:02}",local->tm_hour,local->tm_min,local->tm_sec));
        }
        if (f[leveltools::bestRun] && !m_isPlatformer) {
            auto const& b=s.bestRun;
            append(leveltools::bestRun,b.bestStart<.005f ? fmt::format("Best Run: {:.2f}%",b.bestEnd)
                : fmt::format("Best Run: {:.2f}% - {:.2f}%",b.bestStart,b.bestEnd));
        }
        if (f[leveltools::sessionTime]) {
            auto secs=duration_cast<seconds>(now-sessionStarted).count();
            append(leveltools::sessionTime,fmt::format("{:02}:{:02}:{:02}",secs/3600,secs/60%60,secs%60));
        }
        if (f[leveltools::accuracy] && (s.attempt.used & training::noclip)) {
            auto totalTicks=std::max(tick(),s.firstTick)-s.firstTick+1;
            auto hit=std::min(s.contacts.hitTicks,totalTicks);
            values[leveltools::accuracy]=fmt::format("Accuracy {:.1f}%",100.f*(totalTicks-hit)/totalTicks);
        }
        if (f[leveltools::customLabel]) values[leveltools::customLabel]=options().customText;
        drawHudLines(values,size);
    }
    void updateGravityArrows() {
        if (!m_objectLayer) return;
        std::array players{m_player1,m_player2};
        for (size_t i=0;i<players.size();++i) {
            auto* player=players[i];
            auto& arrow=run().gravityArrows[i];
            bool show=options().flags[leveltools::gravity] && player && !player->m_isDead && player->getParent() &&
                (i==0 || m_gameState.m_isDualMode) && !m_levelEndAnimationStarted;
            if (!show) {
                if (arrow) arrow->setVisible(false);
                continue;
            }
            if (!arrow) {
                arrow=CCSprite::createWithSpriteFrameName("edit_upBtn_001.png");
                if (!arrow) continue;
                m_objectLayer->addChild(arrow,1001);
            }
            auto pos=m_objectLayer->convertToNodeSpace(player->getParent()->convertToWorldSpace(player->getPosition()));
            float sign=player->m_isUpsideDown ? 1.f : -1.f;
            float offset=35.f*player->m_vehicleSize*sign;
            bool sideways=player->m_isSideways;
            arrow->setPosition(pos+CCPoint{sideways ? offset : 0.f,sideways ? 0.f : offset});
            arrow->setRotation(sideways ? 90.f*sign : (sign>0 ? 0.f : 180.f));
            arrow->setScale(.8f*player->m_vehicleSize);
            arrow->setVisible(true);
        }
    }
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        showDebugGeometry(); drawTrail(); playerVisibility(); updateGravityArrows(); updateRunStats();
        applyPlayerAppearance(m_player1);
        if (m_gameState.m_isDualMode) applyPlayerAppearance(m_player2);
        auto& s=run(); auto& f=options().flags;
        bool hide=controls::mayHidePause(f[leveltools::hidePause],f[leveltools::hideV],f[leveltools::inLevel],f[leveltools::openInLevel]);
        if (m_uiLayer && m_uiLayer->m_pauseBtn && (hide || s.pauseHidden)) {
            auto* btn=m_uiLayer->m_pauseBtn;
            if (!s.pauseHidden) s.pauseWasVisible=btn->isVisible();
            btn->setVisible(!hide && s.pauseWasVisible);
            s.pauseHidden=hide;
        }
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
    static bool usableDash(GameObject* ring,PlayerObject* player) {
        return (ring->m_objectType==GameObjectType::DashRing || ring->m_objectType==GameObjectType::GravityDashRing) &&
            !ring->m_isDisabled && !ring->hasBeenActivatedByPlayer(player);
    }
    training::DashContact dashContact(PlayerObject* player) {
        training::DashContact state;
        if (!player || player->m_isDead) return state;
        state.active=player->m_isDashing;
        auto& touched=run().touchedDash[player==m_player2?1:0];
        state.ring=touched;
        touched.reset();
        if (state.ring) return state;
        if (auto* rings=player->m_touchingRings) {
            for (auto* ring:CCArrayExt<GameObject*>(rings)) {
                if (usableDash(ring,player)) {
                    state.ring=ring->m_uniqueID; break;
                }
            }
        }
        return state;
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
            auto p1=dashContact(m_player1);
            training::DashContact p2;
            if (m_gameState.m_isDualMode) {
                p2=dashContact(m_player2);
                if (!m_levelSettings || !m_levelSettings->m_twoPlayerMode) {
                    if (!p1.ring) p1.ring=p2.ring;
                    p1.active|=p2.active;
                    p2={};
                }
            }
            s.search.step(frame,send,p1,p2);
        }
    }
    void destroyPlayer(PlayerObject* player,GameObject* object) {
        auto& s=run();
        mark();
        if (object && object!=m_anticheatSpike && !m_levelEndAnimationStarted) {
            if (s.mode==Mode::search) { retrySearch(); return; }
            if (options().flags[leveltools::noclip]) {
                s.contacts.note(tick());
                return;
            }
        }
        bool alreadyDead=m_playerDied;
        auto end=(!m_isPlatformer && !alreadyDead && m_player1) ? getCurrentPercent() : 0.f;
        PlayLayer::destroyPlayer(player,object);
        if (alreadyDead || !m_playerDied) return;
        if (object!=m_anticheatSpike && !m_isPlatformer) s.bestRun.finish(end);
        finishRecording();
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
        if (!m_isPlatformer) s.bestRun.finish(100.f);
        if (s.mode==Mode::search) {
            saveTape(true,{tick(),s.search.current});
            stopBot();
        }
        finishRecording();
        if (!s.attempt.protectedRun) { PlayLayer::levelComplete(); return; }
        // The native completion routine grants rewards and verifies local levels.
        // Present the native results screen directly for a protected attempt.
        m_hasCompletedLevel=true;
        m_endLayerStars=false; m_orbs=0; m_diamonds=0; m_secretKey=false;
        showEndLayer();
    }
    void onQuit() {
        finishRecording();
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
bool isVenadixAttemptAssisted() {
    auto* run=active();
    return run && run->run().attempt.used!=0;
}
class $modify(VenadixLevelData,GJGameLevel) {
    void savePercentage(int percent,bool practice,int clicks,int attempts,bool valid) {
        if (!protectedLevel(this)) GJGameLevel::savePercentage(percent,practice,clicks,attempts,valid);
    }
    void storeNewLocalScore(int value,int type) {
        if (!protectedLevel(this)) GJGameLevel::storeNewLocalScore(value,type);
    }
    void saveNewScore(int value,int type,int a,int b,int c,std::string data,bool flag) {
        if (!protectedLevel(this)) GJGameLevel::saveNewScore(value,type,a,b,c,data,flag);
    }
};
class $modify(VenadixStats,GameStatsManager) {
    void completedLevel(GJGameLevel* level) {
        if (!protectedLevel(level)) GameStatsManager::completedLevel(level);
    }
};
class $modify(WinterEditorNoclip,LevelEditorLayer) {
    bool ignoreTestDamage() const {
        return m_playbackMode==PlaybackMode::Playing && options().flags[leveltools::noclip];
    }
    void playerTookDamage(PlayerObject* player) {
        if (!ignoreTestDamage()) LevelEditorLayer::playerTookDamage(player);
    }
    void postUpdate(float dt) {
        if (ignoreTestDamage()) {
            // The editor also queues lethal contacts on each player for the end of the physics step.
            for (auto* player : {m_player1,m_player2}) {
                if (player) player->m_maybeIsColliding=false;
            }
        }
        LevelEditorLayer::postUpdate(dt);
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
            if (s.restart) {
                if (s.switching && s.chosenStart) {
                    // GD 2.2091 resets at the selected point and seeks its music, including on a backward switch.
                    auto* start = *s.chosenStart;
                    p->removeAllCheckpoints();
                    p->m_activatedCheckpoint = nullptr;
                    p->m_isTestMode = start != nullptr;
                    s.ownTestFlag = false;
                    p->switchToStartPosObject(start);
                } else {
                    p->resetLevelFromStart();
                }
            }
            p->mark();
            p->updateHUD();
            p->updateQuickStarts();
            p->updateStopRoute();
        }
        if (options().flags[leveltools::gameOnly]) dt*=options().factor();
        GJBaseGameLayer::update(dt);
    }
    void lightningFlash(CCPoint from,CCPoint to,ccColor3B color,float width,float duration,int displacement,bool flash,float opacity) {
        if (static_cast<GJBaseGameLayer*>(active())==this && options().flags[leveltools::noLightning]) return;
        GJBaseGameLayer::lightningFlash(from,to,color,width,duration,displacement,flash,opacity);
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
    void playerTouchedRing(PlayerObject* player,RingObject* ring) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this && p->run().mode==Mode::search &&
            !p->run().restart && player && ring && p->usableDash(ring,player)) {
            // Collision and command processing can occur in different physics substeps.
            p->run().touchedDash[player==p->m_player2?1:0]=ring->m_uniqueID;
        }
        GJBaseGameLayer::playerTouchedRing(player,ring);
    }
    void processCommands(float dt,bool half,bool last) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this && !p->m_isPaused && !p->run().resetting) { p->stepClicker(); p->stepBot(); }
        GJBaseGameLayer::processCommands(dt,half,last);
    }
    void handleButton(bool down,int button,bool p1) {
        auto* p=active();
        if (p && static_cast<GJBaseGameLayer*>(p)==this && button>=1 && button<=3) {
            auto& s=p->run();
            if (s.resetting) { GJBaseGameLayer::handleButton(down,button,p1); return; }
            if (!s.injecting && (s.mode==Mode::play || s.mode==Mode::search)) return;
            if (!s.injecting && p1 && button==1) {
                s.manualJump=down;
                if (down && s.autoJump) { s.autoJump=false; s.held[0]=false; }
            }
            if (down && !s.finished && !s.restart) {
                ++s.inputCount;
                if (!s.injecting && options().flags[leveltools::cps]) {
                    auto now=WallClock::now();
                    while (!s.recentInputs.empty() && now-s.recentInputs.front()>=std::chrono::seconds(1)) s.recentInputs.pop_front();
                    s.recentInputs.push_back(now);
                }
            }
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
class TrainingPanel final : public Popup {
    enum Tab { game, replays };
    int building=-1;
    bool starting=false;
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
        rate->setString(fmt::format("{:.2f}x",o.factor()).c_str());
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
            } else if (pending && options().flags[leveltools::safe]) {
                text="Safe on resume  |  "+training::reasons(pending);
                color={255,206,122};
            } else if (s.attempt.used || pending) {
                text="Auto Safe OFF  |  "+training::reasons(s.attempt.used|pending);
                color={255,160,145};
            } else if (p->m_isPracticeMode) text="Practice Mode";
            else if (p->m_isTestMode) text="Test Mode";
            else text="No WinterMod assists used";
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
        message(!active() ? "Open this panel in a level to train." :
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
        o.setSpeed(o.factor()+static_cast<CCNode*>(node)->getTag()*.05f);
        o.speedOn=true; o.mod->setSavedValue("speed-enabled",true);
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
        if (!p || starting) return;
        if (!p->chooseMode(mode,generated)) {
            message(p->m_hasCompletedLevel ? "Retry the level to start a new attempt." :
                generated ? "Could not open this route." : "Could not start this recording.");
            refresh(); return;
        }
        resumeFromPanel(p);
    }
    void resumeFromPanel(VenadixRun* p) {
        starting=true;
        queueInMainThread([self=WeakRef<TrainingPanel>(this),play=WeakRef<PlayLayer>(p)]{
            auto panel=self.lock(); auto layer=play.lock();
            if (!panel || !panel->isRunning() || !layer || layer.data()!=active()) return;
            auto* scene=CCDirector::get()->getRunningScene();
            auto* pause=scene?scene->getChildByType<PauseLayer>(0):nullptr;
            if (!pause) pause=layer->getChildByType<PauseLayer>(0);
            panel->onClose(nullptr);
            closeVenadixHub();
            if (pause && layer->m_isPaused) pause->onResume(nullptr);
        });
    }
    void onBot(CCObject* node) {
        auto* p=active();
        if (!p || starting) return;
        int action=static_cast<CCNode*>(node)->getTag();
        if (action==0) {
            bool running=p->run().mode!=Mode::off || p->run().requested!=Mode::off;
            p->stopBot();
            if (running) resumeFromPanel(p);
            else { message("Stopped."); refresh(); }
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
    void selectStart(int direction) {
        if (auto* p=active(); p && p->switchStart(direction)) message("Resume to play from this start.");
        refresh();
    }
    void onPreviousStart(CCObject*) { selectStart(-1); }
    void onNextStart(CCObject*) { selectStart(1); }
    void onMods(CCObject*) { openVenadixCatalog(); }
    bool setup(bool replayTab) {
        if (!Popup::init(468,276,"GJ_square05.png")) return false;
        auto screen=CCDirector::get()->getWinSize();
        auto scale=std::min({1.f,(screen.width-22.f)/468.f,(screen.height-18.f)/276.f});
        if (scale<1.f) { m_noElasticity=true; m_mainLayer->setScale(scale); }
        setTitle("WinterMod","goldFont.fnt",.80f,15);
        auto* p=active();
        auto* rail=CCLayerColor::create({24,21,30,240},91,191);
        rail->setPosition({10,34}); m_mainLayer->addChild(rail);
        tabs[game]=button("Training",56,165,93,menu_selector(TrainingPanel::onTab),game);
        tabs[replays]=button("Replays",56,126,93,menu_selector(TrainingPanel::onTab),replays);
        button("My Mods",56,65,93,menu_selector(TrainingPanel::onMods));
        status=label(281,235,.43f);
        hint=label(280,23,.35f);
        building=game;
        clip=button("Noclip: OFF",88,183,151,menu_selector(TrainingPanel::onClip));
        safe=button("Auto Safe: ON",252,183,151,menu_selector(TrainingPanel::onSafe));
        label(82,147,.46f,"Speedhack");
        rate=label(231,147,.5f);
        button("-",167,147,41,menu_selector(TrainingPanel::onRate),-1);
        button("+",297,147,41,menu_selector(TrainingPanel::onRate),1);
        bool starts=p && !p->run().starts.empty();
        start=label(170,112,.43f);
        button("<",44,112,43,menu_selector(TrainingPanel::onPreviousStart),0,starts);
        button(">",296,112,43,menu_selector(TrainingPanel::onNextStart),0,starts);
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
        select(replayTab ? replays : game);
        return true;
    }
public:
    static void open(bool replayTab) {
        auto* popup=new TrainingPanel;
        if (popup->setup(replayTab)) {
            popup->autorelease();
            popup->show();

        }
        else delete popup;
    }
};

}
void openVenadixTraining(bool replays) { TrainingPanel::open(replays); }
void openVenadixPanel() {
    auto* scene=CCDirector::get()->getRunningScene();
    if (!scene || typeinfo_cast<CCTransitionScene*>(scene) || (scene->getChildByID("suite-hub"_spr) || scene->getChildByID("training-panel"_spr))) return;
    if (auto* play=active(); play && play->isRunning() && !play->m_hasCompletedLevel && !play->m_levelEndAnimationStarted && !play->m_isPaused) {
        if (!options().flags[leveltools::openInLevel]) return;
        play->pauseGame(false);
        if (!play->m_isPaused) return;
    }
    openVenadixHub();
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
