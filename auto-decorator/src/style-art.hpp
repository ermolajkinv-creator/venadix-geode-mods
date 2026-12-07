#pragma once
#include "styles.hpp"
#include "reference-materials.hpp"
#include <cstdint>

namespace styles::art {
using Colors = std::array<unsigned,ToneCount>;

inline Colors colors(Theme const& t) {
    using winter::medieval::blend;
    auto body=t.faceRGB, pigment=t.secondaryRGB, light=t.accentRGB;
    if(t.grid.valid()){
        Colors palette{};
        for(unsigned i=0;i<t.grid.colorCount;++i)palette[WashFirst+i]=t.grid.colors[i];
        palette[Body]=t.grid.colors[0];palette[Plane]=blend(palette[Body],0,18);
        palette[Edge]=blend(palette[Body],t.grid.colors[t.grid.colorCount-1],40);
        palette[Light]=t.grid.colors[t.grid.colorCount-1];
        return palette;
    }
    if(t.world() || t.showcase()) {
        // Canonical colours taken from the look of each reference scene. The
        // nine companion editions keep their own tints in the same tonal roles.
        struct Palette { unsigned base, panel, colour, edge, glint, cool, hot; };
        static constexpr Palette ref[]={
            {0x130e27,0x44326f,0x985ddd,0xcb99ff,0xe8c5ff,0x4998c9,0xc96bcb},
            {0xb2f0e2,0x72cfd5,0xf17fab,0xf7cbdf,0xffe6f0,0x338c99,0xf65e98},
            {0x16161f,0x454451,0x787585,0xb6b8bf,0xe3e6e9,0x747c91,0x988492},
            {0x160b0e,0x501922,0x912028,0xa93837,0xffab7a,0x622632,0xcb382f},
            {0x27070e,0x701220,0xbb1824,0xee3244,0xff7967,0x7d3446,0xf94a37},
            {0x191a20,0x46484e,0x999ba1,0xc1c4c6,0xf4f5f2,0x828997,0xa59c98},
            {0x190f29,0x40274f,0x8333af,0xb87ada,0xffdbff,0xb092db,0xd959dc},
            {0x171219,0x42343a,0xd1549f,0xcf8164,0xffcfb9,0x5ca7ed,0xe04742},
            {0x25090d,0x431319,0x991b23,0xee8d93,0xffcace,0x70262d,0xe22e35},
            {0x1b090b,0x4f1012,0x9c261d,0xffa853,0xffe6be,0x971c26,0xcd4924},
            {0x181b1e,0x596168,0xa2acb0,0xc7d2ca,0xecfff5,0x54c5de,0xdcae50},
            {0x130f1b,0x352736,0xdb357a,0xb595bf,0xe5d6e8,0x2299fe,0xff634c},
            {0x161518,0x434146,0x6a686c,0xa3a1a3,0xe2dfe0,0x87868c,0x878386}
        };
        auto p=ref[t.showcase()?10+int(t.style)-int(Style::MechanicalShowdown):int(t.worldIndex()/10)];
        int mix=t.world() && t.worldIndex()%10 ? 48 : 0;
        auto base=blend(p.base,body,mix);
        Colors palette{base,blend(base,0x080810,64),blend(p.panel,pigment,mix/2),
                blend(p.edge,light,mix),blend(p.colour,pigment,mix),blend(p.glint,light,mix),
                blend(base,0x040209,82),blend(base,p.panel,47),blend(p.cool,pigment,mix),
                blend(p.hot,light,mix),blend(p.glint,0xfffcfa,74),
                blend(base,p.colour,10),blend(base,p.colour,21),blend(base,p.colour,35)};
        palette[Lime]=0x8be354; palette[Aqua]=0x32d4ca; palette[Violet]=0xb86df2; palette[Gold]=0xe4ad45;
        for(int i=0;i<8;++i) palette[WashFirst+i]=blend(base,palette[Pigment],4+4*i);
        return palette;
    }
    Colors palette{};
    palette[Body]=body; palette[Shadow]=blend(body,0x191622,49);
    palette[Plane]=blend(body,light,29); palette[Haze]=blend(body,light,18);
    palette[Edge]=blend(body,light,55); palette[Pigment]=pigment;
    palette[Light]=blend(light,body,14); palette[Recess]=blend(body,0x1b1519,70);
    palette[Cool]=t.skyRGB; palette[Mist]=blend(t.skyRGB,body,31);
    palette[Ember]=blend(0x9b5838,light,21);
    return palette;
}

struct Rim { float bevel,line; Tone bevelInk,lineInk; };
inline Rim rim(Theme const& t,bool upper) {
    if(t.medieval())return upper?Rim{.062f,.020f,Haze,Edge}:Rim{.042f,.017f,Shadow,Plane};
    if(t.world() && t.worldIndex()/10==3)return upper?Rim{.057f,.018f,Plane,Pigment}:Rim{.033f,.016f,Shadow,Plane};
    return upper?Rim{.10f,.038f,Edge,Light}:Rim{.055f,.021f,Plane,Edge};
}
template<class Emit>
void tile(Theme const& t,int64_t col,int64_t row,Emit paint) {
    paint(Polygon{{0,0},{1,0},{1,1},{0,1}},Body,0);
    if(t.grid.valid()){
        int span=int(t.grid.span);int slot=int((col%span+span)%span);
        t.grid.rectangles([&](float x,float y,float u,float v,unsigned c){
            x=std::max(0.f,x*span-slot);u=std::min(1.f,u*span-slot);
            if(x<u)paint(Polygon{{x,y},{u,y},{u,v},{x,v}},static_cast<Tone>(WashFirst+c),2);
        });
        return;
    }
    bool mirror=t.world() && t.worldIndex()%10>=5;
    reference::paint(int(t.worldIndex()),mirror?-col-1:col,row,[&](Polygon p,Tone tone,int z){
        if(mirror){
            for(auto& q:p) q.x=1.f-q.x;
            std::reverse(p.begin(),p.end());
        }
        paint(std::move(p),tone,z);
    });
}

template<class Emit>
void platformTile(Theme const& t,int64_t col,int64_t row,bool singleCourse,Emit emit) {
    if(!singleCourse || !t.medieval()){tile(t,col,row,emit);return;}
    emit(Polygon{{0,0},{1,0},{1,1},{0,1}},Body,0);
    for(auto const& part:reference::compactFacade(t.medievalIndex())[size_t((col%2+2)%2)])
        emit(part.points,part.tone,part.layer);
}

inline Polygon silhouette(bool slope,bool spike){
    if(spike) return {{0,0},{1,0},{.5f,1}};
    if(slope) return {{0,0},{1,0},{1,1}};
    return {{0,0},{1,0},{1,1},{0,1}};
}
// Sample the same material on a stepped platform and spike for the preset picker.
template<class Emit>
void preview(Theme const& t,Emit emit) {
    constexpr int heights[]{2,2,1,1,0,1,2,2};
    auto occupied=[&](Point p) {
        int x=int(std::floor(p.x)),y=int(std::floor(p.y));
        if(x<0 || x>=8 || y<0 || y>=heights[x]+(x==7)) return false;
        auto shape=silhouette(x==2 && y==0,x==7 && y==heights[x]);
        Point local{p.x-x,p.y-y};
        for(size_t i=0;i<shape.size();++i)
            if(geometry::cross(shape[i],shape[(i+1)%shape.size()],local)<0) return false;
        return true;
    };
    for(int col=0;col<8;++col) for(int row=0;row<heights[col]+(col==7);++row) {
        bool spike=col==7 && row==heights[col];
        bool slope=col==2 && row==0;
        auto mask=silhouette(slope,spike);
        std::array<std::vector<std::pair<Polygon,Tone>>,8> layers;
        auto draw=[&](Polygon p,Tone tone,int z) {
            p=geometry::clip(std::move(p),mask);
            if(p.size()<3) return;
            float area=0;
            for(size_t i=2;i<p.size();++i) area+=geometry::cross(p[0],p[i-1],p[i]);
            if(std::abs(area)<.00001f) return;
            for(auto& q:p) {q.x=col+std::clamp(q.x,0.f,1.f); q.y=row+std::clamp(q.y,0.f,1.f);}
            layers[z].emplace_back(std::move(p),tone);
        };
        platformTile(t,col,row,heights[col]==1 && !slope && !spike,draw);
        for(size_t i=0;i<mask.size();++i) {
            auto a=mask[i],b=mask[(i+1)%mask.size()];
            float dx=b.x-a.x,dy=b.y-a.y,len=std::hypot(dx,dy);
            Point inward{-dy/len,dx/len};
            auto midpoint=(a+b)*.5f+Point{float(col),float(row)};
            if(occupied(midpoint+inward*(-.012f))) continue;
            bool upper=dx<-.22f;
            auto edge=rim(t,upper);
            Point bevel=inward*edge.bevel,line=inward*edge.line;
            draw({a,b,b+bevel,a+bevel},edge.bevelInk,6);
            draw({a,b,b+line,a+line},edge.lineInk,7);
        }
        for(auto const& layer:layers)
            for(auto const& [polygon,tone]:layer) emit(polygon,tone);
    }
}

}
