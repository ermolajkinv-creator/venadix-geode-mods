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
constexpr float spacing=56.f;

// Adjacent source tiles sample the same field, including its color phases.
inline uint32_t seed(int64_t column,int64_t row) {
    uint32_t value=uint32_t(column)*0x9e3779b9u+uint32_t(row)*0x85ebca6bu;
    value^=value>>16;value*=0x7feb352du;return value^(value>>15);
}

// The origin sits in the gap between two Modern ribbon pairs. Horizontal
// offsets follow the guide's slope; vertical offsets point into the structure.
struct Field {
    Point origin{};
    float rise=0,scale=1;
    int inward=1;

    static std::optional<Field> forSingle(Polygon const& hull) {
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
        return Field{center,0,std::clamp(radius/11.f,.002f,1.f),1};
    }
};

template<class Emit>
class Brush {
    Polygon const& hull;
    Field field;
    Emit& emit;
    bool fits=true;
    Point world(Point p) const {
        return field.origin+Point{p.x,p.x*field.rise+p.y*field.inward}*field.scale;
    }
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

template<class Emit>
bool accent(Style style,Polygon const& hull,Field field,uint32_t bits,int phase,Emit emit) {
    Brush brush(hull,field,emit);
    int next=(phase+1)%4;
    switch(style) {
        case Style::Stars: {
            float arm=3.2f+.4f*(bits%4);
            brush.diamond({0,0},arm,1.f,phase,Tone::Light);
            brush.diamond({0,0},.85f,arm*1.22f,phase,Tone::Light);
            if((bits&3)!=1)brush.diamond({7.f,2.f},1.15f,1.65f,next,Tone::Mid);
            break;
        }
        case Style::Circuit:
            brush.bar({-10,-2.5f},{-5,-2.5f},1.f,phase,Tone::Mid);
            brush.bar({-5,-2.5f},{-2.5f,0},1.f,phase,Tone::Mid);
            brush.bar({-2.5f,0},{0,0},1.f,phase,Tone::Mid);
            // Hollow pad: the dark center shows the underlying Modern panel.
            for(float y:{-1.9f,1.9f})brush.bar({-.4f,y},{4.4f,y},.8f,next,Tone::Light);
            for(float x:{0.f,4.f})brush.bar({x,-1.9f},{x,1.9f},.8f,next,Tone::Light);
            brush.bar({6.5f,0},{9.5f,0},1.05f,phase,Tone::Mid);
            break;
        case Style::Prism: {
            float tip=3.7f+float(bits%3)*.45f;
            Point left{-7,0},right{7,0},top{1.5f,tip},bottom{-1.5f,-tip},seam{1,0};
            brush.facet(left,bottom,seam,phase,Tone::Shadow);
            brush.facet(bottom,right,seam,next,Tone::Mid);
            brush.facet(right,top,seam,next,Tone::Light);
            brush.facet(top,left,seam,phase,Tone::Mid);
            brush.bar(left,top,.55f,phase,Tone::Light);
            break;
        }
        default:break;
    }
    return brush.good();
}

// Use the very same guide and row phase as the stripes. The horizontal lattice
// is anchored in level coordinates so an accent can straddle two source tiles.
template<class Emit>
bool betweenRibbons(Style style,Polygon const& slice,modern::RibbonGuide guide,float low,float high,Emit emit) {
    constexpr float pitch=modern::ribbonPitch,depth=17.f,margin=10.8f;
    auto first=static_cast<int64_t>(std::ceil((low-depth-6.f)/pitch));
    auto last=static_cast<int64_t>(std::floor((high-depth+6.f)/pitch));
    if(first>last)return true;
    if((last-first+1)*((double(guide.right)-guide.left+2*margin)/spacing+1)>80000)return false;
    auto world=[&](Face f,int phase,Tone tone){return emit(guide.world(f),phase,tone);};
    float rise=(guide.endY-guide.startY)/(guide.right-guide.left);
    for(auto row=first;row<=last;++row) {
        float offset=(row%2==0?.28f:.78f)*spacing;
        auto left=static_cast<int64_t>(std::ceil((guide.left-margin-offset)/spacing));
        auto right=static_cast<int64_t>(std::floor((guide.right+margin-offset)/spacing));
        for(auto col=left;col<=right;++col) {
            float x=float(col*double(spacing)+offset);
            float y=guide.height(x)+guide.inward*(guide.inset+row*pitch+depth);
            int phase=int((row%4+4)%4);
            if(!accent(style,slice,{{x,y},rise,1,guide.inward},seed(col,row),phase,world))return false;
        }
    }
    return true;
}
}
