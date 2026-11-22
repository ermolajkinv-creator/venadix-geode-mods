#pragma once

#include "scene.hpp"
#include <iomanip>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace background {
// GD saves positions in units of 30 per grid block.
inline constexpr float panelWidth=18*30, panelHeight=10*30;
struct Field {
    Point origin;
    float entry;
    std::optional<float> exit;
};

inline Field fieldFor(std::optional<Bounds> selection) {
    if(!selection)return {{0,0},0,std::nullopt};
    auto b=*selection;
    float left=std::max(0.f,(b.left+b.right-panelWidth)*.5f);
    float entry=std::max(0.f,std::min(b.left,left));
    float bottom=std::max(0.f,(b.bottom+b.top-panelHeight)*.5f);
    return {{entry,bottom},entry,std::max(entry+panelWidth,b.right)};
}

inline std::vector<Piece> panelArt(Theme theme,Palette palette,uint32_t seed,bool pulses) {
    return Scene(theme,palette,seed,panelWidth/480.f,panelHeight/240.f).generate(1,pulses);
}

struct FollowGroups {
    int art,center,loop;
    std::string memberships(bool sky) const {
        std::string ids=std::to_string(art);
        if(sky)ids+="."+std::to_string(center);
        return ids;
    }
};

// The sky is one object exactly at the geometric center. Target mode snaps that
// pivot to P1; player locks then carry every decoration by the same delta.
inline std::vector<std::string> followRecords(Field field,FollowGroups groups,int layer) {
    std::vector<std::string> records;
    float y=std::max(0.f,field.origin.y-60);
    auto add=[&](int id,float x,float dy,int target,std::string const& properties) {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out<<"1,"<<id<<",2,"<<std::fixed<<std::setprecision(4)<<x<<",3,"<<y+dy
           <<",36,1,20,"<<layer<<",51,"<<target<<properties<<";";
        records.push_back(out.str());
    };
    auto spawned=",62,1,87,1,57,"+std::to_string(groups.loop);
    if(field.exit) {
        add(1007,-30,0,groups.art,",10,0,35,0");
        add(1007,field.entry,0,groups.art,",10,0,35,1");
        add(1007,*field.exit,0,groups.art,",10,0,35,0");
        add(1049,*field.exit,12,groups.loop,",56,0");
        add(1616,*field.exit,24,groups.loop,"");
    }
    add(1268,field.entry,12,groups.loop,",63,0");
    // Renew in game time, including when a platformer player stops going right.
    add(901,field.entry,24,groups.art,",10,0,100,1,138,1,395,"+std::to_string(groups.center)+",544,1"+spawned);
    add(901,field.entry,36,groups.art,",10,8,58,1,59,1,143,1,144,1,544,1"+spawned);
    add(1268,field.entry,48,groups.loop,",63,8"+spawned);
    return records;
}
}
