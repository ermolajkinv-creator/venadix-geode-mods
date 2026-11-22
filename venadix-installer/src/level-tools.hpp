#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <optional>

namespace leveltools {
enum Tool { noclip, safe, boxes, deathBoxes, trail, starts, precise, classic, best, gravity,
    autoPractice, confirmPractice, confirmRestart, instantRestart, respawn, fastEnd,
    hidePlayer, showPlayer, instantMirror, noMirror, timer, attempts, clicks, noShake, autoClick, noclipHits,
    manualSafe, snow, touches, hidePause, editorClean, editorGrid, noDeath, noSpawn, noSpider,
    noCircles, noWave, noPulse, noTrail, noDash, primary, secondary, glow, trailColor, waveColor,
    dashColor, hideStats, fps, cps, clock, sessionTime, bestRun, drag, hideV, remember, inEditor,
    inLevel, inResults, smooth, speedMusic, gameOnly, openInLevel, enableSearch, enableFaves,
    enableShortcuts,     followEditor, testMusic, gridTop, effectLines, durationLines, objectInfo,
    previewParticles, previewAnimations, hideEditorBg, recordOrder, preciseStarts, smallStep,
    nativeRetry, nativeChecks, songLimit, menuMute, flipPause, fastReset, noOrbPulse, gravityFx,
    ghostOn, ghostOff, solidWave, waveSize, noLightning, ghostColor, customLabel, autoSong,
    pitchShift, indicator, accuracy, total };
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
    {"auto-click","Auto Clicker"},{"noclip-hits","Noclip Hit Counter"},
    {"manual-safe","Safe Mode"},
    {"menu-snow","Menu Snow"},
    {"show-touches","Show Touches"},
    {"hide-pause","Hide Pause Button"},
    {"editor-clean","Hide Editor UI"},
    {"editor-hide-grid","Hide Editor Grid"},
    {"no-death","No Death Effect"},
    {"no-spawn","No Spawn Effect"},
    {"no-spider-dash","No Spider Dash Effect"},
    {"no-portal-circles","No Portal Circles"},
    {"no-wave-trail","No Wave Trail"},
    {"no-wave-pulse","No Wave Pulse"},
    {"no-trail","No Player Trail"},
    {"no-dash-fire","No Dash Fire"},
    {"override-primary","Override Primary"},
    {"override-secondary","Override Secondary"},
    {"override-glow","Override Glow"},
    {"override-trail","Override Trail"},
    {"override-wave","Override Wave Trail"},
    {"override-dash","Override Dash Fire"},
    {"hide-labels","Hide Labels"},
    {"label-fps","FPS Counter"},
    {"label-cps","CPS Counter"},
    {"label-clock","Clock"},
    {"label-session","Session Time"},
    {"label-best-run","Best Run"},
    {"launcher-drag","Allow Dragging",true},
    {"launcher-hidden","Hide Button"},
    {"launcher-remember","Save Position",true},
    {"launcher-editor","Show in Editor",true},
    {"launcher-level","Show in Levels",true},
    {"launcher-results","Show on Endscreen",true},
    {"launcher-smooth","Smooth Move",true},
    {"speed-music","Speedhack Music",true},
    {"speed-game-only","Gameplay Only",true},
    {"open-in-level","Open During Gameplay",true},
    {"menu-search","Search Box",true},
    {"menu-favourites","Favourites Tab",true},
    {"menu-shortcuts","Show Shortcuts",true},
    {"follow-player","Follow Player"},
    {"playtest-music","Playtest Music"},
    {"grid-on-top","Grid on Top"},
    {"trigger-lines","Trigger Lines"},
    {"duration-lines","Duration Lines"},
    {"object-info","Object Info"},
    {"preview-particles","Preview Particles"},
    {"preview-animations","Preview Animations"},
    {"hide-editor-background","Hide Editor Background"},
    {"record-order","Record Order"},
    {"startpos-accuracy","StartPos Accuracy"},
    {"small-grid-step","Small Grid Step"},
    {"auto-retry","Auto Retry"},
    {"auto-checkpoints","Auto Checkpoints"},
    {"no-song-limit","No Song Limit"},
    {"mute-menu-music","Mute Menu Music"},
    {"flip-pause-button","Flip Pause Button"},
    {"fast-practice-reset","Fast Practice Reset"},
    {"no-orb-pulse","No Orb Pulse"},
    {"no-gravity-effect","No Gravity Effect"},
    {"force-ghost-on","Force Ghost On"},
    {"force-ghost-off","Force Ghost Off"},
    {"solid-wave-trail","Solid Wave Trail"},
    {"wave-trail-size","Wave Trail Size"},
    {"no-lightning","No Lightning"},
    {"override-ghost","Override Ghost"},
    {"label-custom","Custom Label"},
    {"auto-song-download","Auto Song Download"},
    {"pitch-shifter","Pitch Shifter"},
    {"label-cheat-indicator","Cheat Indicator"},{"label-accuracy","Noclip Accuracy"},
}};
inline constexpr std::array<int,4> clickRates{3,6,10,15};
inline constexpr std::array<float,5> delays{.25f,.5f,1.f,2.f,3.f};
constexpr Tool exclusive(Tool t) {
    switch (t) {
        case ghostOn: return ghostOff; case ghostOff: return ghostOn;
        case precise: return classic; case classic: return precise;
        case instantRestart: return respawn; case respawn: return instantRestart;
        case hidePlayer: return showPlayer; case showPlayer: return hidePlayer;
        case instantMirror: return noMirror; case noMirror: return instantMirror;
        default: return total;
    }
}
}
