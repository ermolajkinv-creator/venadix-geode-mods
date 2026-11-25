#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace styles::prompt {
struct RGB { int r,g,b; };
inline RGB mix(RGB a, RGB b,float t) {
    auto channel=[t](int x,int y){return int(x+(y-x)*t+.5f);};
    return {channel(a.r,b.r),channel(a.g,b.g),channel(a.b,b.b)};
}
struct Recipe {
    RGB from{32,70,195}, to{80,238,221};
    bool vertical=false, gradient=true, stars=false, crystals=false, grid=false;
    int density=2;
    // -1 follows the preset switch, 0 disables, 1 uses soft light, 2 strong.
    int glow=-1;
    std::optional<bool> pulse;
};
inline std::string fold(std::string s) {
    for(size_t i=0;i<s.size();++i) {
        unsigned char c=s[i];
        if(c>='A' && c<='Z') s[i]+=32;
        if(c!=0xd0 || i+1==s.size()) continue;
        unsigned char next=s[i+1];
        if(next==0x81) {s[i+1]=char(0xb5);++i;}
        else if(next>=0x90 && next<=0x9f) {s[i+1]=char(next+32);++i;}
        else if(next>=0xa0 && next<=0xaf) {s[i]=char(0xd1);s[i+1]=char(next-32);++i;}
    }
    for(size_t n=0;(n=s.find("ё",n))!=s.npos;) s.replace(n,2,"е");
    return s;
}
inline std::optional<Recipe> parse(std::string input) {
    auto s=fold(std::move(input));
    auto has=[&](std::initializer_list<std::string_view> words) {
        return std::any_of(words.begin(),words.end(),[&](auto w){return s.find(w)!=s.npos;});
    };
    struct Swatch {std::string_view en,ru; RGB value;};
    static constexpr Swatch swatches[]{
        {"purple","фиолет",{157,69,239}},{"violet","сирен",{166,108,247}},
        {"blue","син",{36,92,233}},{"cyan","голуб",{77,213,253}},
        {"mint","мятн",{101,244,188}},{"teal","бирюз",{25,206,194}},
        {"pink","розов",{246,95,180}},{"orange","оранж",{255,139,49}},
        {"amber","янтар",{245,174,65}},{"yellow","желт",{252,224,92}},
        {"green","зелен",{62,222,117}},{"red","красн",{232,66,74}},
        {"white","бел",{247,251,255}},{"black","черн",{20,17,32}},
        {"gold","золот",{253,197,75}},{"ice","лед",{137,228,255}}
    };
    std::vector<std::pair<size_t,RGB>> colors;
    for(auto sw:swatches) {
        auto pos=std::min(s.find(sw.en),s.find(sw.ru));
        if(pos!=s.npos) colors.emplace_back(pos,sw.value);
    }
    auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
    for(size_t i=0;i+6<s.size();++i) if(s[i]=='#') {
        int v=0;
        for(size_t j=1;j<=6;++j) {
            int d=digit(s[i+j]); if(d<0){v=-1;break;} v=v*16+d;
        }
        if(v>=0 && (i+7==s.size()||digit(s[i+7])<0))
            colors.emplace_back(i,RGB{v>>16,(v>>8)&255,v&255});
    }
    std::stable_sort(colors.begin(),colors.end(),[](auto a,auto b){return a.first<b.first;});
    Recipe r;
    bool winter=has({"winter","зимн","морозн","снеж","frost"});
    bool lava=has({"lava","лавов","магм","magma","огнен"});
    bool sunset=has({"sunset","закат","рассвет","sunrise"});
    bool space=has({"space","cosmic","космос","космич","galaxy","галактик"});
    if(winter) { r.from={41,106,182}; r.to={171,239,251}; }
    else if(lava) { r.from={113,27,46}; r.to={255,151,49}; }
    else if(sunset) { r.from={112,59,166}; r.to={255,157,101}; }
    else if(space) { r.from={30,34,103}; r.to={158,91,221}; }
    if(!colors.empty()) {
        r.from=colors.front().second;
        r.to=colors.size()>1?colors[1].second:mix(r.from,{253,250,255},.55f);
    }
    r.stars=space || has({"star","звезд","космос","space"});
    r.crystals=winter || lava || has({"crystal","кристал","оскол","shard"});
    r.grid=has({"grid","сетк","сеточ","circuit","кибер"});
    r.vertical=has({"vertical","вертик","снизу","сверху","top to bottom","bottom to top"});
    if(has({"сверху","top to bottom","справа налево","right to left"})) std::swap(r.from,r.to);
    if(has({"solid","однотон","без градиента"})) r.gradient=false;
    bool sparse=has({"minimal","sparse","мало","минимал","редк"});
    bool dense=has({"dense","many","много","густ","подроб"});
    if(has({"без звезд","no stars","without stars"})) r.stars=false;
    if(has({"без кристал","no crystals","without crystals"})) r.crystals=false;
    if(has({"без сетки","no grid","without grid"})) r.grid=false;
    r.density=sparse?1:dense?4:2;
    if(has({"glow","глоу","свеч","светящ"})) r.glow=has({"strong","сильн","ярк"})?2:1;
    if(has({"no glow","without glow","без глоу","без свечения"})) r.glow=0;
    if(has({"pulse","пульс"})) r.pulse=!has({"no pulse","без пульс","without pulse"});
    if(colors.empty() && !winter && !lava && !sunset && !space && !r.stars && !r.crystals && !r.grid && r.glow<0 && !r.pulse.has_value() &&
       !sparse && !dense && !r.vertical && r.gradient && !has({"gradient","градиент","horizontal","горизонт"})) return {};
    return r;
}
}
