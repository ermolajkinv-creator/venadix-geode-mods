#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace background {

enum class Theme { Alpine, City, Orbit };
enum class Shape { Box, Disc, Rise, Fall };
struct Color {
    int r, g, b;
    bool operator==(Color const&) const = default;
};
struct Palette { Color sky, accent; };
inline constexpr std::array<Palette,3> palettes{{
    {{64, 88, 127}, {255, 182, 119}},
    {{33, 40, 76}, {248, 135, 109}},
    {{28, 25, 61}, {138, 204, 221}}
}};

inline Color mix(Color a, Color b, float t) {
    auto channel = [t](int x, int y) { return int(std::lround(x + (y-x)*t)); };
    return {channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b)};
}

struct Bounds {
    float left, bottom, right, top;
    float width() const { return right-left; }
    float height() const { return top-bottom; }
};
inline Bounds frame(Bounds b, bool wholeLevel) {
    float cx=b.left+b.width()*.5f, cy=b.bottom+b.height()*.5f;
    float w=std::max(510.f,b.width()+(wholeLevel?480.f:0.f));
    float h=std::max(390.f,b.height()+240.f);
    return {cx-w*.5f,cy-h*.5f,cx+w*.5f,cy+h*.5f};
}

struct Piece {
    Shape shape;
    float x, y, w, h; // center and dimensions in the composition
    Color color;
    int depth;
    bool operator==(Piece const&) const = default;
};
inline uint32_t hash(uint32_t seed, uint32_t index) {
    uint32_t x = seed + index * 0x9e3779b9u;
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return x ^ (x >> 16);
}

class Scene {
    Theme theme;
    Palette palette;
    uint32_t seed;
    static constexpr Color ink{8,13,30}, paper{255,246,222};
    static constexpr float tile=480;
    std::vector<Piece> art;

    float noise(unsigned i) const { return float(hash(seed,i)>>8)/16777216.f; }
    void put(Shape s,float left,float bottom,float w,float h,Color c,int depth) {
        if(w>.001f && h>.001f)art.push_back({s,left+w*.5f,bottom+h*.5f,w,h,c,depth});
    }
    void box(float x,float y,float w,float h,Color c,int d) { put(Shape::Box,x,y,w,h,c,d); }
    void disc(float x,float y,float w,float h,Color c,int d) { put(Shape::Disc,x-w*.5f,y-h*.5f,w,h,c,d); }

    void sky(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        // The base is split into tiles so the game can cull it with nearby level objects.
        box(x,0,tile,240,sky,0);
        for(int band=0;band<6;++band) {
            float y=band*24.f;
            box(x,y,tile,24,mix(sky,light,(6-band)*(theme==Theme::Orbit?.023f:.065f)),1);
        }
    }
    void stars(int n,int count) {
        for(int j=0;j<count;++j) {
            unsigned k=8000u+n*193u+j*5u;
            float x=n*tile+10+460*noise(k), y=85+145*noise(k+1);
            float d=.8f+1.8f*noise(k+2);
            auto c=mix(palette.sky,paper,.23f+.55f*noise(k+3));
            disc(x,y,d,d,c,2);
            if(j%11==0) {
                box(x-.55f,y-3,1.1f,6,c,2);
                box(x-2.3f,y-.5f,4.6f,1,c,2);
            }
        }
    }

    void ridge(int n,int segments,float mid,float amp,Color face,Color shade,int depth,bool snow=false) {
        float step=tile/segments;
        auto height=[&](int i) {
            return mid+amp*((i%2?1.f:-1.f)*(.25f+.75f*noise(2750u+depth*103u+i)));
        };
        for(int j=0;j<segments;++j) {
            int i=n*segments+j;
            float x=n*tile+j*step, a=height(i), b=height(i+1);
            bool rises=b>a;
            auto slope=rises?Shape::Rise:Shape::Fall;
            Color side=rises?face:shade;
            float low=std::min(a,b), delta=std::abs(b-a);
            // The two native shapes share the same edge, even across tile boundaries.
            box(x,0,step,low,side,depth);
            put(slope,x,low,step,delta,side,depth);
            if(snow) {
                float cap=.30f;
                put(slope,x+(rises?step*(1-cap):0),low+delta*(1-cap),step*cap,delta*cap,
                    mix(side,paper,rises?.75f:.49f),depth+1);
            }
        }
    }

    void alpine(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        auto k=200u+n*17u;
        if(n%4==0) {
            float sx=x+115+230*noise(k), sy=134+38*noise(k+1);
            disc(sx,sy,55,55,mix(sky,light,.43f),3);
            disc(sx,sy,47,47,mix(light,paper,.45f),4);
        }
        for(int i=0;i<4;++i) {
            float w=22+47*noise(k+i+4);
            box(x+5+noise(k+i+8)*(470-w),146+62*noise(k+i+12),w,1.6f,
                mix(sky,paper,.19f),5);
        }
        ridge(n,6,89,50,mix(sky,light,.48f),mix(sky,light,.35f),6,true);
        ridge(n,8,59,36,mix(sky,ink,.29f),mix(sky,ink,.43f),9);
        ridge(n,10,29,13,mix(sky,ink,.68f),mix(sky,ink,.73f),11);
    }

