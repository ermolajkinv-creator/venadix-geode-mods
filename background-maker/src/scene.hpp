#pragma once

#include "../../structure-library/polygon.hpp"
#include "../../auto-decorator/src/accents.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace background {

enum class Theme { Alpine, City, Orbit, Inferno, Aurora, Abyss, Winter };
inline constexpr std::array names{"Alpine","City","Orbit","Solar Inferno","Aurora","Abyss","Winter"};
enum class Shape { Box, Disc, Rise, Fall, Wash, Halo, Flare, Peak };
inline constexpr std::array nativeIDs{3638,3637,693,693,503,3828,3969,3628};
inline constexpr int lastDepth=22;
using geometry::Point;
struct Color {
    int r, g, b;
    bool operator==(Color const&) const = default;
};
struct Palette { Color sky, accent; };
inline constexpr std::array<Palette,names.size()> palettes{{
    {{64, 88, 127}, {255, 182, 119}},
    {{33, 40, 76}, {248, 135, 109}},
    {{28, 25, 61}, {138, 204, 221}},
    {{48, 13, 37}, {255, 107, 43}},
    {{20, 39, 66}, {113, 236, 184}},
    {{10, 40, 68}, {85, 211, 235}},
    {{24, 49, 84}, {138, 224, 255}}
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
struct Piece {
    Shape shape;
    float x, y, w, h; // center and dimensions in the composition
    Color color;
    int depth;
    float angle=0; // clockwise, as stored in the level
    int phase=-1;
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
    float scaleX,scaleY;
    static constexpr Color ink{8,13,30}, paper{255,246,222};
    static constexpr float tile=480;
    std::vector<Piece> art;

    float noise(unsigned i) const { return float(hash(seed,i)>>8)/16777216.f; }
    void put(Shape s,float left,float bottom,float w,float h,Color c,int depth) {
        if(w>.001f && h>.001f)art.push_back({s,(left+w*.5f)*scaleX,(bottom+h*.5f)*scaleY,w*scaleX,h*scaleY,c,depth});
    }
    void box(float x,float y,float w,float h,Color c,int d) { put(Shape::Box,x,y,w,h,c,d); }
    void disc(float x,float y,float w,float h,Color c,int d) { put(Shape::Disc,x-w*.5f,y-h*.5f,w,h,c,d); }

    void halo(float x,float y,float w,float h,Color c,int d) {put(Shape::Halo,x-w/2,y-h/2,w,h,c,d);}
    void wash(float x,float y,float w,float h,Color c,int d) {put(Shape::Wash,x,y,w,h,c,d);}
    void stroke(Point a,Point b,float thickness,Color c,int d) {
        float dx=(b.x-a.x)*scaleX,dy=(b.y-a.y)*scaleY,len=std::hypot(dx,dy);
        if(len<.01f)return;
        float width=thickness*std::hypot(b.x-a.x,b.y-a.y)*scaleX*scaleY/len;
        art.push_back({Shape::Box,(a.x+b.x)*.5f*scaleX,(a.y+b.y)*.5f*scaleY,len,width,c,d,
                       -std::atan2(dy,dx)*180.f/std::numbers::pi_v<float>});
    }
    void facet(Point a,Point b,Point c,Color color,int d) {
        struct Pose {float sx,sy,angle;bool flipX;};
        struct Size {float width,height;};
        auto scaled=[&](Point p)->Point {return {p.x*scaleX,p.y*scaleY};};
        // Split after sizing the panorama so ridges still meet on tall or wide selections.
        for(auto [p,pose]:geometry::trianglePieces<Pose>(scaled(a),scaled(b),scaled(c),Size{1,1})) {
            if(pose.sx>.01f && pose.sy>.01f)
                art.push_back({pose.flipX?Shape::Fall:Shape::Rise,p.x,p.y,pose.sx,pose.sy,color,d,pose.angle});
        }
    }
    void plateMark(float x,float y,float size,styles::Style style,Color metal,Color light,int depth) {
        auto const& t=styles::themes[static_cast<size_t>(style)];
        auto tint=[&](std::string_view v) {return v==t.accent || v==t.glow?light:v==t.secondary?mix(metal,light,.48f):metal;};
        auto line=[&](float ax,float ay,float bx,float by,float w,std::string_view v,int z=0) {
            stroke({x+ax*size,y+ay*size},{x+bx*size,y+by*size},w*size,tint(v),depth+z);
        };
        auto dot=[&](float px,float py,float diam,std::string_view v,int z=0) {
            disc(x+px*size,y+py*size,diam*size,diam*size,tint(v),depth+z);
        };
        accents::emblem(t,true,false,line,dot);
    }
    void sky(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        box(x,0,tile,240,sky,0);
        wash(x,0,tile,225,mix(sky,light,theme==Theme::Orbit?.36f:.88f),1);
    }
    void stars(int n,int count) {
        for(int j=0;j<count;++j) {
            unsigned k=8000u+n*193u+j*5u;
            float x=n*tile+10+460*noise(k), y=85+145*noise(k+1);
            float d=.8f+1.8f*noise(k+2);
            auto c=mix(palette.sky,paper,.23f+.55f*noise(k+3));
            disc(x,y,d,d,c,2);
            if(j%11==0) {
                halo(x,y,15,15,c,2);
                put(Shape::Flare,x-4,y-4,8,8,mix(c,paper,.18f),2);
            }
        }
    }

    void ridge(int n,int segments,float mid,float amp,Color face,Color shade,int depth) {
        float step=tile/segments;
        auto height=[&](int i) {
            float jag=.23f+.77f*noise(2750u+depth*103u+i);
            return mid+amp*(.58f*std::sin(i*1.16f+depth)+.42f*(i%2?jag:-jag));
        };
        auto knot=[&](int i) {
            return step*(i+(i%segments ? .34f*(noise(960u+depth*71u+i)-.5f) : 0.f));
        };
        for(int j=0;j<segments;++j) {
            int i=n*segments+j;
            float x=knot(i), width=knot(i+1)-x, a=height(i), b=height(i+1);
            bool rises=b>a;
            auto slope=rises?Shape::Rise:Shape::Fall;
            Color side=rises?face:shade;
            float low=std::min(a,b), delta=std::abs(b-a);
            // The two native shapes share the same edge, even across tile boundaries.
            box(x,0,width,low,side,depth);
            put(slope,x,low,width,delta,side,depth);

        }
    }

    // Profile points are ridgelines and saddles. The rock folds and snow follow
    // those same points so shuffling the silhouette also reshapes its material.
    void massif(float x,float y,float w,float h,int profile,uint32_t k) {
        static constexpr std::array<std::array<Point,9>,3> profiles{{
            {{{0,0},{.16f,.18f},{.28f,.54f},{.40f,.65f},{.52f,1},{.58f,.70f},{.69f,.48f},{.82f,.31f},{1,0}}},
            {{{0,0},{.14f,.29f},{.30f,.84f},{.42f,.60f},{.59f,.92f},{.68f,.81f},{.77f,.48f},{.90f,.23f},{1,0}}},
            {{{0,0},{.09f,.19f},{.22f,.37f},{.31f,.81f},{.48f,.83f},{.61f,.97f},{.70f,.54f},{.82f,.46f},{1,0}}}
        }};
        auto [sky,light]=palette;
        auto rock=mix(sky,light,.45f),cool=mix(sky,ink,.33f);
        auto glacier=mix(paper,light,.21f);
        auto pts=profiles[profile];
        bool mirror=noise(k+13)>.5f;
        for(size_t j=0;j<pts.size();++j) {
            auto& p=pts[j];
            if(j!=0 && j!=pts.size()-1) {
                p.x+=(noise(k+j)-.5f)*.045f;
                p.y+=(noise(k+20+j)-.5f)*.12f;
            }
            p={x+w*(mirror?1-p.x:p.x),y+h*p.y};
        }
        if(mirror)std::reverse(pts.begin(),pts.end());
        for(size_t j=0;j+1<pts.size();++j) {
            auto a=pts[j],b=pts[j+1];
            float low=std::min(a.y,b.y);
            box(a.x,y,b.x-a.x,low-y,rock,7);
            put(b.y>a.y?Shape::Rise:Shape::Fall,a.x,low,b.x-a.x,std::abs(b.y-a.y),rock,7);
            if(a.y>y+h*.30f && b.y>y+h*.30f) {
                bool down=a.y>b.y;
                Point foot{(a.x+b.x)*.5f+w*(down?.052f:-.043f),y+h*(.04f+.18f*noise(k+j+32))};
                auto plane=down?cool:mix(rock,cool,.22f+.27f*noise(k+j+47));
                facet(a,b,foot,plane,8);
                // Fine parallel fractures are confined to the plane, below its snow line.
                for(int cut=0;cut<3;++cut) {
                    float u=.22f+cut*.18f;
                    Point seam=a*(1-u)+b*u, low=seam*.36f+foot*.64f;
                    Point high=seam*.64f+foot*.36f;
                    stroke(high,low,1.4f,mix(plane,cool,down?.50f:.70f),9);
                    if(cut==1)stroke(high,high*.60f+low*.40f,.75f,mix(plane,paper,.33f),10);
                }
                if(down) {
                    Point ledge=a*.42f+foot*.58f;
                    facet(b,ledge,foot,mix(plane,sky,.48f),9);
                    stroke(b*.57f+ledge*.43f,b*.30f+ledge*.70f,1.1f,mix(plane,paper,.30f),9);
                }
            }
            auto highest=a.y>b.y?a:b, next=a.y>b.y?b:a;
            if(highest.y<y+.71f*h)continue;
            float melt=.67f+.16f*noise(k+52+j);
            Point edge=highest*(1-melt)+next*melt;
            Point snowTip{highest.x+(next.x-highest.x)*.29f,highest.y-h*(.12f+.19f*noise(k+65+j))};
            auto snow=a.y>b.y?mix(glacier,sky,.39f):glacier;
            facet(highest,edge,snowTip,snow,10);
            Point run{edge.x+(snowTip.x-edge.x)*.41f,edge.y-h*(.05f+.12f*noise(k+80+j))};
            facet(edge,snowTip,run,mix(snow,rock,.17f),10);
        }
    }

    void ledge(float x,float w,float h,uint32_t k,bool lunar) {
        auto [sky,light]=palette;
        auto stone=mix(sky,ink,.49f), shadow=mix(stone,ink,.62f);
        // A fractured outcrop. Each seam follows the same shear and ends at a different fault.
        auto at=[&](float u,float v)->Point {return {x+w*u,h*v};};
        auto cap=mix(stone,lunar?light:paper,lunar?.28f:.34f);
        Point a=at(.02f,0),b=at(.19f,.61f),c=at(.33f,.69f),d=at(.45f,1),
              e=at(.67f,.86f),f=at(.79f,.56f),g=at(.98f,.10f),bottom=at(.67f,0);
        for(auto const& tri:std::array{std::array{a,b,c},std::array{a,c,d},std::array{a,d,bottom},
                                       std::array{d,e,bottom},std::array{e,f,bottom},std::array{f,g,bottom}})
            facet(tri[0],tri[1],tri[2],stone,18);
        facet(d,e,bottom,shadow,19);facet(d,at(.58f,.61f),bottom,mix(shadow,stone,.49f),19);
        facet(c,d,at(.25f,.37f),cap,19);
        facet(d,e,at(.60f,.78f),mix(stone,cap,.73f),19);
        for(int j=0;j<3;++j) {
            float v=.13f+j*.115f,end=.61f+.10f*noise(k+j);
            auto color=mix(stone,light,.14f+.08f*(j%2));
            stroke(at(.22f+j*.041f,v),at(.38f,v+.11f),1.6f,color,20);
            stroke(at(.38f,v+.11f),at(end,v+.055f),1.6f,color,20);
        }
        stroke(at(.57f,.76f),at(.54f,.59f),1.7f,shadow,20);
        stroke(at(.54f,.59f),at(.59f,.47f),1.4f,shadow,20);
        stroke(at(.59f,.47f),at(.58f,.30f),1.f,shadow,20);
        stroke(at(.62f,.78f),at(.67f,.76f),1.f,cap,21);
    }

    void spruce(float x,float y,float h,Color c,int depth) {
        float w=h*.50f;
        box(x-w*.035f,y,w*.07f,h*.38f,c,depth);
        for(int i=0;i<3;++i) {
            float size=w*(1-i*.22f);
            put(Shape::Peak,x-size*.5f,y+h*(.17f+i*.27f),size,h*(.58f-i*.045f),c,depth);
        }
    }

    void winter(int n) {
        auto [sky,ice] = palette;
        const float x = n*tile;
        const unsigned k = 1500u + n*83u;
        stars(n,21);
        if (n%3 == 0) {
            float moon = x + 120 + 200*noise(k);
            halo(moon,182,88,88,mix(sky,ice,.50f),3);
            disc(moon,182,26,26,mix(ice,{248,253,255},.62f),4);
        }
        ridge(n,9,103,34,mix(sky,ice,.30f),mix(sky,ice,.24f),5);
        for (int j=0;j<3;++j) {
            const float left=x+8+j*155, peak=left+50+38*noise(k+1+j);
            const float tip=109+43*noise(k+7+j);
            Point summit{peak,tip}, saddle{peak+6,58};
            facet({left,58},summit,saddle,mix(sky,ice,.58f),6);
            facet(summit,{left+145,58},saddle,mix(sky,ice,.32f),6);
            facet(summit,{peak+(left-peak)*.32f,tip+(58-tip)*.32f},
                  {peak+2,tip-15},mix(ice,{241,250,255},.63f),7);
        }
        ridge(n,8,53,13,mix(sky,ink,.18f),mix(sky,ink,.28f),9);
        box(x,0,tile,36,mix(sky,ice,.33f),11);
        for (int j=0;j<17;++j) {
            float px=x+14+450*noise(k+12+j), y=22+5*noise(k+35+j);
            spruce(px,y,19+17*noise(k+55+j),mix(sky,ink,.61f),12);
        }
        for (int j=0;j<9;++j) {
            float px=x+9+420*noise(k+81+j), y=5+14*noise(k+96+j);
            box(px,y,8+20*noise(k+111+j),.9f,mix(sky,ice,.64f),15);
        }
    }

    void alpine(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        uint32_t k=200u+n*83u;
        if(n%4==0) {
            float sx=x+85+260*noise(k),sy=142+33*noise(k+1);
            halo(sx,sy,142,124,mix(sky,light,.82f),2);
            disc(sx,sy,40,40,mix(light,paper,.78f),3);
        }
        // A thin bank of valley mist and darker mountain silhouettes behind the snow.
        ridge(n,8,83,25,mix(sky,paper,.20f),mix(sky,paper,.16f),4);
        wash(x,55,tile,49,mix(sky,light,.56f),5);
        float split=.39f+.15f*noise(k+2);
        int profile=(int(hash(seed,77)%3)+n)%3;
        massif(x+5,37,tile*(split+.10f),81+40*noise(k+5),profile,k+92);
        massif(x+tile*split,37,tile*(1-split)-4,110+42*noise(k+6),(profile+1+int(noise(k+7)>.55f))%3,k+116);
        ridge(n,6,49,18,mix(sky,ink,.31f),mix(sky,ink,.37f),11);
        for(int grove=0;grove<3;++grove) {
            float start=x+12+grove*151+15*noise(k+21+grove);
            int count=3+int(4*noise(k+18+grove));
            for(int i=0;i<count;++i) {
                float h=14+22*noise(k+30+grove*8+i);
                spruce(start+i*9.f,28+6*noise(k+59+i),h,mix(sky,ink,.50f+.14f*noise(k+64+i)),13);
            }
        }
        ridge(n,8,22,9,mix(sky,ink,.70f),mix(sky,ink,.75f),14);
        if(n%3!=1) {
            float px=x+61+252*noise(k+50);
            ledge(px,97+42*noise(k+57),34+10*noise(k+60),k+64,false);
        }
        // One alpine cableway spans a valley; the neighboring screen can breathe.
        if(n%3==0) {
            float a=x+29+31*noise(k+8), b=x+347+53*noise(k+10);
            auto steel=mix(sky,ink,.74f), edge=mix(sky,paper,.32f);
            auto path=[&](float t)->Point {return {a+(b-a)*t,69+23*t-31*t*(1-t)};};
            for(float end:{0.f,1.f}) {
                auto p=path(end);
                stroke({p.x-5,20},p,2.2f,steel,15);stroke({p.x+5,20},p,2.0f,steel,15);
                box(p.x-5,p.y-1,10,2,edge,16);
            }
            for(int i=0;i<5;++i)stroke(path(i*.2f),path((i+1)*.2f),1.1f,steel,16);
            auto p=path(.35f+.32f*noise(k+3));
            box(p.x-.7f,p.y-5,1.4f,5,steel,16);
            box(p.x-8,p.y-15,16,10,steel,17);
            box(p.x-7,p.y-14,14,3.6f,light,18);
            for(int i=0;i<3;++i)box(p.x-6+i*4.4f,p.y-10,3.5f,3.5f,edge,18);
        }
    }

    // Shopfronts, dark returns and individual lit floors read differently at play zoom.
    void facade(float x,float base,float w,float h,uint32_t key,int kind,int layer) {
        auto [sky,light]=palette;
        auto wall=mix(sky,ink,.32f+.22f*noise(key)), shade=mix(wall,ink,.60f);
        auto metal=mix(wall,sky,.65f), glass=mix(sky,light,.24f);
        float roof=base+h, face=w*.79f;
        box(x,base,w,h,wall,layer+7);
        box(x+face,base,w-face,h,shade,layer+8);
        wash(x,base,face,h*.83f,shade,layer+8);
        box(x,roof-1.5f,face,1.5f,mix(wall,light,.43f),layer+9);
        if(kind==0) {
            // Glass curtain wall with recessed ribbons, alternating mullions and a crown.
            box(x+w*.13f,roof,w*.62f,7,wall,layer+8);
            box(x+w*.24f,roof+7,w*.38f,5,metal,layer+8);
            for(float y=base+7;y<roof-4;y+=8) {
                box(x+3,y,face-6,2.6f,glass,layer+9);
                float glint=(.18f+.36f*noise(key+unsigned(y-base)))*face;
                box(x+4,y+.5f,glint,1.5f,mix(glass,light,.58f),layer+10);
            }
            for(float u:{.28f,.56f})box(x+u*face,base+3,1.5f,h-6,wall,layer+10);
        } else if(kind==1) {
            // Masonry tenement with a service pipe, balconies and a rooftop tank.
            for(int row=0;base+10+row*11<roof-3;++row) {
                float y=base+6+row*11;
                for(int col=0;col<3;++col) {
                    float u=x+face*(.09f+col*.30f);
                    float v=noise(key+row*13+col);
                    Color lamp=v<.30f?metal:mix(glass,light,v*.78f);
                    box(u,y,face*.15f,4.8f,lamp,layer+9);
                    if(v>.82f)box(u+face*.075f,y,1,4.8f,shade,layer+10);
                }
                if(row%2==0)box(x+2,y-1.6f,face*.7f,1.3f,metal,layer+10);
            }
            float tank=x+w*.31f;
            box(tank,roof,2,5,shade,layer+9);box(tank+11,roof,2,5,shade,layer+9);
            box(tank-2,roof+5,17,8,metal,layer+9);
            put(Shape::Peak,tank-4,roof+13,21,5,shade,layer+9);
            box(tank-2,roof+8,17,1.1f,shade,layer+10);
            stroke({x+w*.88f,base+3},{x+w*.88f,roof-5},1.3f,metal,layer+10);
        } else {
            // A single illuminated vertical service sign on a mostly solid industrial wall.
            box(x+w*.10f,roof,w*.33f,5,shade,layer+8);
            for(int i=0;i<3;++i)box(x+w*.08f,roof-9-i*4,face*.58f,1.7f,metal,layer+9);
            float py=base+h*.27f,pipe=x+w*.17f;
            stroke({pipe,roof-21},{pipe,py+5},2.7f,shade,layer+9);
            stroke({pipe,py+5},{pipe+5,py},2.7f,shade,layer+9);
            stroke({pipe+5,py},{pipe+12,py},2.7f,metal,layer+9);
            for(float y=py+9;y<roof-19;y+=10)box(pipe-2.2f,y,4.4f,1.4f,glass,layer+10);
            float y=base+h*.34f, sign=std::min(22.f,w*.41f);
            box(x+face-sign-2,y-1,sign+2,sign+2,shade,layer+9);
            box(x+face-sign-1,y,sign,sign,metal,layer+10);
            box(x+face-sign-1,y+sign-1,sign*.73f,1,mix(light,metal,.35f),layer+11);
            box(x+face-sign-1,y+2,1,sign-2,mix(light,metal,.45f),layer+11);
            plateMark(x+face-sign*.5f-1,y+sign*.5f,sign,styles::Style::Depressed,shade,light,layer+11);
        }
    }

    void city(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        auto k=33000u+n*359u;
        auto steel=mix(sky,ink,.65f), beam=mix(sky,light,.29f);
        stars(n,9);
        if(n%3==0) {
            float mx=x+77+287*noise(k+2), my=160+20*noise(k+3);
            halo(mx,my,98,98,mix(sky,light,.72f),2);
            disc(mx,my,27,27,mix(light,paper,.43f),3);
        }
        for(int j=0;j<11;++j) {
            float w=tile/11,left=x+j*w,h=44+56*noise(k+j*3);
            Color haze=mix(sky,light,.21f+.08f*noise(k+1+j*3));
            box(left,25,w,h,haze,4);
            box(left+w*.23f,25+h,w*.53f,3+8*noise(k+2+j*3),haze,4);
        }
        // Asymmetric stepped landmark rises above the roofline once per district.
        if(n%2==0) {
            float tx=x+113+215*noise(k+76), h=123+24*noise(k+77);
            facade(tx,23,42,h,k+250,0,-1);
            box(tx+10,h+34,16,11,steel,8);
            box(tx+17,h+45,2,17,steel,9);
            halo(tx+18,h+62,16,16,light,10);
            disc(tx+18,h+62,2.3f,2.3f,mix(light,paper,.6f),11);
        }
        int buildings=5+int(noise(k+16)*2);
        float cell=tile/buildings;
        for(int j=0;j<buildings;++j) {
            auto key=k+30+j*29;
            float w=cell*(.62f+.31f*noise(key+22)), left=x+(j+.5f)*cell-w*.5f;
            float h=35+58*noise(key+1);
            facade(left,22,w,h,key,(j+int(hash(seed,k)%3))%3,4);
        }
        auto water=mix(sky,ink,.65f);
        box(x,0,tile,24,water,15);
        wash(x,0,tile,24,mix(water,ink,.6f),16);
        for(int j=0;j<buildings;++j) {
            float px=x+(j+.5f)*cell+7*noise(k+142+j);
            for(int row=0;row<4;++row) {
                float w=3+(4-row)*3*noise(k+j*7+row);
                box(px-w*.5f+(row%2?2:-2),5+row*4,w,1.2f,mix(water,light,.16f+.08f*row),17);
            }
        }
        // Street lamps cast warm pools across the parapet and the water below.
        for(int j=0;j<3;++j) {
            float px=x+38+143*j+22*noise(k+162+j);
            stroke({px,23},{px,47},1.4f,steel,17);
            stroke({px,47},{px+5,50},1.1f,steel,17);
            halo(px+7,49,17,17,mix(light,paper,.23f),18);
            box(px+4,49,6,1.5f,mix(light,paper,.42f),19);
            box(px+4,15,7,1.2f,mix(water,light,.45f),17);
        }
        // Elevated rail: alternate diagonal braces, abutments and a short commuter train.
        float deck=37;
        box(x,deck,tile,3,steel,18);
        box(x,deck+3,tile,1.2f,beam,19);
        for(int j=0;j<8;++j) {
            float a=x+j*60;
            box(a+1,21,3,16,steel,18);
            stroke({a+4,24},{a+27,deck},1.6f,steel,18);
            stroke({a+27,deck},{a+54,24},1.6f,steel,18);
            box(a,23,60,1.6f,steel,18);
        }
        if(n%3!=2) {
            float start=x+34+210*noise(k+150);
            for(int car=0;car<3;++car) {
                float a=start+car*28;
                box(a,deck+4,26,6,steel,20);
                box(a+1,deck+9,24,1.5f,mix(beam,light,.5f),21);
                for(int i=0;i<4;++i)box(a+2+i*6,deck+6,4,2,light,21);
            }
        }
    }

    // Both halves follow the same tilted ellipse. The planet hides only the far arc.
    void ringArc(Point center,float r,float tilt,bool near,Color color,int depth) {
        float sine=std::sin(tilt),cosine=std::cos(tilt);
        auto point=[&](float t,float radius)->Point {
            float u=radius*std::cos(t),v=radius*.19f*std::sin(t);
            return {center.x+u*cosine-v*sine,center.y+u*sine+v*cosine};
        };
        constexpr int segments=18;
        float start=near?std::numbers::pi_v<float>:0.f;
        for(int i=0;i<segments;++i) {
            float a=start+std::numbers::pi_v<float>*i/segments;
            float b=start+std::numbers::pi_v<float>*(i+1)/segments;
            auto joint=point(a,r*1.64f);
            stroke(joint,point(b,r*1.64f),r*.105f,color,depth);
            disc(joint.x,joint.y,r*.105f,r*.105f,color,depth);
            if(i>1 && i<segments-1)
                stroke(point(a,r*1.81f),point(b,r*1.81f),r*.025f,mix(color,palette.sky,.32f),depth+1);
        }
    }

    void satellite(float x,float y,float size) {
        auto [sky,light]=palette;
        auto metal=mix(sky,light,.52f), frame=mix(sky,ink,.65f);
        auto point=[&](float u,float v)->Point {return {x+size*(u-.22f*v),y+size*(v+.22f*u)};};
        auto line=[&](float ax,float ay,float bx,float by,float thick,Color c,int d){
            stroke(point(ax,ay),point(bx,by),thick*size,c,d);
        };
        line(-1.4f,0,1.4f,0,.12f,metal,13);
        for(int side:{-1,1}) {
            float a=side*.48f,b=side*1.48f;
            auto p=point(a,-.31f),q=point(b,-.31f),r=point(b,.31f),s=point(a,.31f);
            facet(p,q,r,metal,14);facet(p,r,s,metal,14);
            for(int i=0;i<3;++i) {
                float u=a+(b-a)*(.17f+i*.33f);
                line(u,-.24f,u,.24f,.24f,mix(sky,light,.19f),15);
            }
            line(a,0,b,0,.035f,metal,16);
        }
        line(0,-.31f,0,.31f,.49f,frame,15);
        plateMark(x,y,size*.65f,styles::Style::Classic,metal,light,16);
        line(.04f,.31f,.17f,.64f,.055f,metal,16);
        auto tip=point(.17f,.64f);
        disc(tip.x,tip.y,size*.12f,size*.12f,light,17);
    }

    void orbit(int n) {
        auto [sky,light]=palette;
        stars(n,30);
        uint32_t k=71000u+n*75u;
        bool planetLeft=(hash(seed,721u+n)&1u)!=0;
        float x=n*tile;
        float cx=x+(planetLeft?154:312)+22*noise(k),cy=134+24*noise(k+1);
        float r=39+13*noise(k+2),tilt=(planetLeft?.25f:-.25f)+.13f*(noise(k+3)-.5f);
        bool rings=n%3!=1;
        Color lit=mix(light,paper,.38f),night=mix(sky,ink,.66f),body=mix(sky,light,.66f);
        float aura=std::min(r*3.55f,2.f*(240.f-cy));
        halo(cx,cy,aura,aura,mix(sky,light,.49f),2);
        if(rings)ringArc({cx,cy},r,tilt,false,mix(body,sky,.31f),3);
        // Nested, internally tangent ellipses put the terminator on the right limb.
        disc(cx,cy,2*r,2*r,night,5);
        disc(cx-r*.07f,cy,r*1.86f,r*1.97f,mix(night,light,.24f),6);
        disc(cx-r*.19f,cy,r*1.62f,r*1.89f,body,7);
        disc(cx-r*.31f,cy,r*1.38f,r*1.77f,mix(body,lit,.34f),8);
        if(rings) {
            for(int j=0;j<5;++j) {
                float v=(j-2)*.25f*r;
                float span=r*(.70f-.05f*std::abs(j-2));
                disc(cx-r*.29f,cy+v,span*1.36f,r*(j==3?.13f:.057f),
                     mix(body,j%2?lit:sky,j%2?.51f:.23f),9);
            }
            disc(cx-r*.39f,cy-r*.27f,r*.35f,r*.13f,mix(body,sky,.42f),10);
            disc(cx-r*.40f,cy-r*.25f,r*.21f,r*.068f,mix(body,lit,.45f),11);
            ringArc({cx,cy},r,tilt,true,lit,12);
        } else {
            for(int j=0;j<8;++j) {
                float a=j*2.40f,dist=r*.62f*std::sqrt((j+.5f)/8.f);
                float px=cx-r*.18f+dist*std::cos(a),py=cy+dist*std::sin(a);
                float d=r*(.11f+.17f*noise(k+10+j));
                disc(px,py,d,d*.71f,mix(body,paper,.56f),9);
                disc(px+d*.065f,py+d*.06f,d*.87f,d*.57f,mix(body,sky,.57f),10);
            }
        }
        float sx=x+(planetLeft?365:93)+17*noise(k+4),sy=91+40*noise(k+5);
        if(n%3!=2)satellite(sx,sy,15+5*noise(k+6));
        else {
            disc(sx,sy,14,14,mix(body,lit,.32f),5);
            disc(sx+1.6f,sy,10.5f,13,night,6);
        }
        ridge(n,8,34,17,mix(sky,light,.22f),mix(sky,light,.16f),18);
        ridge(n,6,19,10,mix(sky,ink,.65f),mix(sky,ink,.78f),20);
        if(n%3!=1) {
            // A ground receiver gives the small orbiting satellite a counterpart.
            float pad=x+(planetLeft?350:98)+36*noise(k+13);
            auto frame=mix(sky,ink,.78f), steel=mix(sky,light,.38f);
            box(pad-14,16,29,3,frame,20);
            stroke({pad-8,19},{pad+1,34},2.2f,frame,20);
            stroke({pad+8,19},{pad+1,34},2.2f,frame,20);
            Point a{pad-14,44},b{pad+14,53},belly{pad-1,32};
            facet(a,b,belly,steel,20);
            facet(a,belly,{pad+6,39},mix(frame,steel,.56f),21);
            stroke(a,b,1.3f,mix(steel,light,.60f),21);
            stroke({pad-1,48},{pad-5,60},1,steel,21);
            disc(pad-5,60,2.4f,2.4f,light,22);
        }
        if(n%3!=0)ledge(x+48+232*noise(k+66),85,28,k+70,true);
        // Shallow elliptical impact rims sit in the near terrain.
        for(int j=0;j<5;++j) {
            float px=x+36+j*88+16*noise(k+20+j),py=4+6*noise(k+30+j),w=12+20*noise(k+40+j);
            disc(px,py,w,w*.18f,mix(sky,light,.23f),21);
            disc(px+w*.045f,py+.55f,w*.86f,w*.13f,night,22);
        }
    }
    // Each band shares its end vertices with the next one, including at a tile seam.
    void pulseBands(int n) {
        float x=n*tile;
        for(int phase=0;phase<4;++phase) {
            float y=146+18.f*phase;
            float h=5.f+phase*.6f;
            size_t first=art.size();
            auto band=[&](Point a,Point b) {
                Point offset{0,h};
                facet(a,b,b+offset,palette.accent,2);
                facet(a,b+offset,a+offset,palette.accent,2);
            };
            band({x,y-20},{x+98,y+23});
            band({x+98,y+23},{x+202,y-25});
            band({x+202,y-25},{x+265,y+3});
            float rx=25+phase*14.f, ry=rx*.58f;
            Point center{x+363,147};
            Point left=center+Point{-rx,0}, right=center+Point{rx,0};
            Point top=center+Point{0,ry}, bottom=center+Point{0,-ry};
            band(left,top);band(top,right);band(left,bottom);band(bottom,right);
            band({x+445,y-4},{x+480,y-20});
            for(size_t i=first;i<art.size();++i)art[i].phase=phase;
        }
    }

    void inferno(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        unsigned k=64000u+n*151u;
        auto basalt=mix(sky,ink,.66f), ember=mix(sky,light,.65f), gold=mix(light,paper,.56f);
        bool sunLeft=(n%2==0);
        if(n%3!=2) {
            float sx=x+(sunLeft?106:357)+18*noise(k),sy=152+13*noise(k+1),r=40+7*noise(k+2);
            halo(sx,sy,164,145,ember,3);
            disc(sx,sy,2*r,2*r,mix(light,paper,.18f),4);
            // Carve horizontal atmospheric bands from the lower limb of the solar disc.
            for(int j=0;j<3;++j) {
                float dy=-r*(.28f+.24f*j);
                float w=2*std::sqrt(r*r-(dy-2)*(dy-2));
                box(sx-w/2,sy+dy-2,w,2.f+j,mix(light,sky,.38f+.13f*j),5);
            }
        }
        ridge(n,9,78,31,mix(sky,light,.30f),mix(sky,light,.24f),6);
        float vent=x+(sunLeft?313:144)+15*noise(k+3),h=111+22*noise(k+4);
        Point left{vent-136,22}, lip{vent-17,h}, lip2{vent+13,h-4}, right{vent+124,22}, foot{vent+27,22};
        box(left.x,0,right.x-left.x,22,basalt,8);
        facet(left,lip,foot,basalt,8);facet(lip,lip2,foot,basalt,8);
        facet(lip2,right,foot,mix(basalt,light,.14f),8);
        Point ledge=left*.27f+lip*.73f, toe=left*.57f+foot*.43f;
        facet(ledge,lip,toe,mix(basalt,light,.10f),9);
        facet(lip2,right*.39f+lip2*.61f,right*.37f+foot*.63f,mix(basalt,light,.25f),9);
        for(int j=0;j<4;++j) {
            float u=.23f+.14f*j;
            auto a=left*(1-u)+lip*u;
            auto b=(a+toe)*.5f;
            stroke(a*.9f+b*.1f,b,1.1f,mix(basalt,light,.18f),9);
        }
        stroke(lip,lip2,3,gold,9);
        std::array<Point,5> lava{{lip2,{vent+7,h-20},{vent+23,h-35},{vent+15,h-49},{vent+36,26}}};
        for(size_t j=1;j<lava.size();++j) {
            stroke(lava[j-1],lava[j],5.f-j*.45f,ember,9);
            stroke(lava[j-1],lava[j],1.8f-j*.2f,gold,10);
        }
        stroke(lava[2],{vent+34,h-46},1.4f,light,10);
        for(int j=0;j<19;++j) {
            float drift=noise(k+6+j),py=h+4+drift*49,px=vent+drift*22+(noise(k+28+j)-.5f)*(9+39*drift);
            float d=1+1.7f*noise(k+51+j);
            disc(px,py,d,d,mix(ember,gold,1-drift),11);
            if(j%6==0)halo(px,py,8,8,ember,11);
        }
        ridge(n,11,19,12,mix(basalt,ink,.38f),basalt,15);
        for(int j=0;j<5;++j) {
            float a=x+18+91*j+14*noise(k+75+j);
            stroke({a,7},{a+17,10},1.4f,ember,16);
            stroke({a+17,10},{a+28,8},1.f,ember,16);
        }
    }

    void aurora(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        unsigned k=83000u+n*137u;
        stars(n,20);
        // Sample continuous curtains in world space so adjacent panels share a fold.
        for(int veil=0;veil<2;++veil) {
            auto point=[&](float u)->Point {
                auto t=u*.018f+veil*2.1f+noise(83122)*6.f;
                return {u,137+veil*26.f+17*std::sin(t)+8*std::sin(t*1.8f)};
            };
            for(int j=0;j<64;++j) {
                auto a=point(x+j*7.5f),b=point(x+(j+1)*7.5f);
                float wave=.5f+.5f*std::sin(a.x*.031f+veil);
                float height=16+22*wave+8*std::sin(a.x*.12f);
                auto c=mix(sky,light,.30f+.17f*wave+.11f*veil);
                wash(a.x,(a.y+b.y)*.5f,b.x-a.x,height,c,3+veil*2);
                // The bright hem follows the foot of each curtain.
                Point rim{0,1.6f};
                facet(a,b,b+rim,c,4+veil*2);
                facet(a,b+rim,a+rim,c,4+veil*2);
                if(j%12==5)halo(a.x,a.y,36,12,mix(sky,c,.64f),3+veil*2);
            }
        }
        ridge(n,8,75,27,mix(sky,light,.28f),mix(sky,light,.19f),8);
        auto forest=mix(sky,ink,.63f),water=mix(sky,ink,.40f);
        ridge(n,10,41,16,forest,mix(forest,ink,.35f),10);
        for(int j=0;j<17;++j) {
            float px=x+13+27*j+5*noise(k+j),h=14+22*noise(k+23+j);
            spruce(px,29,h,forest,11);
        }
        box(x,0,tile,31,water,12);
        wash(x,0,tile,31,mix(water,light,.29f),13);
        for(int j=0;j<24;++j) {
            float px=x+20+431*noise(k+45+j),py=4+24*noise(k+70+j);
            box(px,py,4+16*noise(k+97+j),.9f,mix(water,light,.18f+py*.009f),14);
        }
    }

    void abyss(int n) {
        auto [sky,light]=palette;
        float x=n*tile;
        unsigned k=102000u+n*151u;
        auto sea=mix(sky,ink,.48f), reef=mix(sea,ink,.53f), gleam=mix(sky,light,.70f);
        for(int j=0;j<4;++j) {
            float px=x+46+j*113+17*noise(k+j);
            facet({px,240},{px+23,240},{px-41,92+25*noise(k+6+j)},mix(sky,light,.25f),3);
        }
        ridge(n,9,46,21,mix(sky,light,.17f),mix(sky,light,.12f),5);
        for(int j=0;j<3;++j) {
            float cx=x+60+151*j+35*noise(k+12+j),cy=94+75*noise(k+17+j);
            float r=10+(j==n%3?12:1)+5*noise(k+22+j);
            halo(cx,cy,r*3.3f,r*2.6f,gleam,6);
            // A vaulted bell with a folded rim and separate drifting tentacles.
            for(int i=0;i<5;++i) {
                float u=(i-2)*r*.32f, sway=6*std::sin(i+k%7),end=cy-r*(1.1f+noise(k+i+j*5+30));
                Point a{cx+u,cy},b{cx+u+sway,cy-r*.68f},c{cx+u+sway*.4f,end};
                stroke(a,b,1.35f,gleam,7);stroke(b,c,.9f,mix(sky,light,.50f),7);
            }
            Point hub{cx,cy};
            for(int seg=0;seg<10;++seg) {
                auto dome=[&](int s)->Point {
                    float a=s*std::numbers::pi_v<float>/10;
                    return {cx+r*std::cos(a),cy+r*.82f*std::sin(a)};
                };
                facet(hub,dome(seg),dome(seg+1),mix(gleam,light,.42f-.033f*seg),8);
            }
            auto shine=mix(light,paper,.46f);
            stroke({cx-r*.75f,cy+r*.51f},{cx-r*.42f,cy+r*.73f},1.1f,shine,9);
            disc(cx,cy,r*2,r*.26f,mix(sea,light,.44f),9);
            for(int l=0;l<3;++l)disc(cx+(l-1)*r*.51f,cy+r*.04f,r*.19f,1.5f,light,10);
        }
        ridge(n,10,22,14,reef,mix(reef,light,.14f),12);
        for(int j=0;j<8;++j) {
            float px=x+20+j*56+8*noise(k+60+j),h=20+30*noise(k+70+j);
            Point root{px,12},middle{px+4,12+h*.52f},tip{px-2,12+h};
            facet(root,middle,{px-4,12+h*.36f},reef,14);
            facet(middle,tip,{px-4,12+h*.36f},reef,14);
            facet(middle,{px+12,12+h*.80f},{px+6,12+h*.50f},reef,14);
            float by=44+44*noise(k+80+j);
            disc(px+10,by,3,3,gleam,15);disc(px+10,by,2,2,sea,16);
        }
    }
public:
    static constexpr int maxPieces=12000;
    static constexpr int maxTiles=maxPieces/40;
    Scene(Theme t,Palette colors,uint32_t variant,float sx=1,float sy=1)
        :theme(t),palette(colors),seed(variant),scaleX(sx),scaleY(sy){}
    std::vector<Piece> generate(int tiles,bool pulses=false) {
        art.clear();
        if(tiles<1 || tiles>maxTiles)return {};
        for(int n=0;n<tiles;++n) {
            sky(n);
            if(pulses)pulseBands(n);
            switch(theme) {
                case Theme::Winter: winter(n); break;
                case Theme::Alpine: alpine(n); break;
                case Theme::City: city(n); break;
                case Theme::Orbit: orbit(n); break;
                case Theme::Inferno: inferno(n); break;
                case Theme::Aurora: aurora(n); break;
                case Theme::Abyss: abyss(n); break;
            }
            if(art.size()>maxPieces)return {};
        }
        std::stable_sort(art.begin(),art.end(),[](auto& a,auto& b){return a.depth<b.depth;});
        return std::move(art);
    }
};

} // namespace background
