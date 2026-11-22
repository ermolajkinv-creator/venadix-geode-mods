#include "suite.hpp"
#include "panel.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/CCMotionStreak.hpp>
#include <Geode/modify/HardStreak.hpp>
#include <Geode/modify/GhostTrailEffect.hpp>
#include <Geode/modify/CCScheduler.hpp>

using namespace geode::prelude;
using namespace leveltools;

namespace {
PlayerObject* owner(HardStreak* trail) {
    if (auto* play=PlayLayer::get()) {
        for (auto* p : {play->m_player1,play->m_player2}) if (p && p->m_waveTrail==trail) return p;
    }
    return nullptr;
}
bool livePlayer(PlayerObject* player) {
    auto* p=PlayLayer::get();
    return p && (p->m_player1==player || p->m_player2==player);
}
bool enabled(Tool tool) { return suite::options().flags[tool]; }

struct Tint {
    bool applied=false;
    ccColor3B original{}, last{};
    template<class Node> void apply(Node* node,bool on,ccColor3B color) {
        if (!node || (!on && !applied)) return;
        auto current=node->getColor();
        if (!applied || current!=last) original=current;
        last=on ? color : original;
        if (current!=last) node->setColor(last);
        applied=on;
    }
};
}

class $modify(SuiteEditorUI,EditorUI) {
    struct Fields { bool hidden=false, gridHidden=false, gridWasVisible=true; };
    void apply() {
        auto& f=*m_fields.self();
        if (f.hidden!=enabled(editorClean)) {
            f.hidden=enabled(editorClean);
            showUI(!f.hidden);
        }
        auto* grid=m_editorLayer ? m_editorLayer->m_drawGridLayer : nullptr;
        if (grid && (f.gridHidden || enabled(editorGrid))) {
            if (!f.gridHidden) f.gridWasVisible=grid->isVisible();
            f.gridHidden=enabled(editorGrid);
            grid->setVisible(!f.gridHidden && f.gridWasVisible);
        }
    }
    void showUI(bool show) { EditorUI::showUI(show && !enabled(editorClean)); }
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;
        apply();
        return true;
    }
};
void applyEditorDisplay() {
    if (auto* ui=EditorUI::get()) {
        if (auto* ed=ui->m_editorLayer) {
            auto* gm=GameManager::get();
            ed->updateOptions();
            ed->toggleBackground(!gm->getGameVariable(GameVar::HideBackground));
            if (auto* grid=ed->m_drawGridLayer; grid && grid->getParent())
                grid->getParent()->reorderChild(grid,gm->getGameVariable(GameVar::GridOnTop) ? 1399 : -1599);
            ui->updateObjectInfoLabel();
        }
        static_cast<SuiteEditorUI*>(ui)->apply();
    }
}

