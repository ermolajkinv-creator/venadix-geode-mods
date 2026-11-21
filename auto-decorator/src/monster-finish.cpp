#include "../include/monster-finish.hpp"
#include "accents.hpp"
#include <Geode/Geode.hpp>
#include <Geode/loader/Dispatch.hpp>

using namespace geode::prelude;

namespace {
    void paint(int style, bool tooth, bool focal, bool mirror, editortools::Ink const& ink) {
        auto const& t = styles::themes.at(static_cast<size_t>(style));
        auto light = [&](std::string_view tint) {
            if (tint == t.glow) return .98f;
            if (tint == t.accent) return .82f;
            if (tint == t.secondary) return .51f;
            if (tint == t.face) return .12f;
            return .34f;
        };
        auto line = [&](float x, float y, float u, float v, float w, std::string_view tint, int = 0) {
            ink.stroke(ink.context, x,y,u,v,w,light(tint));
        };
        auto dot = [&](float x, float y, float d, std::string_view tint, int = 0) {
            ink.disc(ink.context, x,y,d,light(tint));
        };
        if (tooth) accents::spike(t,mirror,line,dot);
        else accents::emblem(t,focal,mirror,line,dot);
    }
}

$on_mod(Loaded) {
    geode::Dispatch<editortools::MonsterFinish*>(editortools::monsterFinishEvent).listen(+[](editortools::MonsterFinish* out) {
        auto const& t = styles::resolve(Mod::get()->getSettingValue<std::string>("style"));
        *out = {static_cast<int>(t.style),Mod::get()->getSettingValue<bool>("glow-deco"),paint};
        return ListenerResult::Stop;
    }).leak();
}
