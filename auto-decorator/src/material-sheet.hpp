#pragma once
#include "../../structure-library/polygon.hpp"
#include <mutex>
#include <optional>
#include <cstdint>

namespace styles::art {
using geometry::Polygon;
using geometry::Point;
enum Tone { Body, Shadow, Plane, Edge, Pigment, Light, Recess, Haze, Cool, Ember, Spark, Dusk, Mist, Bloom, Lime, Aqua, Violet, Gold, WashFirst, WashLast=WashFirst+7, ToneCount };

// A clipped rectangle and a reflected rectangle can start at any corner.
struct Bounds { float left,bottom,right,top; };
inline std::optional<Bounds> rectangularFace(Polygon const& p) {
    if(p.size()!=4) return {};
    Bounds b{p[0].x,p[0].y,p[0].x,p[0].y};
    for(auto q:p) {
        b.left=std::min(b.left,q.x); b.right=std::max(b.right,q.x);
        b.bottom=std::min(b.bottom,q.y); b.top=std::max(b.top,q.y);
    }
    unsigned corners=0;
    for(auto q:p) {
        if((q.x!=b.left && q.x!=b.right) || (q.y!=b.bottom && q.y!=b.top)) return {};
        corners |= 1u << (unsigned(q.x==b.right)+2u*unsigned(q.y==b.top));
    }
    return corners==15 ? std::optional{b} : std::nullopt;
}

// Draw a four-block bay once, then cut it into independent non-solid tile faces.
// Compact architectural bays use a half-scale grid for single-height landings.
namespace reference {
struct Part { Polygon points; Tone tone; int layer; };
using Sheet = std::array<std::vector<Part>,8>;
struct Design {
    Sheet tiles;
    float scale=1.f;
    void shape(Polygon points,Tone tone,int layer) {
        if(scale!=1.f)for(auto& p:points)p=p*scale;
        float left=4,right=0,bottom=2,top=0;
        for(auto p:points) {
            left=std::min(left,p.x); right=std::max(right,p.x);
            bottom=std::min(bottom,p.y); top=std::max(top,p.y);
        }
        for(int y=std::max(0,int(std::floor(bottom))); y<std::min(2,int(std::ceil(top))); ++y)
            for(int x=std::max(0,int(std::floor(left))); x<std::min(4,int(std::ceil(right))); ++x) {
                float l=float(x), b=float(y);
                auto poly=geometry::clip(points,{{l,b},{l+1,b},{l+1,b+1},{l,b+1}});
                if(poly.size()<3) continue;
                float area=0;
                for(size_t i=2;i<poly.size();++i) area+=geometry::cross(poly[0],poly[i-1],poly[i]);
                if(std::abs(area)<.00001f) continue;
                for(auto& p:poly) {p.x-=l; p.y-=b;}
                tiles[y*4+x].push_back({std::move(poly),tone,layer});
            }
    }
    void rect(float l,float b,float r,float t,Tone ink,int z) {
        shape({{l,b},{r,b},{r,t},{l,t}},ink,z);
    }
    void line(Point a,Point b,float width,Tone ink,int z) {
        float dx=b.x-a.x,dy=b.y-a.y,len=std::hypot(dx,dy);
        if(len<.0001f) return;
        Point n{-dy*width/(2*len),dx*width/(2*len)};
        shape({a+n,a+n*(-1.f),b+n*(-1.f),b+n},ink,z);
    }
    void disc(Point p,float rx,float ry,int sides,Tone ink,int z,float turn=0) {
        Polygon outline;
        for(int k=0;k<sides;++k) {
            float a=turn+2.f*std::numbers::pi_v<float>*k/sides;
            outline.push_back({p.x+rx*std::cos(a),p.y+ry*std::sin(a)});
        }
        shape(std::move(outline),ink,z);
    }
    void link(Point p,float rx,float ry,Tone outline,Tone center,int z) {
        disc(p,rx,ry,8,outline,z);
        disc(p,rx*.59f,ry*.68f,8,center,z+1);
    }
};

}
}
