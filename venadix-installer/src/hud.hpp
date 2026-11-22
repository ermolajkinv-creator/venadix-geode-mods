#pragma once
#include "level-tools.hpp"
#include <sstream>
#include <string>
#include <string_view>

namespace hud {
using leveltools::Tool;
inline constexpr std::array metrics{
    leveltools::indicator,leveltools::fps,leveltools::cps,leveltools::accuracy,leveltools::clock,leveltools::sessionTime,leveltools::attempts,
    leveltools::timer,leveltools::bestRun,leveltools::best,leveltools::precise,leveltools::classic,
    leveltools::clicks,leveltools::noclipHits,leveltools::gravity,leveltools::customLabel
};
struct Profile {
    std::array<Tool,metrics.size()> order=metrics;
    std::array<bool,leveltools::total> on{};
    int corner=0;
    std::string text;
};
inline bool validText(std::string_view text) {
    return text.size()<=192 && std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;});
}
inline std::string encode(Profile const& p) {
    std::ostringstream out;
    out<<"Venadix HUD 1\n"<<p.corner<<'\n'<<p.text<<'\n';
    for (auto t:p.order) out<<leveltools::entries[t].key<<' '<<int(p.on[t])<<'\n';
    return out.str();
}
inline std::optional<Profile> decode(std::string data) {
    if (data.size()>4096) return {};
    data.erase(std::remove(data.begin(),data.end(),'\r'),data.end());
    std::istringstream in(data);
    std::string line;
    Profile p;
    if (!std::getline(in,line) || line!="Venadix HUD 1" || !std::getline(in,line) ||
        line.size()!=1 || line[0]<'0' || line[0]>'3') return {};
    p.corner=line[0]-'0';
    if (!std::getline(in,p.text) || !validText(p.text)) return {};
    std::array<bool,leveltools::total> seen{};
    for (auto& t:p.order) {
        if (!std::getline(in,line)) return {};
        auto space=line.find(' ');
        if (space==std::string::npos || line.size()!=space+2 || (line.back()!='0' && line.back()!='1')) return {};
        auto it=std::find_if(metrics.begin(),metrics.end(),[&](Tool m){return line.substr(0,space)==leveltools::entries[m].key;});
        if (it==metrics.end() || seen[*it]) return {};
        t=*it; seen[t]=true; p.on[t]=line.back()=='1';
    }
    if ((p.on[leveltools::precise] && p.on[leveltools::classic]) || std::getline(in,line)) return {};
    return p;
}
}
