#pragma once
#include "level-tools.hpp"
#include <sstream>
#include <vector>
#include <string>
#include <string_view>

namespace hud {
using leveltools::Tool;
inline constexpr std::array metrics{
    leveltools::indicator,leveltools::fps,leveltools::cps,leveltools::accuracy,leveltools::clock,leveltools::sessionTime,leveltools::attempts,
    leveltools::timer,leveltools::bestRun,leveltools::best,leveltools::precise,leveltools::classic,
    leveltools::clicks,leveltools::noclipHits,leveltools::gravity,leveltools::customLabel
};
struct Row {
    Tool type;
    bool visible=true;
    bool operator==(Row const&) const = default;
};
struct BestRun {
    float start=0, bestStart=0, bestEnd=0;

    void finish(float end) {
        if (end-start>bestEnd-bestStart) {
            bestStart=start;
            bestEnd=end;
        }
    }
};
inline bool progressMetric(Tool t) { return t==leveltools::precise || t==leveltools::classic || t==leveltools::best; }
inline std::vector<Row> referenceRows() {
    using namespace leveltools;
    return {{indicator},{fps},{cps},{leveltools::clock},{bestRun},{cps},{leveltools::clock},{attempts},{sessionTime},{attempts}};
}
struct Profile {
    std::vector<Row> order=referenceRows();
    std::array<bool,leveltools::total> on{};
    int corner=0;
    std::string text;
};
inline Profile referenceProfile() {
    Profile p;
    for (auto row:p.order) p.on[row.type]=true;
    p.on[leveltools::precise]=p.on[leveltools::best]=true;
    return p;
}
inline constexpr size_t maxRows=64;
inline bool validText(std::string_view text) {
    return text.size()<=192 && std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;});
}
inline std::string encode(Profile const& p) {
    std::ostringstream out;
    out<<"Venadix HUD 2\n"<<p.corner<<'\n'<<p.text<<'\n';
    for (auto t:metrics) out<<leveltools::entries[t].key<<' '<<int(p.on[t])<<'\n';
    out<<p.order.size()<<'\n';
    for (auto row:p.order) out<<leveltools::entries[row.type].key<<' '<<int(row.visible)<<'\n';
    return out.str();
}
inline std::optional<Profile> decode(std::string data) {
    if (data.size()>4096) return {};
    data.erase(std::remove(data.begin(),data.end(),'\r'),data.end());
    std::istringstream in(data);
    std::string line;
    Profile p; p.order.clear();
    if (!std::getline(in,line)) return {};
    bool legacy=line=="Venadix HUD 1";
    if ((!legacy && line!="Venadix HUD 2") || !std::getline(in,line) ||
        line.size()!=1 || line[0]<'0' || line[0]>'3') return {};
    p.corner=line[0]-'0';
    if (!std::getline(in,p.text) || !validText(p.text)) return {};
    auto readRow=[&]() -> std::optional<Row> {
        if (!std::getline(in,line)) return {};
        auto space=line.find(' ');
        if (space==std::string::npos || line.size()!=space+2 || (line.back()!='0' && line.back()!='1')) return {};
        auto it=std::find_if(metrics.begin(),metrics.end(),[&](Tool m){return line.substr(0,space)==leveltools::entries[m].key;});
        if (it==metrics.end()) return {};
        return Row{*it,line.back()=='1'};
    };
    std::array<bool,leveltools::total> seen{};
    for (size_t i=0;i<metrics.size();++i) {
        auto row=readRow();
        if (!row || seen[row->type]) return {};
        seen[row->type]=true; p.on[row->type]=row->visible;
        if (legacy && !progressMetric(row->type)) p.order.push_back({row->type});
    }
    if (!legacy) {
        if (!std::getline(in,line) || line.empty() || line.size()>2 ||
            line.find_first_not_of("0123456789")!=std::string::npos) return {};
        auto count=std::stoi(line);
        if (size_t(count)>maxRows) return {};
        for (int i=0;i<count;++i) {
            auto row=readRow();
            if (!row || progressMetric(row->type)) return {};
            p.order.push_back(*row);
        }
    }
    if ((p.on[leveltools::precise] && p.on[leveltools::classic]) || std::getline(in,line)) return {};
    return p;
}
}
