#pragma once

#include "modern.hpp"

namespace circles::classic {
using geometry::Polygon;

struct Frame {
    Point center;
    Size tile;
    int depth;
};

// Each connected structure has its own fold axis. The two tips at the sides
// locate the baseline of a hill, the top of a ceiling, or the middle of a diamond.
inline std::vector<Frame> frames(std::vector<Polygon> const& hulls) {
    auto component=modern::components(hulls);
    std::vector<Bounds> bounds(hulls.size()),tips(hulls.size());
    for(size_t i=0;i<hulls.size();++i)for(auto p:hulls[i])bounds[component[i]].include(p);
    for(size_t i=0;i<hulls.size();++i) {
        auto id=component[i];
        for(auto p:hulls[i])if(p.x<=bounds[id].left+.015f || p.x>=bounds[id].right-.015f)tips[id].include(p);
    }
    std::vector<Frame> result;
    result.reserve(hulls.size());
    for(size_t i=0;i<hulls.size();++i) {
        auto id=component[i];
        auto b=bounds[id],t=tips[id];
        Point center{(b.left+b.right)*.5f,(t.bottom+t.top)*.5f};
        float rx=(b.right-b.left)*.5f,ry=std::max(b.top-center.y,center.y-b.bottom);
        int depth=std::max(3,int(std::round(ry/30.f)));
        float height=ry/depth;
        float width=std::clamp(rx/depth,height*.5f,height*2.f);
        result.push_back({center,{width,height},depth});
    }
    return result;
}

inline bool inside(Polygon const& poly,Point p) {
    for(size_t i=0;i<poly.size();++i)
        if(geometry::cross(poly[i],poly[(i+1)%poly.size()],p)<-.0001f)return false;
    return true;
}

// One colored half per lattice cell, with its complementary half left black.
// Two touching halves in neighboring cells form a single continuous diagonal band.
template<class Emit>
bool bands(Polygon const& hull,Frame frame,Emit emit) {
    auto [w,h]=frame.tile;
    if(w<.001f || h<.001f)return false;
    Bounds b;
    for(auto p:hull)b.include(p);
    auto col=[&](float x){return static_cast<long long>(std::floor((double(x)-frame.center.x)/w));};
    auto row=[&](float y){return static_cast<long long>(std::floor((double(y)-frame.center.y)/h));};
    auto left=col(b.left),right=col(b.right);
    if(right-left>80000)return false;
    for(auto x=left;x<=right;++x) {
        float x0=float(frame.center.x+x*double(w)),x1=x0+w;
        if(x0>=b.right-.001f || x1<=b.left+.001f)continue;
        auto slab=geometry::clip(hull,{{x0,b.bottom},{x1,b.bottom},{x1,b.top},{x0,b.top}});
        if(slab.size()<3)continue;
        Bounds slice;
        for(auto p:slab)slice.include(p);
        auto first=row(slice.bottom),last=row(slice.top);
        if(last-first>80000)return false;
        for(auto y=first;y<=last;++y) {
            float y0=float(frame.center.y+y*double(h));
            if(y0>=slice.top-.001f || y0+h<=slice.bottom+.001f)continue;
            auto nearest=(x<0?-x-1:x)+(y<0?-y-1:y);
            auto inward=frame.depth-1-nearest;
            bool far=inward%2!=0;
            int phase=int((((inward-int(far))/2)%3+3)%3);
            bool rightAngleOnRight=(x<0)!=far, rightAngleOnTop=(y<0)!=far;
            Face light{slopeFace({w,h}),{x0+w*.5f,y0+h*.5f},{w,h},0,!rightAngleOnRight,rightAngleOnTop};
            auto triangle=modern::outline(light,false);
            if(std::all_of(triangle.begin(),triangle.end(),[&](Point p){return inside(hull,p);})) {
                if(!emit(light,phase))return false;
                continue;
            }
            auto patch=geometry::clip(std::move(triangle),hull);
            for(size_t i=2;i<patch.size();++i) {
                if(geometry::cross(patch[0],patch[i-1],patch[i])<.001f)continue;
                for(auto [c,pose]:geometry::trianglePieces<modern::Pose>(patch[0],patch[i-1],patch[i],Size{1,1})) {
                    if(pose.sx<.015f || pose.sy<.015f)continue;
                    Size size{pose.sx,pose.sy};
                    if(!emit(Face{slopeFace(size),c,size,pose.angle,pose.flipX,false},phase))return false;
                }
            }
        }
    }
    return true;
}
}
