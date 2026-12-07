#pragma once
#include "../auto-decorator/src/style-art.hpp"
#include <Geode/Geode.hpp>
#include "../extensions/winter-loader/src/bridge.hpp"

namespace winter::world {
inline cocos2d::CCSize artSpriteSize(int id) {
    auto name=ObjectToolbox::sharedState()->intKeyToFrame(id);
    auto frame=name?cocos2d::CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name):nullptr;
    return frame?frame->getOriginalSize():cocos2d::CCSize{};
}

// Rectangular faces use one native non-solid panel. Slanted faces use decoration triangles.
inline size_t appendTileArt(std::string& records,styles::Theme const& theme,float left,float bottom,
                            float width,float height,int layer,cocos2d::CCSize triangle,bool cap) {
    auto palette=styles::art::colors(theme);
    int col=int(std::floor((left+width*.5f)/30)),row=int(std::floor((bottom+height*.5f)/30));
    struct Pose {float sx=0,sy=0,angle=0; bool flip=false;};
    size_t count=0;
    static const auto panel=artSpriteSize(3638);
    auto emit=[&](geometry::Polygon points,styles::art::Tone tone,int order) {
        auto hsv=medieval::hsv(palette[tone]);
        if(auto box=styles::art::rectangularFace(points); box && panel.width>0 && panel.height>0) {
            fmt::format_to(std::back_inserter(records),
                "1,3638,2,{:.3f},3,{:.3f},128,{:.5f},129,{:.5f},20,{},24,1,25,{},21,1011,22,1011,41,1,42,1,43,{},44,{};",
                left+width*(box->left+box->right)*.5f,bottom+height*(box->bottom+box->top)*.5f,
                width*(box->right-box->left)/panel.width,height*(box->top-box->bottom)/panel.height,
                layer,order+4,hsv.data(),hsv.data());
            ++count;
            return;
        }
        auto pos=[&](geometry::Point p){return cocos2d::CCPoint{p.x*width,p.y*height};};
        for(size_t i=2;i<points.size();++i)
            for(auto const& [point,pose]:geometry::trianglePieces<Pose>(pos(points[0]),pos(points[i-1]),pos(points[i]),triangle)){
                if(pose.sx*triangle.width<.02f || pose.sy*triangle.height<.02f) continue;
                fmt::format_to(std::back_inserter(records),
                    "1,693,2,{:.3f},3,{:.3f},4,{},6,{:.3f},128,{:.4f},129,{:.4f},20,{},24,1,25,{},21,1011,22,1011,41,1,42,1,43,{},44,{};",
                    left+point.x,bottom+point.y,int(pose.flip),pose.angle,pose.sx,pose.sy,layer,
                    order+4,hsv.data(),hsv.data());
                ++count;
            }
    };
    styles::art::platformTile(theme,col,row,true,emit);
    if(cap) {
        auto edge=styles::art::rim(theme,true);
        emit({{0,1-edge.bevel},{1,1-edge.bevel},{1,1},{0,1}},edge.bevelInk,6);
        emit({{0,1-edge.line},{1,1-edge.line},{1,1},{0,1}},edge.lineInk,7);
    }
    return count;
}
}
