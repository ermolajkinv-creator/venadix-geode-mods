#pragma once
#include "follow.hpp"
#include "../../image-importer/src/image.hpp"

namespace background {
inline constexpr int imageMatteDepth = lastDepth + 1;
inline constexpr int imageTileDepth = lastDepth + 2;

inline std::vector<Piece> pictureArt(mosaic::Image image, size_t tileBudget = 1000) {
    if (image.width < 1 || image.height < 1) return {};
    constexpr Color matte{13,17,26};
    for(auto& p:image.pixels) {
        auto blend=[a=p.a](int v,int base) {return uint8_t((v*a+base*(255-a)+127)/255);};
        p={blend(p.r,matte.r),blend(p.g,matte.g),blend(p.b,matte.b),255};
    }
    auto plan=mosaic::plan(image,80,mosaic::Palette::Original,tileBudget);
    if(plan.tiles.empty())return {};
    float scale=std::min(panelWidth/image.width,panelHeight/image.height);
    float width=image.width*scale,height=image.height*scale;
    float dx=width/plan.preview.width,dy=height/plan.preview.height;
    std::vector<Piece> art{{Shape::Box,panelWidth/2,panelHeight/2,panelWidth,panelHeight,matte,imageMatteDepth}};
    for(auto const& t:plan.tiles) {
        auto c=t.color;
        art.push_back({Shape::Box,(panelWidth-width)/2+(t.x+t.width*.5f)*dx,
            (panelHeight-height)/2+(plan.preview.height-t.y-t.height*.5f)*dy,
            t.width*dx,t.height*dy,{c.r,c.g,c.b},imageTileDepth});
    }
    return art;
}
}
