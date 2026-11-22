#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>
namespace controls {
inline constexpr std::array<float,9> oldSpeeds{.25f,.5f,.75f,.9f,1.f,1.25f,1.5f,2.f,3.f};
constexpr float previousSpeed(int index) { return oldSpeeds[std::clamp(index,0,8)]; }
inline std::optional<float> parseSpeed(std::string_view text) {
    if (text.empty() || text.size()>4) return {};
    int whole=0, decimal=0, factor=1;
    bool point=false, digit=false;
    for (char c:text) {
        if (!point && (c=='.' || c==',')) { point=true; continue; }
        if (c<'0' || c>'9') return {};
        digit=true;
        if (!point) whole=whole*10+c-'0';
        else {
            if (factor>=100) return {};
            decimal=decimal*10+c-'0';
            factor*=10;
        }
    }
    float value=whole+float(decimal)/factor;
    if (!digit || value<.1f || value>3.f) return {};
    return value;
}
enum class Screen { Menu,Editor,Game,Pause,Finish };
constexpr bool showLauncher(Screen screen,bool hidden,bool editor,bool levels,bool finish) {
    if (hidden) return false;
    switch (screen) {
        case Screen::Editor: return editor;
        case Screen::Game: return levels;
        case Screen::Finish: return finish;
        default: return true;
    }
}
constexpr bool mayHidePause(bool requested,bool hidden,bool levels,bool opens) {
    return requested && opens && showLauncher(Screen::Game,hidden,true,levels,true);
}
}
