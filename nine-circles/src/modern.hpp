#pragma once

#include "pattern.hpp"
#include <map>
#include <numeric>
#include <optional>

namespace circles::modern {
using geometry::Polygon;
constexpr int glowSprite=503;

inline Polygon outline(Face const& f,bool spike) {
    Polygon p{f.point(-.5f,-.5f),f.point(.5f,-.5f),f.point(spike?0.f:.5f,.5f)};
    if(f.id==blockFace && !spike)p.push_back(f.point(-.5f,.5f));
    if(f.flipX!=f.flipY)std::reverse(p.begin(),p.end());
    return p;
}

inline Point delta(Point a,Point b) {return {a.x-b.x,a.y-b.y};}
inline float dot(Point a,Point b) {return a.x*b.x+a.y*b.y;}

// Project coincident, oppositely facing edges onto one axis. This also handles
// a long slope base sitting on two blocks, and a partially covered edge.
struct Edge {
    Point start,along,inward;
    float length;
    using Key=std::pair<int,long long>;
    Key key;
    bool reversed;
    float coordinate;
    Point at(float t,float depth) const {return start+along*t+inward*depth;}
};

inline Edge edge(Point a,Point b) {
    auto d=delta(b,a);
    float length=std::hypot(d.x,d.y);
    Point along=length>0?d*(1.f/length):Point{1,0};
    auto tick=std::lround(std::atan2(along.y,along.x)*18000.f/std::numbers::pi_v<float>);
    int angle=int((tick%18000+18000)%18000);
    float rad=angle*std::numbers::pi_v<float>/18000.f;
    Point axis{std::cos(rad),std::sin(rad)};
    auto offset=std::llround(dot(a,{-axis.y,axis.x})*10.);
    return {a,along,{-along.y,along.x},length,{angle,offset},dot(along,axis)<0,dot(a,axis)};
}
inline std::vector<size_t> components(std::vector<Polygon> const& hulls) {
    using Vertex=std::pair<long long,long long>;
    struct Contact {float low,high;size_t owner;};
    std::vector<size_t> parent(hulls.size());
    std::iota(parent.begin(),parent.end(),size_t{0});
    auto root=[&](size_t i) {
        while(parent[i]!=i) {parent[i]=parent[parent[i]];i=parent[i];}
        return i;
    };
    std::map<Vertex,size_t> vertices;
    std::map<Edge::Key,std::vector<Contact>> edges;
    for(size_t i=0;i<hulls.size();++i) {
        auto const& poly=hulls[i];
        for(size_t j=0;j<poly.size();++j) {
            auto a=poly[j];
            auto [v,added]=vertices.emplace(Vertex{std::llround(a.x*100.),std::llround(a.y*100.)},i);
            if(!added)parent[root(i)]=root(v->second);
            auto e=edge(a,poly[(j+1)%poly.size()]);
            float low=e.coordinate-(e.reversed?e.length:0);
            edges[e.key].push_back({low,low+e.length,i});
        }
    }
    for(auto& [line,contacts]:edges) {
        std::sort(contacts.begin(),contacts.end(),[](Contact a,Contact b){return a.low<b.low;});
        auto run=contacts.front();
        for(auto const& c:contacts) {
            if(c.low<=run.high+.01f) {
                parent[root(c.owner)]=root(run.owner);
                run.high=std::max(run.high,c.high);
            } else run=c;
        }
    }
    for(size_t i=0;i<parent.size();++i)parent[i]=root(i);
    return parent;
}

struct Span {float lo,hi;};

class Borders {
    using Sides=std::array<std::vector<Span>,2>;
    std::map<Edge::Key,Sides> lines;
public:
    void add(Polygon const& p) {
        for(size_t i=0;i<p.size();++i) {
            auto e=edge(p[i],p[(i+1)%p.size()]);
            if(e.length<.02f)continue;
            float b=e.coordinate+(e.reversed?-e.length:e.length);
            lines[e.key][e.reversed].push_back({std::min(e.coordinate,b),std::max(e.coordinate,b)});
        }
    }
    void finish() {
        for(auto& [key,sides]:lines)for(auto& spans:sides) {
            std::sort(spans.begin(),spans.end(),[](Span a,Span b){return a.lo<b.lo;});
            size_t used=0;
            for(auto s:spans) {
                if(used && s.lo<=spans[used-1].hi+.02f)spans[used-1].hi=std::max(spans[used-1].hi,s.hi);
                else spans[used++]=s;
            }
            spans.resize(used);
        }
    }
    template<class Emit>
    void exposed(Edge const& e,Emit emit) const {
        auto line=lines.find(e.key);
        if(line==lines.end())return;
        float low=e.coordinate-(e.reversed?e.length:0),high=low+e.length;
        auto gap=[&](float a,float b) {
            if(b-a>.04f)emit(e.reversed?Span{high-b,high-a}:Span{a-low,b-low});
        };
        auto const& opposite=line->second[!e.reversed];
        auto it=std::lower_bound(opposite.begin(),opposite.end(),low,[](Span s,float x){return s.hi<x;});
        float cursor=low;
        for(;it!=opposite.end() && it->lo<high;++it) {
            gap(cursor,std::min(high,it->lo));
            cursor=std::max(cursor,it->hi);
        }
        gap(cursor,high);
    }
};

// Fit the bright edge and its inward fade inside both end corners.
inline std::optional<Face> rail(Polygon const& p,Edge const& e,Span span,float inset,float depth,int id) {
    if(depth<.02f)return {};
    for(float height:{inset,inset+depth}) {
        auto start=e.at(0,height);
        for(size_t i=0;i<p.size();++i) {
            auto a=p[i],b=p[(i+1)%p.size()];
            float distance=geometry::cross(a,b,start);
            auto side=delta(b,a);
            float rate=side.x*e.along.y-side.y*e.along.x;
            if(std::abs(rate)<.0001f) {if(distance<-.005f)return {};continue;}
            float hit=-distance/rate;
            if(rate>0)span.lo=std::max(span.lo,hit);
            else span.hi=std::min(span.hi,hit);
        }
    }
    if(span.hi-span.lo<.035f)return {};
    return Face{id,e.at((span.lo+span.hi)*.5f,inset+depth*.5f),{span.hi-span.lo,depth},
        -std::atan2(e.along.y,e.along.x)*180.f/std::numbers::pi_v<float>,false,false};
}

struct Pose {float sx,sy,angle;bool flipX;};

struct RibbonGuide {
    float left,right,startY,endY;
    int inward;
    float inset;
    bool sideways=false;

