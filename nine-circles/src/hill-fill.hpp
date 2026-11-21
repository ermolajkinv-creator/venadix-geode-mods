#pragma once

#include "pattern.hpp"
#include <map>
#include <set>
#include <tuple>

namespace circles::hills {
enum class Fill { Hills, FakePass, Outline };

inline long long snap(float x) {return std::llround(double(x)*100.);}
using Node=std::tuple<long long,long long,int>;
using Line=std::tuple<int,int,long long,long long>;

struct Ramp {
    Face face;
    Point peak,foot;
    int up,side;
    Node node() const {return {snap(peak.x),snap(peak.y),up};}
};

struct Chain {
    std::vector<Ramp> ramps;
    // Number of missing copies immediately before each real ramp.
    std::vector<int> gaps;
    bool ambiguous=false;
};

// Input includes only selected ramp faces on the same editor layers and groups.
// Pair two straight flanks at an actual shared apex. A virtual slope is allowed
// only between two real, collinear pieces separated by whole tile steps.
template<class Emit>
bool fill(std::vector<Face> const& faces,Fill mode,Emit emit) {
    if(mode==Fill::Outline)return true;
    std::map<Line,std::vector<Ramp>> lines;
    std::map<Node,unsigned> sides;
    for(auto const& f:faces) {
        auto a=f.point(-.5f,-.5f),b=f.point(.5f,.5f),corner=f.point(.5f,-.5f);
        if(std::abs(a.x-b.x)<.05f || std::abs(a.y-b.y)<.05f)continue;
        if(!((std::abs(corner.x-a.x)<.025f && std::abs(corner.y-b.y)<.025f) ||
             (std::abs(corner.x-b.x)<.025f && std::abs(corner.y-a.y)<.025f)))continue;
        int up=corner.y<(a.y+b.y)*.5f?1:-1;
        if(a.y*up<b.y*up)std::swap(a,b);
        int side=b.x<a.x?-1:1;
        double dx=double(b.x)-a.x,dy=double(b.y)-a.y,len=std::hypot(dx,dy);
        // A normalized line offset avoids an intercept amplified by steep slopes.
        Line line{up,side,std::llround(std::atan2(dy,dx)*10000),
            std::llround((dx*a.y-dy*a.x)/len*10)};
        Ramp r{f,a,b,up,side};
        lines[line].push_back(r);
        sides[r.node()] |= side<0?1u:2u;
    }

    std::map<Node,std::array<Chain,2>> peaks;
    for(auto& [line,ramps]:lines) {
        std::sort(ramps.begin(),ramps.end(),[](Ramp const& a,Ramp const& b) {
            return a.up*a.peak.y>b.up*b.peak.y;
        });
        Chain* active=nullptr;
        for(auto const& r:ramps) {
            if(sides.at(r.node())==3) {
                active=&peaks[r.node()][r.side>0];
                // Multiple overlapping flanks at the same peak are ambiguous.
                if(!active->ramps.empty()){active->ambiguous=true;active=nullptr;continue;}
            }
            if(!active)continue;
            int missing=0;
            if(!active->ramps.empty()) {
                auto const& prev=active->ramps.back();
                auto gapX=r.peak.x-prev.foot.x,gapY=r.peak.y-prev.foot.y;
                if(std::abs(gapX)>.025f || std::abs(gapY)>.025f) {
                    float dx=prev.foot.x-prev.peak.x,dy=prev.foot.y-prev.peak.y;
                    double steps=double(gapX)/dx;
                    if(mode!=Fill::FakePass || steps<.99 || steps>40000) {active=nullptr;continue;}
                    missing=int(std::round(steps));
                    if(std::abs(gapX-missing*dx)>.025f || std::abs(gapY-missing*dy)>.025f) {
                        active=nullptr;continue;
                    }
                }
            }
            active->ramps.push_back(r);active->gaps.push_back(missing);
        }
    }

    for(auto const& [node,pair]:peaks) {
        auto const& left=pair[0];auto const& right=pair[1];
        if(left.ambiguous || right.ambiguous || left.ramps.empty() || right.ramps.empty())continue;
        float base=left.ramps.back().foot.y;
        // Both selected feet establish the base, also for a floating structure.
        if(std::abs(base-right.ramps.back().foot.y)>.025f)continue;
        for(auto const& wing:pair)for(size_t i=0;i<wing.ramps.size();++i) {
            auto const& r=wing.ramps[i];
            auto column=[&](Face tile,Point foot,float width,bool bridge) {
                if(bridge && !emit(tile))return false;
                float height=(foot.y-base)*r.up;
                if(height<.025f)return true;
                if(width>1200000.f || height>1200000.f)return false;
                int cols=int(std::ceil((width-.002f)/30.f)),rows=int(std::ceil((height-.002f)/30.f));
                float x0=tile.center.x-width*.5f;
                for(int y=0;y<rows;++y)for(int x=0;x<cols;++x) {
                    float w=std::min(30.f,width-30.f*x),h=std::min(30.f,height-30.f*y);
                    Point p{x0+30.f*x+w*.5f,base+r.up*(30.f*y+h*.5f)};
                    if(!emit(Face{blockFace,p,{w,h},0,false,false}))return false;
                }
                return true;
            };
            if(i && wing.gaps[i]) {
                auto const& prev=wing.ramps[i-1];
                Point step{prev.foot.x-prev.peak.x,prev.foot.y-prev.peak.y};
                for(int j=1;j<=wing.gaps[i];++j) {
                    auto f=prev.face;f.center=f.center+step*float(j);
                    if(!column(f,prev.foot+step*float(j),std::abs(step.x),true))return false;
                }
            }
            if(!column(r.face,r.foot,std::abs(r.foot.x-r.peak.x),false))return false;
        }
    }
    return true;
}
}
