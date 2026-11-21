#pragma once

#include "modern.hpp"
#include <cstdint>

namespace circles {
enum class Style { Classic, Modern, Stars, Circuit, Prism };
inline constexpr std::array styleNames{"Classic","Modern","Stars","Circuit","Prism"};
}

namespace circles::motifs {
using geometry::Polygon;
enum class Tone { Shadow, Mid, Light };
constexpr int panel=3638, triangle=693;
constexpr float pitchX=40.f,pitchY=32.f;

// Adjacent source tiles sample the same field, including its color phases.
inline uint32_t seed(int64_t column,int64_t row) {
    uint32_t value=uint32_t(column)*0x9e3779b9u+uint32_t(row)*0x85ebca6bu;
    value^=value>>16;value*=0x7feb352du;return value^(value>>15);
}

inline Point starPosition(uint32_t bits) {
    return {13.f+float(bits%15),11.f+float((bits>>9)%11)};
}

struct Field {
    Point origin{};
    float scale=1;

    // Put the main motif inside a small, standalone ramp or spike, including
    // after rotation. A connected run always uses the shared level grid.
    static Field forSingle(Polygon const& hull,Style style) {
        Bounds bounds;Point center{};
        for(auto p:hull){bounds.include(p);center=center+p;}
        if(bounds.right-bounds.left>60.1f || bounds.top-bounds.bottom>60.1f)return {};
        center=center*(1.f/hull.size());
        float radius=30;
        for(size_t i=0;i<hull.size();++i) {
            auto a=hull[i],b=hull[(i+1)%hull.size()];
            float length=std::hypot(b.x-a.x,b.y-a.y);
            if(length>.001f)radius=std::min(radius,geometry::cross(a,b,center)/length);
        }
        float scale=std::clamp(radius/12.f,.002f,1.f);
        Point focus=style==Style::Stars?starPosition(0):Point{20,16};
        return {center+focus*(-scale),scale};
    }
};

template<class Emit>
class Brush {
    Polygon const& hull;
    Field field;
    Emit& emit;
    bool fits=true;
    Point world(Point p) const {return field.origin+p*field.scale;}
    bool inside(Point p) const {
        for(size_t i=0;i<hull.size();++i)if(geometry::cross(hull[i],hull[(i+1)%hull.size()],p)<0)return false;
        return true;
    }
    void clipped(Polygon shape,int phase,Tone tone) {
        if(!fits)return;
        auto patch=geometry::clip(std::move(shape),hull);
        for(size_t i=2;i<patch.size();++i) {
            if(std::abs(geometry::cross(patch[0],patch[i-1],patch[i]))<.0001f)continue;
            for(auto [center,pose]:geometry::trianglePieces<modern::Pose>(patch[0],patch[i-1],patch[i],Size{1,1})) {
                if(pose.sx<.015f || pose.sy<.015f)continue;
                if(!emit(Face{triangle,center,{pose.sx,pose.sy},pose.angle,pose.flipX,false},phase,tone)) {
                    fits=false;return;
                }
            }
        }
    }
public:
    Brush(Polygon const& hull,Field field,Emit& emit):hull(hull),field(field),emit(emit){}
    bool good() const {return fits;}

