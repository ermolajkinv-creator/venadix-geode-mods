#pragma once
#include "hud.hpp"
#include "control-values.hpp"
#include <Geode/Geode.hpp>

namespace suite {
using leveltools::Tool;
inline constexpr std::array<float,8> presets{.10f,.25f,.30f,.50f,.75f,1.f,1.5f,2.f};
inline constexpr std::array<int,6> palettes{0x332432,0x192738,0x18382f,0x32264b,0x252528,0x473025};
inline constexpr std::array<int,7> iconDefaults{0xff656e,0xffdc80,0x63e4dc,0xfb869c,0x8edfff,0xffb758,0x9cece5};
inline cocos2d::ccColor3B rgb(int c) {
    return {static_cast<unsigned char>(c>>16),static_cast<unsigned char>((c>>8)&255),static_cast<unsigned char>(c&255)};
}
inline int packed(cocos2d::ccColor4B c) { return (int(c.r)<<16)|(int(c.g)<<8)|c.b; }
inline char const* nativeVar(Tool t) {
    switch (t) {
        case leveltools::followEditor: return GameVar::FollowPlayer;
        case leveltools::testMusic: return GameVar::PlaytestMusic;
        case leveltools::gridTop: return GameVar::GridOnTop;
        case leveltools::effectLines: return GameVar::EffectLines;
        case leveltools::durationLines: return GameVar::DurationLines;
        case leveltools::objectInfo: return GameVar::ShowObjectInfo;
        case leveltools::previewParticles: return GameVar::PreviewParticles;
        case leveltools::previewAnimations: return GameVar::PreviewAnimations;
        case leveltools::hideEditorBg: return GameVar::HideBackground;
        case leveltools::recordOrder: return GameVar::RecordOrder;
        case leveltools::preciseStarts: return GameVar::IncreaseStartPosAccuracy;
        case leveltools::smallStep: return GameVar::SmallGridStep;
        case leveltools::nativeRetry: return GameVar::AutoRetry;
        case leveltools::nativeChecks: return GameVar::AutoCheckpoints;
        case leveltools::songLimit: return GameVar::NoSongLimit;
        case leveltools::menuMute: return GameVar::DisableMenuMusic;
        case leveltools::flipPause: return GameVar::FlipPauseButton;
        case leveltools::fastReset: return GameVar::FastReset;
        case leveltools::noOrbPulse: return GameVar::DisableOrbScale;
        case leveltools::gravityFx: return GameVar::DisableGravityEffect;
        default: return nullptr;
    }
}
struct Options {
    geode::Mod* mod=geode::Mod::get();
    std::array<bool,leveltools::total> flags{}, fav{};
    std::array<int,7> colors{}, secondColors{};
    int iconMode=std::clamp(mod->getSavedValue<int>("icon-mode",0),0,2);
    int waveWidth=std::clamp(mod->getSavedValue<int>("wave-size",2),0,4);
    int clickRate=std::clamp(mod->getSavedValue<int>("click-rate-preset",1),0,int(leveltools::clickRates.size()-1));
    int delay=std::clamp(mod->getSavedValue<int>("respawn-preset",1),0,int(leveltools::delays.size()-1));
    int semitones=std::clamp(mod->getSavedValue<int>("song-pitch-step",2),0,6);
    std::array<float,4> customPresets{};
    float speed, buttonScale, uiScale;
    bool speedOn;
    bool russian=mod->getSavedValue<bool>("menu-russian",false);
    bool blur=mod->getSavedValue<bool>("blur-background",false);
    int theme, animation, labelCorner;
    std::array<Tool,hud::metrics.size()> order=hud::metrics;
    std::string customText;
    hud::Profile profile() const { return {order,flags,labelCorner,customText}; }
    void saveLayout() { mod->setSavedValue("hud-layout",hud::encode(profile())); }
    void importLayout(hud::Profile const& p) {
        order=p.order; labelCorner=p.corner; customText=p.text;
        for (auto t:order) set(t,p.on[t]);
        mod->setSavedValue("label-corner",labelCorner); saveLayout();
    }
    Options() {
        for (int i=0;i<4;++i) {
            auto v=mod->getSavedValue<float>("speed-preset-"+std::to_string(i),0);
            if (v>=.1f && v<=3.f) customPresets[i]=v;
        }
        for (int i=0;i<leveltools::total;++i) {
            auto entry=leveltools::entries[i];
            flags[i]=mod->getSavedValue<bool>(entry.key,entry.defaultOn);
            fav[i]=mod->getSavedValue<bool>(std::string("fav-")+entry.key,false);
        }
        for (int i=0;i<7;++i) {
            colors[i]=mod->getSavedValue<int>("icon-rgb-"+std::to_string(i),iconDefaults[i]);
            secondColors[i]=mod->getSavedValue<int>("icon2-rgb-"+std::to_string(i),colors[i]);
        }
        float old=controls::previousSpeed(mod->getSavedValue<int>("speed-index",4));
        speed=std::clamp(mod->getSavedValue<float>("play-speed",old),.1f,3.f);
        speedOn=mod->getSavedValue<bool>("speed-enabled",old!=1);
        buttonScale=std::clamp(mod->getSavedValue<float>("button-scale",1),.65f,1.7f);
        uiScale=std::clamp(mod->getSavedValue<float>("panel-scale",1),.72f,1.f);
        if (auto p=hud::decode(mod->getSavedValue<std::string>("hud-layout",""))) {
            order=p->order; customText=p->text;
        }
        theme=mod->getSavedValue<int>("panel-color",palettes[0]);
        animation=std::clamp(mod->getSavedValue<int>("panel-animation",1),0,6);
        labelCorner=std::clamp(mod->getSavedValue<int>("label-corner",0),0,3);
    }
    int icon(int channel,bool secondPlayer) const {
        if (secondPlayer && iconMode==2) return secondColors[channel];
        if (secondPlayer && iconMode==1 && channel<2) return colors[1-channel];
        return colors[channel];
    }
    bool checked(Tool t) const {
        if (auto key=nativeVar(t)) return GameManager::get()->getGameVariable(key);
        return flags[t];
    }
    void set(Tool tool,bool on) {
        if (auto key=nativeVar(tool)) {
            GameManager::get()->setGameVariable(key,on);
            return;
        }
        flags[tool]=on; mod->setSavedValue(leveltools::entries[tool].key,on);
        auto other=leveltools::exclusive(tool);
        if (on && other!=leveltools::total && flags[other]) set(other,false);
    }
    void star(Tool tool) {
        fav[tool]=!fav[tool];
        mod->setSavedValue(std::string("fav-")+leveltools::entries[tool].key,fav[tool]);
    }
    float factor() const { return speedOn ? speed : 1.f; }
    void setSpeed(float value) {
        speed=std::round(std::clamp(value,.1f,3.f)*100)/100;
        mod->setSavedValue("play-speed",speed);
    }
};
inline Options& options() { static Options instance; return instance; }
}
