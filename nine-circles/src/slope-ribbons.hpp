#pragma once

#include "modern.hpp"

namespace circles::modern {
// An exposed ramp identifies which side of its connected structure to follow.
// A floor is sampled from above and a ceiling from below. Steep components
// use the same calculation in a quarter-turned coordinate system.
class SlopeProfile {
    std::array<float,4> extent{};
    bool sideways() const {return extent[2]+extent[3]>(extent[0]+extent[1])*1.001f;}
    Point local(Point p) const {return sideways()?Point{p.y,-p.x}:p;}

    struct Guide {
        Point a,b;
        bool upper;
        float maxRight=0;
        float at(float x) const {return std::lerp(a.y,b.y,(x-a.x)/(b.x-a.x));}
    };
    std::vector<Guide> guides;
public:
    void observe(Face const& ramp,Borders const& border) {
        auto a=ramp.point(-.5f,-.5f),b=ramp.point(.5f,.5f);
        if(ramp.flipX==ramp.flipY)std::swap(a,b);
        auto e=edge(a,b);
        border.exposed(e,[&](Span span) {
            Point d=e.along*(span.hi-span.lo);
            if(std::abs(d.x)>.005f)extent[d.x<0]+=std::abs(d.x);
            if(std::abs(d.y)>.005f)extent[2+(d.y<0)]+=std::abs(d.y);
        });
    }

    void add(Polygon const& hull,Borders const& border) {
        int axis=sideways()?2:0;
        for(size_t i=0;i<hull.size();++i) {
            auto e=edge(hull[i],hull[(i+1)%hull.size()]);
            border.exposed(e,[&](Span span) {
                auto a=local(e.at(span.lo,0)),b=local(e.at(span.hi,0));
                bool upper=a.x>b.x;
                if(std::abs(a.x-b.x)<.005f || extent[axis+upper]==0)return;
                if(upper)std::swap(a,b);
                guides.push_back({a,b,upper});
            });
        }
    }
    void finish() {
        std::sort(guides.begin(),guides.end(),[](Guide a,Guide b){return a.a.x<b.a.x;});
        float end=-std::numeric_limits<float>::max();
        for(auto& g:guides)g.maxRight=end=std::max(end,g.b.x);
    }
    bool active() const {return !guides.empty();}

    template<class Emit>
    bool draw(Polygon const& hull,int triangle,Emit emit) const {
        if(!active())return ribbons(hull,triangle,emit);
        Polygon poly; Bounds box;
        for(auto p:hull){p=local(p);poly.push_back(p);box.include(p);}
        auto first=std::lower_bound(guides.begin(),guides.end(),box.left,
            [](Guide const& g,float x){return g.maxRight<x;});
        std::vector<Guide const*> nearby;
        std::vector<float> cuts{box.left,box.right};
        for(auto it=first;it!=guides.end() && it->a.x<box.right;++it) {
            if(it->b.x<=box.left)continue;
            nearby.push_back(&*it);
            if(it->a.x>box.left)cuts.push_back(it->a.x);
            if(it->b.x<box.right)cuts.push_back(it->b.x);
        }
        std::sort(cuts.begin(),cuts.end());
        auto world=[&](Face f,int phase,bool filament) {
            if(sideways()){f.center={-f.center.y,f.center.x};f.angle-=90.f;}
            return emit(f,phase,filament);
        };
        for(size_t i=1;i<cuts.size();++i) {
            float a=cuts[i-1],b=cuts[i],mid=(a+b)*.5f;
            if(b-a<.001f)continue;
            auto slab=geometry::clip(poly,{{a,box.bottom},{b,box.bottom},{b,box.top},{a,box.top}});
            if(slab.size()<3)continue;
            // A convex tile occupies one interior interval at the slab midpoint.
            float lo=box.top,hi=box.bottom;
            for(size_t j=0;j<poly.size();++j) {
                auto p=poly[j],q=poly[(j+1)%poly.size()];
                if((p.x<mid)==(q.x<mid))continue;
                float y=std::lerp(p.y,q.y,(mid-p.x)/(q.x-p.x));
                lo=std::min(lo,y);hi=std::max(hi,y);
            }
            if(lo>hi)continue;
            float center=(lo+hi)*.5f;
            Guide const* roof=nullptr; Guide const* floor=nullptr;
            for(auto g:nearby) {
                if(mid<g->a.x || mid>g->b.x)continue;
                float y=g->at(mid);
                if(g->upper && y>=center-.005f && (!roof || y<roof->at(mid)))roof=g;
                if(!g->upper && y<=center+.005f && (!floor || y>floor->at(mid)))floor=g;
            }
            for(auto g:{roof,floor}) {
                if(!g)continue;
                Polygon region=slab;
                if(roof && floor) {
                    // Both contours meet at equal depth. Intersect each half
                    // with the bisector even when a tile straddles the join.
                    float l=(roof->at(a)+floor->at(a))*.5f,r=(roof->at(b)+floor->at(b))*.5f;
                    float top=std::max({box.top,l,r})+1,bottom=std::min({box.bottom,l,r})-1;
                    region=geometry::clip(slab,g->upper?Polygon{{a,l},{b,r},{b,top},{a,top}}:
                                                        Polygon{{a,bottom},{b,bottom},{b,r},{a,l}});
                }
                if(!ribbonSlab(region,triangle,a,b,g->at(a),g->at(b),g->upper?-1:1,3.f,world))return false;
            }
        }
        return true;
    }
};
}