    float height(float x) const {return std::lerp(startY,endY,(x-left)/(right-left));}
    Face world(Face f) const {
        if(sideways){f.center={-f.center.y,f.center.x};f.angle-=90.f;}
        return f;
    }
};
inline constexpr float ribbonPitch=28.f;
inline constexpr auto plainRibbons=[](Polygon const&,RibbonGuide,float,float){return true;};

// Draw parallel stripes in one vertical slab. Heights at the two x limits
// describe the guide. The same row and filament always use the same channels.
template<class Emit,class Accent>
bool ribbonSlab(Polygon const& slice,int triangle,RibbonGuide guide,Emit& emit,Accent& accents) {
    auto [x0,x1,a,b,inward,inset,sideways]=guide;
    if(slice.size()<3 || x1-x0<.001f)return true;
    float area=0;
    for(size_t i=2;i<slice.size();++i)area+=geometry::cross(slice[0],slice[i-1],slice[i]);
    if(area<.0001f)return true;
    float low=std::numeric_limits<float>::max(),high=-low;
    for(auto p:slice) {
        float depth=(p.y-guide.height(p.x))*inward-inset;
        low=std::min(low,depth);high=std::max(high,depth);
    }
    constexpr float pitch=ribbonPitch;
    auto bottom=static_cast<long long>(std::floor((low-9.f)/pitch));
    auto top=static_cast<long long>(std::ceil(high/pitch));
    if(top-bottom>80000 || !accents(slice,guide,low,high))return false;
    for(auto row=bottom;row<=top;++row)for(int filament:{0,1}) {
        float depth=inset+float(row*pitch)+(filament?7.2f:0.f),width=filament?1.15f:4.7f;
        float y=inward>0?depth:-depth-width;
        auto patch=geometry::clip({{x0,y+a},{x1,y+b},{x1,y+b+width},{x0,y+a+width}},slice);
        int phase=int(((row+filament)%4+4)%4);
        for(size_t i=2;i<patch.size();++i) {
            for(auto [c,pose]:geometry::trianglePieces<Pose>(patch[0],patch[i-1],patch[i],Size{1,1})) {
                if(pose.sx<.018f || pose.sy<.018f)continue;
                if(!emit(guide.world({triangle,c,{pose.sx,pose.sy},pose.angle,pose.flipX,false}),phase,filament!=0))return false;
            }
        }
    }
    return true;
}

template<class Emit,class Accent=decltype(plainRibbons)>
bool ribbons(Polygon const& hull,int triangle,Emit emit,Accent accents=plainRibbons) {
    Bounds bounds;
    for(auto p:hull)bounds.include(p);
    constexpr float fold=75;
    auto first=static_cast<long long>(std::floor(bounds.left/fold));
    auto last=static_cast<long long>(std::ceil(bounds.right/fold));
    if(last-first>80000)return false;
    for(auto lane=first;lane<last;++lane) {
        float x0=std::max(bounds.left,float(lane*fold)),x1=std::min(bounds.right,float((lane+1)*fold));
        float sign=lane%2==0?1.f:-1.f;
        auto crest=[&](float x){return (sign<0?45.f:0.f)+sign*.6f*(x-float(lane*fold));};
        auto slice=geometry::clip(hull,{{x0,bounds.bottom},{x1,bounds.bottom},{x1,bounds.top},{x0,bounds.top}});
        if(!ribbonSlab(slice,triangle,{x0,x1,crest(x0),crest(x1),1,0},emit,accents))return false;
    }
    return true;
}
}
