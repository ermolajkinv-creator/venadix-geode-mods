#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <optional>

namespace leveltools {
enum Tool { noclip, safe, boxes, deathBoxes, trail, starts, precise, classic, best, gravity,
    autoPractice, confirmPractice, confirmRestart, instantRestart, respawn, fastEnd,
    hidePlayer, showPlayer, instantMirror, noMirror, timer, attempts, clicks, noShake, autoClick, noclipHits, total };
struct Entry { char const* key; char const* title; bool defaultOn=false; };
inline constexpr std::array<Entry,total> entries{{
    {"noclip","Noclip"},{"auto-safe","Auto Safe Mode",true},
    {"show-hitboxes","Show Hitboxes"},{"death-hitboxes","Hitboxes on Death"},
    {"hitbox-trail","Hitbox Trail"},{"quick-starts","StartPos Switcher",true},
    {"precise-percent","Accurate Percentage"},{"classic-percent","Classic Percentage"},
    {"best-percent","Best Percentage"},{"gravity-arrow","Gravity Arrow"},
    {"auto-practice","Auto Practice"},{"confirm-practice","Confirm Practice"},
    {"confirm-restart","Confirm Restart"},{"instant-restart","Instant Restart"},
    {"custom-respawn","Custom Respawn"},{"fast-end","Fast Endscreen"},
    {"hide-player","Force Hide Player"},{"show-player","Force Show Player"},
    {"instant-mirror","Instant Mirror Portal"},{"no-mirror","No Mirror Portal"},
    {"run-timer","Run Timer"},{"attempt-counter","Attempt Counter"},
    {"input-counter","Input Counter"},{"no-shake","No Camera Shake"},
    {"auto-click","Auto Clicker"},{"noclip-hits","Noclip Hit Counter"}
}};
inline constexpr std::array<int,4> clickRates{3,6,10,15};
inline constexpr std::array<float,5> delays{.25f,.5f,1.f,2.f,3.f};
constexpr Tool exclusive(Tool t) {
    switch (t) {
        case precise: return classic; case classic: return precise;
        case instantRestart: return respawn; case respawn: return instantRestart;
        case hidePlayer: return showPlayer; case showPlayer: return hidePlayer;
        case instantMirror: return noMirror; case noMirror: return instantMirror;
        default: return total;
    }
}
inline constexpr int columns=2;
inline constexpr float listWidth=340,rowHeight=28,listHeight=178;
inline constexpr float contentHeight=((total+1)/columns)*rowHeight;
inline std::optional<Tool> toolAt(float x,float y) {
    if (!(x>=0 && x<listWidth && y>0 && y<=contentHeight)) return {};
    int index=int((contentHeight-y)/rowHeight)*columns+int(x/(listWidth/columns));
    if (index>=total) return {};
    return static_cast<Tool>(index);
}
}
