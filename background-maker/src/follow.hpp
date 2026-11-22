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
inline constexpr float blockSize=30.f, panelWidth=18*blockSize;
inline constexpr float landscapeHeight=10*blockSize, previousPanelHeight=landscapeHeight+blockSize;
inline constexpr float panelHeight=previousPanelHeight+blockSize*.5f;
inline constexpr float moveInset=2*blockSize, moveHeight=landscapeHeight*.5f;
struct Field {
    Point origin;
    float entry;
    std::optional<float> exit;
};

inline Field fieldFor(std::optional<Bounds> selection) {
    float entry=selection ? std::max(0.f,selection->left) : 0.f;
    float bottom=selection ? std::max(0.f,(selection->bottom+selection->top-landscapeHeight)*.5f) : 0.f;
    Field field{{entry-panelWidth*.5f+moveInset,bottom},entry,std::nullopt};
    if(selection)field.exit=std::max(entry+panelWidth,selection->right);
    return field;
}

inline std::vector<Piece> panelArt(Theme theme,Palette palette,uint32_t seed,bool pulses) {
    auto art=Scene(theme,palette,seed,panelWidth/480.f,landscapeHeight/240.f).generate(1,pulses);
    for(auto& piece:art)if(piece.depth==0) {
        piece.h=panelHeight;
        piece.y=panelHeight*.5f;
    }
    return art;
}

// Sample opaque foreground at the foot of the panel, above the native ground line.
struct GroundSample {
    Color sky, surface;
    int depth=-1;
    explicit GroundSample(Color skyColor):sky(skyColor),surface(skyColor){}
    bool covers(int z,float dx,float dy,float width,float height,float angle) const {
        return z>depth && std::abs(std::remainder(angle,180.f))<.01f &&
               std::abs(dx)<=width*.5f && std::abs(dy-1.f)<=height*.5f;
    }
    std::array<Color,2> colors() const {
        return {mix(surface,sky,.22f),mix(surface,{0,0,0},.28f)};
    }
};

inline std::array<Color,2> groundColors(std::vector<Piece> const& art) {
    GroundSample sample(art.front().color);
    for(auto const& p:art)if(p.shape==Shape::Box && p.phase<0 &&
        sample.covers(p.depth,p.x-panelWidth*.5f,p.y,p.w,p.h,p.angle)) {
        sample.surface=p.color;
        sample.depth=p.depth;
    }
    return sample.colors();
}

// Store hundredths so the slider label and the serialized GD duration agree.
inline constexpr int defaultMoveTime=50, maxMoveTime=12000;

inline int sliderTime(float value) {
    value=std::clamp(value,0.f,1.f);
    if(value<=.5f)return 5*int(std::lround(value*200));
    return 500+100*int(std::lround((value-.5f)*230));
}

inline float sliderPosition(int time) {
    time=std::clamp(time,0,maxMoveTime);
    return time<=500 ? time/1000.f : .5f+(time-500)/23000.f;
}

inline std::string controlRecord(int id,float x,float y,int layer,int target,std::string const& properties) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<"1,"<<id<<",2,"<<std::fixed<<std::setprecision(4)<<x<<",3,"<<y
       <<",36,1,20,"<<layer<<",51,"<<target<<properties<<";";
    return out.str();
}

// A section uses a temporary RGB pulse per ground channel. The Stop at its
// right edge releases both pulses and exposes the authored ground again.
inline std::vector<std::string> groundRecords(Field field,int layer,std::array<Color,2> colors,int pulseGroup) {
    constexpr std::array channels{1001,1009}; // GD Ground 1 and Ground 2
    std::vector<std::string> records;
    for(size_t i=0;i<channels.size();++i) {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        auto c=colors[i];
        out<<"1,"<<(field.exit?1006:899)<<",2,"<<std::fixed<<std::setprecision(4)<<field.entry
           <<",3,"<<field.origin.y+blockSize*(2+i)<<",20,"<<layer<<",36,1,7,"<<c.r<<",8,"<<c.g<<",9,"<<c.b;
        if(field.exit)
            out<<",51,"<<channels[i]<<",52,0,48,0,45,0,46,99999,47,0,62,1,57,"<<pulseGroup;
        else out<<",23,"<<channels[i]<<",10,0,35,1";
        records.push_back(out.str()+";");
    }
    if(field.exit) {
        records.push_back(controlRecord(1268,field.entry,field.origin.y+4*blockSize,layer,pulseGroup,",63,0"));
        records.push_back(controlRecord(1616,*field.exit,field.origin.y+4*blockSize,layer,pulseGroup,""));
    }
    return records;
}

// A native X lock adds the player's displacement to the starting art position.
inline std::string playerMove(Field field,int art,int layer,int time) {
    time=std::clamp(time,0,maxMoveTime);
    std::ostringstream props;
    props.imbue(std::locale::classic());
    props<<",58,1,143,1,29,0,30,0,10,"<<std::fixed<<std::setprecision(2)<<time/100.;
    return controlRecord(901,field.entry,field.origin.y+moveHeight,layer,art,props.str());
}

inline std::vector<std::string> followRecords(Field field,int art,int layer,int time) {
    std::vector<std::string> records;
    if(field.exit) {
        float y=std::max(0.f,field.origin.y-60);
        records.push_back(controlRecord(1007,-30,y,layer,art,",10,0,35,0"));
        records.push_back(controlRecord(1007,field.entry,y,layer,art,",10,0,35,1"));
        records.push_back(controlRecord(1007,*field.exit,y,layer,art,",10,0,35,0"));
    }
    records.push_back(playerMove(field,art,layer,time));
    return records;
}
}
