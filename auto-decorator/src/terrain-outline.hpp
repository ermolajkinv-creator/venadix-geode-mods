#pragma once

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace classic {
    struct Span { double from, to; };

    // Convex block and slope footprints in editor coordinates. A border is visible wherever
    // a point immediately outside it is outside every selected footprint, including at holes.
    class TerrainOutline {
    public:
        struct Side { double x, y, inwardX, inwardY; };

    private:
        struct Face {
            std::vector<Side> sides;
            double x0, x1, y0, y1, prefixEnd;
        };
        std::vector<Face> faces;
        bool byY = false;
        static constexpr double epsilon = .001;

    public:
        bool empty() const { return faces.empty(); }
        void add(std::vector<Side> sides) {
            if (sides.size() < 3) return;
            auto p = sides.front();
            Face face{std::move(sides), p.x, p.x, p.y, p.y, 0.};
            for (auto const& s : face.sides) {
                face.x0 = std::min(face.x0,s.x); face.x1 = std::max(face.x1,s.x);
                face.y0 = std::min(face.y0,s.y); face.y1 = std::max(face.y1,s.y);
            }
            faces.push_back(std::move(face));
        }
        void prepare() {
            if (empty()) return;
            auto const& first = faces.front();
            double x0=first.x0,x1=first.x1,y0=first.y0,y1=first.y1;
            for (auto const& f : faces) {
                x0=std::min(x0,f.x0); x1=std::max(x1,f.x1);
                y0=std::min(y0,f.y0); y1=std::max(y1,f.y1);
            }
            byY = y1-y0 > x1-x0;
            std::sort(faces.begin(),faces.end(),[this](auto const& a,auto const& b){
                return byY ? a.y0<b.y0 : a.x0<b.x0;
            });
            double end = byY ? y0 : x0;
            for (auto& f : faces) f.prefixEnd=end=std::max(end,byY?f.y1:f.x1);
        }
        std::vector<Span> exposed(double x,double y,double tx,double ty,double nx,double ny,double length) const {
            double ex=x+tx*length,ey=y+ty*length;
            double x0=std::min(x,ex)-epsilon,x1=std::max(x,ex)+epsilon;
            double y0=std::min(y,ey)-epsilon,y1=std::max(y,ey)+epsilon;
            auto it=std::lower_bound(faces.begin(),faces.end(),byY?y0:x0,
                [](Face const& f,double start){return f.prefixEnd<start;});
            std::vector<Span> covered;
            for (;it!=faces.end() && (byY?it->y0<=y1:it->x0<=x1);++it) {
                if (it->x1<x0 || it->x0>x1 || it->y1<y0 || it->y0>y1) continue;
                // Intersect the edge with each inward half-plane. On a coincident side the
                // outward direction decides whether this is our own face or a covering face.
                double lo=0.,hi=length;
                for (auto const& side:it->sides) {
                    double d=(x-side.x)*side.inwardX+(y-side.y)*side.inwardY;
                    double rate=tx*side.inwardX+ty*side.inwardY;
                    if (std::abs(rate)*length<epsilon) {
                        if (d < -epsilon || (std::abs(d)<=epsilon && nx*side.inwardX+ny*side.inwardY>=0.)) {
                            hi=lo; break;
                        }
                    } else if (rate>0.) lo=std::max(lo,-d/rate);
                    else hi=std::min(hi,-d/rate);
                    if (hi-lo<=epsilon) break;
                }
                if (hi-lo>epsilon) covered.push_back({lo,hi});
            }
            std::sort(covered.begin(),covered.end(),[](Span a,Span b){return a.from<b.from;});
            std::vector<Span> result;
            double cursor=0.;
            for (auto span:covered) {
                if (span.from>cursor+epsilon) result.push_back({cursor,span.from});
                cursor=std::max(cursor,span.to);
            }
            if (length>cursor+epsilon) result.push_back({cursor,length});
            return result;
        }
    };
}
