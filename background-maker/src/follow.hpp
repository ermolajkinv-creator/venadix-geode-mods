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
inline constexpr float landscapeHeight=10*blockSize, panelHeight=landscapeHeight+blockSize;
inline constexpr float moveInset=3*blockSize, moveHeight=landscapeHeight*.5f;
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

// Lock X copies displacement. Align the artwork once so its center follows P1
// even though the editable Move marker is three blocks left of the sky center.
inline std::string alignPanel(Field field,int art,int layer) {
    return controlRecord(901,field.entry-blockSize,field.origin.y-blockSize,layer,art,
                         ",28,"+std::to_string(-int(moveInset))+",10,0,544,1");
}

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
    records.push_back(alignPanel(field,art,layer));
    records.push_back(playerMove(field,art,layer,time));
    return records;
}
}
