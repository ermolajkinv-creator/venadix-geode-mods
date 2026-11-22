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
    int art,center,loop,relay;
    std::string memberships(bool sky) const {
        std::string ids=std::to_string(art);
        if(sky)ids+="."+std::to_string(center);
        return ids;
    }
};

inline std::string controlRecord(int id,float x,float y,int layer,int target,std::string const& properties) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<"1,"<<id<<",2,"<<std::fixed<<std::setprecision(4)<<x<<",3,"<<y
       <<",36,1,20,"<<layer<<",51,"<<target<<properties<<";";
    return out.str();
}

// The sky sprite is centered in the panel. A native target-mode Move samples
// P1's X directly on each pass, including after reversals or teleports.
inline std::vector<std::string> trackingRecords(float entry,float y,FollowGroups groups,int layer) {
    auto spawn=[](int group){return ",62,1,87,1,57,"+std::to_string(group);};
    return {
        controlRecord(901,entry,y+24,layer,groups.art,",10,0,100,1,101,1,138,1,395,"+
                      std::to_string(groups.center)+",544,1"+spawn(groups.loop)),
        controlRecord(1268,entry,y+36,layer,groups.relay,",63,0.01"+spawn(groups.loop)),
        controlRecord(1268,entry,y+48,layer,groups.loop,",63,0"+spawn(groups.relay))
    };
}

inline std::vector<std::string> followRecords(Field field,FollowGroups groups,int layer) {
    float y=std::max(0.f,field.origin.y-60);
    auto records=trackingRecords(field.entry,y,groups,layer);
    auto add=[&](int id,float x,float dy,int target,std::string const& properties) {
        records.push_back(controlRecord(id,x,y+dy,layer,target,properties));
    };
    if(field.exit) {
        add(1007,-30,0,groups.art,",10,0,35,0");
        add(1007,field.entry,0,groups.art,",10,0,35,1");
        add(1007,*field.exit,0,groups.art,",10,0,35,0");
        add(1049,*field.exit,12,groups.loop,",56,0");
        add(1616,*field.exit,24,groups.loop,"");
    }
    add(1268,field.entry,12,groups.loop,",63,0");
    return records;
}
}