    void facet(Point a,Point b,Point c,int phase,Tone tone) {
        clipped({world(a),world(b),world(c)},phase,tone);
    }
    void bar(Point a,Point b,float width,int phase,Tone tone) {
        if(!fits)return;
        a=world(a);b=world(b);width*=field.scale;
        float length=std::hypot(b.x-a.x,b.y-a.y);
        if(length<.015f || width<.015f)return;
        Point normal{(a.y-b.y)*width/(2*length),(b.x-a.x)*width/(2*length)};
        Polygon corners{a+normal*(-1),b+normal*(-1),b+normal,a+normal};
        if(std::all_of(corners.begin(),corners.end(),[&](Point p){return inside(p);})) {
            float angle=std::atan2(a.y-b.y,b.x-a.x)*180.f/std::numbers::pi_v<float>;
            fits=emit(Face{panel,(a+b)*.5f,{length,width},angle,false,false},phase,tone);
        } else clipped(std::move(corners),phase,tone);
    }
    void diamond(Point p,float w,float h,int phase,Tone tone) {
        clipped({world({p.x-w,p.y}),world({p.x,p.y-h}),world({p.x+w,p.y}),world({p.x,p.y+h})},phase,tone);
    }
};

template<class B>
void stars(B& brush,Point origin,int64_t col,int64_t row,uint32_t bits,int phase) {
    auto star=origin+starPosition(bits);
    // Broken chains of unequal lengths link the large stars. Satellite stars
    // sit off the chain and twinkle one or two phases apart.
    if((bits&7)!=5) {
        auto next=origin+Point{pitchX,0}+starPosition(seed(col+1,row));
        brush.bar(star,next,.68f,phase,Tone::Mid);
    }
    float radius=3.8f+.6f*((bits>>12)%5);
    brush.diamond(star,radius*1.10f,radius*.20f,phase,Tone::Light);
    brush.diamond(star,radius*.23f,radius*1.35f,phase,Tone::Light);
    brush.diamond(star,radius*.40f,radius*.40f,phase,Tone::Light);
    Point satellite=origin+Point{(bits&2)?7.f:33.f,25.f+float((bits>>4)%4)};
    if(bits%3==0)brush.bar(star,satellite,.48f,(phase+1)%4,Tone::Shadow);
    brush.diamond(satellite,1.6f,2.2f,(phase+1)%4,Tone::Light);
    brush.diamond(origin+Point{7.f+float(bits%23),4.f},.85f,.85f,(phase+2)%4,Tone::Mid);
}

template<class B>
void circuit(B& brush,Point origin,uint32_t bits,int phase) {
    float bend=(bits&1)?6.f:-6.f;
    auto point=[&](float x,float y){return origin+Point{x,y};};
    // Return both tracks to their bus height at each cell boundary.
    for(int lane:{0,1}) {
        float y=lane?24.f:9.f,step=lane?-bend:bend;
        int channel=(phase+lane)%4;
        auto a=point(0,y),b=point(7,y),c=point(13,y+step),d=point(26,y+step),e=point(32,y);
        auto width=lane?1.05f:1.8f;
        auto tone=lane?Tone::Mid:Tone::Light;
        brush.bar(a,b,width,channel,tone);brush.bar(b,c,width,channel,tone);
        brush.bar(c,d,width,channel,tone);brush.bar(d,e,width,channel,tone);
        brush.bar(e,point(pitchX,y),width,channel,tone);
    }
    auto pin=point(20,9+bend);
    brush.bar(pin,point(20,16),1.1f,phase,Tone::Mid);
    brush.bar(point(17,16),point(23,16),6.f,(phase+1)%4,Tone::Light);
    brush.bar(point(18.5f,16),point(21.5f,16),3.f,phase,Tone::Shadow);
    brush.bar(point(4,4),point(9,4),1.f,(phase+2)%4,Tone::Mid);
}

template<class B>
void prism(B& brush,Point origin,uint32_t bits,int phase) {
    float shift=float(bits%7)-3.f;
    auto apex=origin+Point{20+shift,30},base=origin+Point{20-shift*.5f,2};
    auto left=origin+Point{2,14+shift},right=origin+Point{38,17-shift};
    auto seam=origin+Point{21+shift,19};
    brush.facet(left,base,seam,(phase+3)%4,Tone::Shadow);
    brush.facet(base,right,seam,(phase+2)%4,Tone::Mid);
    brush.facet(right,apex,seam,(phase+1)%4,Tone::Light);
    brush.facet(apex,left,seam,phase,Tone::Mid);
    brush.bar(left,apex,.85f,phase,Tone::Light);
    brush.bar(apex,seam,.55f,(phase+1)%4,Tone::Light);
}

template<class Emit>
bool draw(Style style,Polygon const& hull,Field field,Emit emit) {
    Bounds b;
    for(auto p:hull)b.include({(p.x-field.origin.x)/field.scale,(p.y-field.origin.y)/field.scale});
    if(!std::isfinite(b.left) || !std::isfinite(b.right) || !std::isfinite(b.top) || !std::isfinite(b.bottom))return false;
    auto column=[](float x){return int64_t(std::floor(double(x)/pitchX));};
    auto row=[](float y){return int64_t(std::floor(double(y)/pitchY));};
    // Stars in the preceding column can send a connector into this one.
    double nx=(double(b.right)-b.left)/pitchX+2,ny=(double(b.top)-b.bottom)/pitchY+2;
    if(nx*ny>80000 || std::max({std::abs(b.left),std::abs(b.right),std::abs(b.top),std::abs(b.bottom)})>1.e12f)return false;
    Brush brush(hull,field,emit);
    for(auto y=row(b.bottom);y<=row(b.top);++y) {
        float stagger=(y%2!=0 && style!=Style::Circuit)?pitchX*.5f:0.f;
        for(auto x=column(b.left-stagger)-(style==Style::Stars);x<=column(b.right-stagger);++x) {
            Point origin{float(x*pitchX)+stagger,float(y*pitchY)};
            uint32_t bits=seed(x,y);
            int phase=int((uint32_t(x)+2*uint32_t(y))%4);
            switch(style) {
                case Style::Stars:stars(brush,origin,x,y,bits,phase);break;
                case Style::Circuit:circuit(brush,origin,bits,phase);break;
                case Style::Prism:prism(brush,origin,bits,phase);break;
                default:return false;
            }
            if(!brush.good())return false;
        }
    }
    return true;
}
}