class $modify(SuitePlayer,PlayerObject) {
    struct Fields {
        GhostType savedGhost=GhostType::Disabled;
        bool forcedGhost=false;
        bool mainSet=false, secondSet=false, glowSet=false, savedCustom=false;
        ccColor3B savedMain{}, savedSecond{}, savedGlow{};
        Tint motion,ship,dash;
        bool dashHidden=false, dashWasVisible=false;
    };
    void setColor(ccColor3B const& color) {
        if (livePlayer(this) && enabled(primary)) {
            m_fields->mainSet=true; m_fields->savedMain=color;
            PlayerObject::setColor(suite::rgb(suite::options().icon(0,m_isSecondPlayer)));
        } else {
            if (livePlayer(this)) m_fields->mainSet=false;
            PlayerObject::setColor(color);
        }
    }
    void setSecondColor(ccColor3B const& color) {
        if (livePlayer(this) && enabled(secondary)) {
            m_fields->secondSet=true; m_fields->savedSecond=color;
            PlayerObject::setSecondColor(suite::rgb(suite::options().icon(1,m_isSecondPlayer)));
        } else {
            if (livePlayer(this)) m_fields->secondSet=false;
            PlayerObject::setSecondColor(color);
        }
    }
    void toggleGhostEffect(GhostType type) {
        if (livePlayer(this) && (enabled(ghostOn) || enabled(ghostOff))) {
            m_fields->forcedGhost=true; m_fields->savedGhost=type;
            type=enabled(ghostOn)?GhostType::Enabled:GhostType::Disabled;
        }
        PlayerObject::toggleGhostEffect(type);
    }
    void cosmetics() {
        auto& o=suite::options();
        auto& f=*m_fields.self();
        if (enabled(ghostOn) || enabled(ghostOff)) {
            if (!f.forcedGhost) f.savedGhost=m_ghostType;
            f.forcedGhost=true;
            auto type=enabled(ghostOn)?GhostType::Enabled:GhostType::Disabled;
            if (m_ghostType!=type) PlayerObject::toggleGhostEffect(type);
        } else if (f.forcedGhost) {
            f.forcedGhost=false; PlayerObject::toggleGhostEffect(f.savedGhost);
        }
        if (enabled(primary) && (!f.mainSet || m_playerColor1!=suite::rgb(o.icon(0,m_isSecondPlayer)))) {
            if (!f.mainSet) f.savedMain=m_playerColor1;
            f.mainSet=true; PlayerObject::setColor(suite::rgb(o.icon(0,m_isSecondPlayer)));
        } else if (f.mainSet && !enabled(primary)) {
            f.mainSet=false; PlayerObject::setColor(f.savedMain);
        }
        if (enabled(secondary) && (!f.secondSet || m_playerColor2!=suite::rgb(o.icon(1,m_isSecondPlayer)))) {
            if (!f.secondSet) f.savedSecond=m_playerColor2;
            f.secondSet=true; PlayerObject::setSecondColor(suite::rgb(o.icon(1,m_isSecondPlayer)));
        } else if (f.secondSet && !enabled(secondary)) {
            f.secondSet=false; PlayerObject::setSecondColor(f.savedSecond);
        }
        if (enabled(glow) && (!f.glowSet || m_glowColor!=suite::rgb(o.icon(2,m_isSecondPlayer)))) {
            if (!f.glowSet) { f.savedCustom=m_hasCustomGlowColor; f.savedGlow=m_glowColor; }
            f.glowSet=true; enableCustomGlowColor(suite::rgb(o.icon(2,m_isSecondPlayer))); updateGlowColor();
        } else if (f.glowSet && !enabled(glow)) {
            f.glowSet=false;
            if (f.savedCustom) enableCustomGlowColor(f.savedGlow); else disableCustomGlowColor();
            updateGlowColor();
        }
        f.motion.apply(m_regularTrail,enabled(trailColor),suite::rgb(o.icon(3,m_isSecondPlayer)));
        f.ship.apply(m_shipStreak,enabled(trailColor),suite::rgb(o.icon(3,m_isSecondPlayer)));
        if (m_dashFireSprite && (enabled(noDash) || f.dashHidden)) {
            if (!f.dashHidden) f.dashWasVisible=m_dashFireSprite->isVisible();
            f.dashHidden=enabled(noDash);
            if (f.dashHidden) m_dashFireSprite->setVisible(false);
            else m_dashFireSprite->setVisible(m_isDashing && f.dashWasVisible);
        }
        f.dash.apply(m_dashFireSprite,enabled(dashColor),suite::rgb(o.icon(5,m_isSecondPlayer)));
    }
    void playDeathEffect() { if (!(livePlayer(this) && enabled(noDeath))) PlayerObject::playDeathEffect(); }
    void playSpawnEffect() { if (!(livePlayer(this) && enabled(noSpawn))) PlayerObject::playSpawnEffect(); }
    void playSpiderDashEffect(CCPoint from,CCPoint to) {
        if (!(livePlayer(this) && enabled(noSpider))) PlayerObject::playSpiderDashEffect(from,to);
    }
    void spawnPortalCircle(ccColor3B color,float radius) {
        if (!(livePlayer(this) && enabled(noCircles))) PlayerObject::spawnPortalCircle(color,radius);
    }
};

void applyPlayerAppearance(PlayerObject* player) {
    if (player) static_cast<SuitePlayer*>(player)->cosmetics();
}

class $modify(SuiteWave,HardStreak) {
    void updateStroke(float dt) {
        auto* player=owner(this);
        if (!player) { HardStreak::updateStroke(dt); return; }

        auto pulse=m_pulseSize, width=m_waveSize; bool solid=m_isSolid;
        if (enabled(solidWave)) m_isSolid=true;
        if (enabled(waveSize)) m_waveSize*=.5f+.25f*suite::options().waveWidth;
        auto color=getColor();
        if (enabled(noPulse)) m_pulseSize=1.f;
        if (enabled(waveColor)) setColor(suite::rgb(suite::options().icon(4,player->m_isSecondPlayer)));
        HardStreak::updateStroke(dt);
        if (enabled(noWave)) clear();
        m_waveSize=width; m_isSolid=solid; m_pulseSize=pulse;
        if (enabled(waveColor)) setColor(color);
    }
};

