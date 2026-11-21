#pragma once

#include "polygon.hpp"
#include <limits>

namespace circles {
    using geometry::Point;
    using geometry::Polygon;
    struct Bounds {
        float left=std::numeric_limits<float>::max(), right=-left;
        float bottom=left, top=-left;
        void include(Point p) {
            left=std::min(left,p.x); right=std::max(right,p.x);
            bottom=std::min(bottom,p.y); top=std::max(top,p.y);
        }
    };

    struct Size { float width,height; };
    struct Pose { float sx,sy,angle; bool flipX; };

    // Mirror each quadrant of the same diamond lattice. Adjacent blocks and
    // reflected slopes share one continuous set of bands in level coordinates.
    template<class Emit>
    bool bands(Polygon const& hull, Point origin, Emit emit) {
        constexpr float quadrant=60.f, pitch=15.f, thickness=7.5f;
        Bounds b;
        for (auto p:hull) b.include(p);
        int x0=int(std::floor((b.left-origin.x)/quadrant));
        int x1=int(std::ceil((b.right-origin.x)/quadrant));
        int y0=int(std::floor((b.bottom-origin.y)/quadrant));
        int y1=int(std::ceil((b.top-origin.y)/quadrant));
        for (int x=x0;x<x1;++x) for (int y=y0;y<y1;++y) {
            bool mirrorX=x%2!=0, mirrorY=y%2!=0;
            auto world=[&](float u,float v) -> Point {
                return {origin.x+x*quadrant+(mirrorX?quadrant-u:u),
                        origin.y+y*quadrant+(mirrorY?quadrant-v:v)};
            };
            for(int ring=0;ring<8;++ring) {
                float inner=ring*pitch+2.f, outer=inner+thickness;
                Polygon strip{{0,inner},{inner,0},{outer,0},{0,outer}};
                static const Polygon square{{0,0},{quadrant,0},{quadrant,quadrant},{0,quadrant}};
                strip=geometry::clip(std::move(strip),square);
                for(auto& p:strip)p=world(p.x,p.y);
                if(mirrorX!=mirrorY)std::reverse(strip.begin(),strip.end());
                strip=geometry::clip(std::move(strip),hull);
                for(size_t i=2;i<strip.size();++i) {
                    if(geometry::cross(strip[0],strip[i-1],strip[i])<.002f)continue;
                    if(!emit(ring%4,strip[0],strip[i-1],strip[i]))return false;
                }
            }
        }
        return true;
    }
}
