#pragma once
#include "engraving.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace winter::world {
enum class Tool { Route, Caverns, Skyline, Relics, Weather, Waymarks };
inline constexpr std::array titles{"Level Maker","Cave Painter","Skyline","Relic Builder","Weather","Waymarks"};
inline constexpr int chunkWidth=32, lastChunk=999;
enum class Ink { Face, Rim, Light, Accent };
struct Piece {
    int id;
    float x,y,scaleX,scaleY,angle;
    int z;
    unsigned palette;
    Ink ink;
    bool operator==(Piece const&) const = default;
};
struct Options {
    uint32_t seed=12345;
    int first=0, count=2, difficulty=1;
    int palette=-1; // -1 samples the climate map; 0..99 locks the visual preset.
};

inline uint32_t mix(uint32_t x) {
    x ^= x>>16; x *= 0x7feb352du;
    x ^= x>>15; x *= 0x846ca68bu;
    return x ^ (x>>16);
}
inline uint32_t sample(uint32_t seed,int position,uint32_t stream) {
    return mix(seed ^ mix(uint32_t(position)+0x9e3779b9u*stream));
}
// Fixed-point smooth value noise. Every request samples an absolute world coordinate.
inline int noise(uint32_t seed,int x,int period,unsigned stream) {
    x=std::max(0,x);
    int segment=x/period;
    int u=(x%period)*256/period;
    int smooth=u*u*(768-2*u)/65536;
    int a=sample(seed,segment,stream)%256, b=sample(seed,segment+1,stream)%256;
    return (a*(256-smooth)+b*smooth)/256;
}
inline unsigned biome(uint32_t seed,int x) {
    return std::min(4,noise(seed,x,84,3)/52);
}
inline int height(uint32_t seed,int x) {
    int shelf=std::max(0,x)/6;
    auto raw=[&](int i) {
        i=std::max(0,i);
        constexpr int amplitude[]{2,4,6,3,5};
        int hill=(2*noise(seed,i,8,1)+noise(seed,i,5,2))*amplitude[biome(seed,i*6)]/765;
        return std::min(i,hill);
    };
    // Bound the gradient near climate transitions to one rise per six blocks.
    int h=raw(shelf);
    for(int d=1;d<h;++d) h=std::min({h, d+raw(shelf-d), d+raw(shelf+d)});
    return h;
}
inline int rockDensity(uint32_t seed,int x,int row) {
    int band=row/3, u=(row%3)*256/3;
    int a=noise(seed,x,7,41+band), b=noise(seed,x,7,42+band);
    return (a*(256-u)+b*u)/256;
}
inline unsigned palette(Options const& o,int x) {
    constexpr std::array series{1u,7u,0u,6u,9u};
    return o.palette>=0 ? unsigned(o.palette) :
        series[biome(o.seed,x)]*10+unsigned(noise(o.seed,x,42,4)/26);
}
inline bool spike(Options const& o,int x) {
    if (!o.difficulty || x<12) return false;
    int cell=x/12;
    if (x%12!=3+int(sample(o.seed,cell,6)%6)) return false;
    if (o.difficulty==1 && sample(o.seed,cell,7)%3) return false;
    int y=height(o.seed,x);
    return height(o.seed,x-3)==y && height(o.seed,x+3)==y;
}