// Apply speed once. The gameplay-only path scales GJBaseGameLayer instead of the scheduler.
void updateMusicRate(float factor) {
    static FMOD::ChannelGroup* lastGroup=nullptr;
    static float base=1, applied=1;
    static bool ownsPitch=false;
    if (factor==1.f && !ownsPitch) return;
    auto* engine=FMODAudioEngine::sharedEngine();
    auto* group=engine ? engine->m_backgroundMusicChannel : nullptr;
    if (group!=lastGroup) { lastGroup=group; ownsPitch=false; }
    float current;
    if (!group || group->getPitch(&current)!=FMOD_OK) return;
    if (!ownsPitch || std::abs(current-applied)>.0001f) base=current;
    float target=base*factor;
    if (std::abs(current-target)>.0001f && group->setPitch(target)!=FMOD_OK) return;
    ownsPitch=factor!=1.f;
    applied=target;
}
void updateSongPitch();
class $modify(SuiteMenuClock,CCScheduler) {
    void update(float dt) {
        updateSongPitch();
        auto& o=suite::options();
        float rate=o.factor();
        bool global=!o.flags[gameOnly];
        updateMusicRate(o.flags[speedMusic] && (global || GJBaseGameLayer::get()) ? rate : 1.f);
        if (global) dt*=rate;
        CCScheduler::update(dt);
    }
};

class $modify(SuiteTrails,CCMotionStreak) {
    void draw() {
        if (enabled(noTrail)) {
            if (auto* p=PlayLayer::get()) for (auto* obj : {p->m_player1,p->m_player2})
                if (obj && (this==obj->m_regularTrail || this==obj->m_shipStreak)) return;
        }
        CCMotionStreak::draw();
    }
};

class $modify(SuiteGhostColour,GhostTrailEffect) {
    void trailSnapshot(float dt) {
        auto before=m_color;
        if (m_playerObject && livePlayer(m_playerObject) && enabled(ghostColor))
            m_color=suite::rgb(suite::options().icon(6,m_playerObject->m_isSecondPlayer));
        GhostTrailEffect::trailSnapshot(dt);
        m_color=before;
    }
};

class $modify(SuiteSongDownload,LevelInfoLayer) {
    void checkSong(float) {
        auto* w=m_songWidget;
        if (!enabled(autoSong) || !GameManager::get()->getGameVariable(GameVar::ShownMusicTOS) || !w || w->m_isRobtopSong || !w->m_showDownloadBtn || !w->m_downloadBtn ||
            !w->m_downloadBtn->isVisible() || !w->m_downloadBtn->isEnabled() || !w->m_isNotDownloading) return;
        unschedule(schedule_selector(SuiteSongDownload::checkSong));
        w->onDownload(w->m_downloadBtn);
    }
    bool init(GJGameLevel* level,bool challenge) {
        if (!LevelInfoLayer::init(level,challenge)) return false;
        schedule(schedule_selector(SuiteSongDownload::checkSong),.5f);
        return true;
    }
};

void updateSongPitch() {
    static FMOD::DSP* effect=nullptr;
    static FMOD::ChannelGroup* attached=nullptr;
    static int lastStep=-1;
    auto& o=suite::options();
    bool on=o.flags[pitchShift] && o.semitones!=3;
    if (!on && !effect) return;
    auto* engine=FMODAudioEngine::sharedEngine();
    auto* group=engine->m_backgroundMusicChannel;
    if (effect && (!on || attached!=group)) {
        attached->removeDSP(effect); effect->release();
        effect=nullptr; attached=nullptr; lastStep=-1;
    }
    if (!on || !group || !engine->m_system) return;
    if (!effect) {
        FMOD::DSP* fresh=nullptr;
        if (engine->m_system->createDSPByType(FMOD_DSP_TYPE_PITCHSHIFT,&fresh)!=FMOD_OK) return;
        if (group->addDSP(FMOD_CHANNELCONTROL_DSP_TAIL,fresh)!=FMOD_OK) { fresh->release(); return; }
        attached=group; effect=fresh;
    }
    if (lastStep!=o.semitones &&
        effect->setParameterFloat(FMOD_DSP_PITCHSHIFT_PITCH,std::exp2((o.semitones-3)/6.f))==FMOD_OK)
        lastStep=o.semitones;
}