    void city(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        stars(n,11);
        if(n%3==0) {
            float mx=x+70+320*noise(953u+n);
            disc(mx,169,37,37,mix(sky,light,.75f),3);
        }
        for(int j=0;j<12;++j) {
            unsigned k=33000u+n*153u+j*9u;
            float left=x+j*40, h=52+63*noise(k);
            auto wall=mix(sky,light,.18f+.07f*noise(k+1));
            box(left,0,40,h,wall,4);
            box(left+6,h,17,3+11*noise(k+2),wall,4);
        }
        for(int j=0;j<7;++j) {
            unsigned k=42000u+n*271u+j*31u;
            float cell=tile/7, w=cell*(.68f+.28f*noise(k+22));
            float left=x+j*cell+(cell-w)*.5f, h=38+68*noise(k);
            auto wall=mix(sky,ink,.48f+.30f*noise(k+1));
            box(left,0,w,h,wall,6);
            float roof=noise(k+2);
            if(roof>.68f) {
                // A stepped crown with a lit observation floor and a mast.
                float top=h+12;
                box(left+w*.15f,h,w*.70f,12,wall,6);
                box(left+w*.28f,top,w*.44f,9,wall,6);
                box(left+w*.31f,top+4,w*.38f,1.4f,mix(wall,light,.64f),7);
                box(left+w*.5f,top+9,1.2f,12,wall,6);
                disc(left+w*.5f+.6f,top+21,2.5f,2.5f,light,7);
            } else if(roof>.32f) {
                // Water tank, tapered roof and short legs.
                float tank=left+w*.32f;
                box(tank+2,h,2,6,wall,6);
                box(tank+12,h,2,6,wall,6);
                box(tank,h+6,16,8,wall,6);
                put(Shape::Rise,tank-1,h+14,9,5,wall,6);
                put(Shape::Fall,tank+8,h+14,9,5,wall,6);
            } else {
                box(left+4,h,w*.31f,5,wall,6);
                box(left+w*.68f,h,1.4f,13,wall,6);
                box(left+w*.68f-4,h+10,8,1,wall,6);
            }
            box(left,h-2,w,2,mix(wall,light,.34f),7);
            for(int row=0;row<4;++row)for(int col=0;col<4;++col) {
                float lit=noise(k+4+4*row+col);
                if(lit>.51f && h>12+row*10)box(left+w*(.11f+col*.23f),h-11-row*10,w*.10f,2.6f,mix(wall,light,.34f+.46f*lit),7);
            }
        }
        ridge(n,8,12,5,mix(sky,ink,.83f),mix(sky,ink,.84f),9);
    }

    void orbit(int n) {
        auto [sky,light]=palette;
        stars(n,37);
        unsigned k=71000u+n*43u;
        float cx=n*tile+115+235*noise(k), cy=120+47*noise(k+1);
        float r=24+16*noise(k+2);
        Color lit=mix(light,paper,.18f), body=mix(sky,light,.53f);
        // Nested flat ellipses form the far half of the ring. The near arc crosses the disc.
        bool rings=n%3!=1;
        if(rings) {
            disc(cx,cy,r*3.3f,r*.75f,mix(light,sky,.28f),3);
            disc(cx,cy,r*2.95f,r*.51f,sky,4);
        }
        disc(cx,cy,r*2,r*2,body,5);
        disc(cx,cy+r*.36f,r*1.51f,r*.22f,mix(body,lit,.45f),6);
        disc(cx+r*.17f,cy+r*.62f,r*.86f,r*.12f,mix(body,lit,.70f),6);
        for(int j=0;rings && j<30;++j) {
            float a=(j+.5f)*3.14159265f/30;
            float dx=std::cos(a)*r*1.55f, dy=-std::sin(a)*r*.33f;
            float w=std::max(1.7f,std::sin(a)*r*.167f+1.f);
            disc(cx+dx,cy+dy,w,2.1f,lit,7);
        }
        if(!rings) {
            for(int i=0;i<5;++i) {
                float d=r*(.12f+.13f*noise(k+9+i));
                disc(cx+(.7f*noise(k+15+i)-.4f)*r,cy-(.6f*noise(k+i+23))*r,d,d*.75f,mix(body,sky,.30f),6);
            }
        }
        float mx=cx+(noise(k+3)>.5f?1.f:-1.f)*(r*1.8f+12);
        disc(mx,cy+27,9,9,mix(light,paper,.25f),5);
        ridge(n,8,29,19,mix(sky,light,.22f),mix(sky,light,.15f),9);
        ridge(n,6,12,7,mix(sky,ink,.61f),mix(sky,ink,.68f),11);
    }
public:
    static constexpr int maxPieces=12000;
    static constexpr int maxTiles=maxPieces/40;
    Scene(Theme t,Palette colors,uint32_t variant):theme(t),palette(colors),seed(variant){}
    std::vector<Piece> generate(int tiles) {
        art.clear();
        if(tiles<1 || tiles>maxTiles)return {};
        for(int n=0;n<tiles;++n) {
            sky(n);
            switch(theme) {
                case Theme::Alpine: alpine(n); break;
                case Theme::City: city(n); break;
                case Theme::Orbit: orbit(n); break;
            }
            if(art.size()>maxPieces)return {};
        }
        std::stable_sort(art.begin(),art.end(),[](auto& a,auto& b){return a.depth<b.depth;});
        return std::move(art);
    }
};

inline int tileCount(Bounds b) {
    if(!std::isfinite(b.width()) || !std::isfinite(b.height()) || b.width()<=0 || b.height()<=0)return 0;
    // Preserve the horizontal scale of the landscape as the level gets longer.
    float ratio=b.width()/std::clamp(2.f*b.height(),510.f,1080.f);
    if(ratio>Scene::maxTiles+.49f)return 0;
    return std::max(1,int(std::lround(ratio)));
}
} // namespace background