// Output is in block units. Scenery uses ordinary non-solid decoration objects.
// Each chunk owns the objects whose origin is inside it, including its boundary tiles.
inline std::vector<Piece> generate(Tool tool,Options const& o) {
    std::vector<Piece> out;
    if(o.first<0 || o.first>lastChunk || o.count<1 || o.count>8 ||
       o.first+o.count>lastChunk+1 || o.difficulty<0 || o.difficulty>2 ||
       o.palette< -1 || o.palette>=100) return out;
    for(int x=o.first*chunkWidth;x<(o.first+o.count)*chunkWidth;++x) {
        float surface=float(height(o.seed,x));
        unsigned style=palette(o,x);
        auto put=[&](int id,float dx,float y,float sx,float sy,float angle,int z,Ink ink) {
            out.push_back({id,float(x)+dx,y,sx,sy,angle,z,style,ink});
        };
        auto random=sample(o.seed,x,10);
        switch(tool) {
        case Tool::Route:
            put(1,0,surface,1,1,0,1,Ink::Rim);
            put(3638,0,surface+.05f,.75f,.15f,0,2,Ink::Accent);
            if(x%6==0)
                for(int y=0;y<int(surface);++y) put(1,0,float(y),1,1,0,1,Ink::Face);
            if(x%8==4) {
                engrave(style, true, (x/8)%2,
                    [&](float ax,float ay,float bx,float by,float width,int ink) {
                        auto dx=bx-ax, dy=by-ay;
                        put(3638,(ax+bx)*.5f,surface+(ay+by)*.5f,std::hypot(dx,dy),width,
                            -std::atan2(dy,dx)*180.f/std::numbers::pi_v<float>,3,ink?Ink::Rim:Ink::Accent);
                    },
                    [&](float dx,float dy,float size,int ink) {
                        put(1764,dx,surface+dy,size,size,0,3,ink?Ink::Rim:Ink::Light);
                    });
                auto region=biome(o.seed,x);
                if(region==2 || region==4) put(1764,.25f,surface+.75f,.30f,.58f,18,-2,Ink::Light);
                else put(3638,0,surface-.30f,.45f,.13f,float(int(region)*12),2,Ink::Rim);
            }
            if(spike(o,x)) put(8,0,surface+1,1,1,0,3,Ink::Light);
            break;
        case Tool::Caverns: {
            // Sample absolute columns of a two-dimensional density field. Empty cells
            // form openings; exposed cells above them can carry stalactites.
            for(int row=0; row<6; ++row) {
                if(rockDensity(o.seed,x,row)<120) continue;
                float y=surface+row+.7f;
                put(3638,0,y,1.04f,1.04f,0,-6,Ink::Face);
                if(row==0 || rockDensity(o.seed,x,row-1)<120) {
                    put(3638,0,y-.42f,1.04f,.14f,0,-5,Ink::Rim);
                    if(random%4==0) put(1764,.2f,y-.60f,.25f,.53f,20,-4,Ink::Light);
                }
            }
            break;
        }
        case Tool::Skyline: {
            for(int band=0;band<2;++band) {
                float hill=3.f+float(noise(o.seed,x,19+band*14,22+band))/(band?55:33);
                put(3638,0,hill*.5f,1.08f,hill,0,-12+band,band?Ink::Face:Ink::Rim);
            }
            if(x%9==0) put(1764,0,9.f+float(random%5),.30f,.30f,0,-13,Ink::Accent);
            break;
        }
        case Tool::Relics: {
            int cell=x/12, offset=x%12;
            int width=4+sample(o.seed,cell,30)%4;
            int start=2+int(sample(o.seed,cell,31)%2);
            int foot=height(o.seed,cell*12+start);
            float top=foot+3.f+float(sample(o.seed,cell,32)%3);
            if(offset==start || offset==start+width) {
                put(3638,0,(top+foot)*.5f,.52f,top-foot,0,-3,Ink::Rim);
                put(1764,0,top+.3f,.62f,.62f,45,-2,Ink::Accent);
            }
            if(offset>=start && offset<=start+width)
                put(3638,0,top,1.04f,.35f,0,-2,Ink::Face);
            break;
        }
        case Tool::Weather: {
            int climate=biome(o.seed,x);
            float altitude=surface+2+float(random%700)/100;
            if(climate<2) put(3638,0,altitude,.06f,.54f,-21,-7,Ink::Accent);
            else if(climate<4) put(1764,0,altitude,.16f,.16f,float(random%90),-7,Ink::Light);
            else put(3638,0,altitude,.10f,.26f,24,-7,Ink::Rim);
            break;
        }
        case Tool::Waymarks: {
            // Gold cap at each chunk entrance; ticks encode its low five index bits.
            if(x%chunkWidth==0 || x%chunkWidth==16) {
                bool major=x%chunkWidth==0;
                float high=major?2.3f:1.3f;
                put(3638,0,surface+high*.5f,.12f,high,0,-2,Ink::Rim);
                put(1764,0,surface+high,.38f,.38f,45,-1,Ink::Light);
                if(major) for(int bit=0;bit<5;++bit) {
                    bool set=((x/chunkWidth)>>bit)&1;
                    put(3638,.24f,surface+.56f+.26f*bit,set?.42f:.15f,.08f,0,-1,set?Ink::Light:Ink::Face);
                }
            }
            break;
        }
        }
    }
    return out;
}
}
