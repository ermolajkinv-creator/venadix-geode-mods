#pragma once

#include "polygon.hpp"
#include <limits>

namespace circles {
    using geometry::Point;
    struct Bounds {
        float left=std::numeric_limits<float>::max(), right=-left;
        float bottom=left, top=-left;
        void include(Point p) {
            left=std::min(left,p.x); right=std::max(right,p.x);
            bottom=std::min(bottom,p.y); top=std::max(top,p.y);
        }
    };

    // The three colorable, non-solid Light 04 sprites in the editor.
    constexpr int blockFace=266, steepFace=699, shallowFace=700;
    constexpr bool isLightFace(int id) {
        return id==blockFace || id==steepFace || id==shallowFace;
    }

    struct Size { float width,height; };
    inline int slopeFace(Size unscaled) {
        return unscaled.width>=1.5f*unscaled.height ? shallowFace : steepFace;
    }

    struct Face {
        int id;
        Point center;
        Size size;
        float angle;
        bool flipX,flipY;

        Point point(float u,float v) const {
            float a=-angle*std::numbers::pi_v<float>/180.f;
            float x=u*size.width*(flipX?-1:1), y=v*size.height*(flipY?-1:1);
            return {center.x+x*std::cos(a)-y*std::sin(a),center.y+x*std::sin(a)+y*std::cos(a)};
        }
    };

    template<class Emit>
    void faces(Face const& source,bool spike,Emit emit) {
        if(!spike) {emit(source);return;}
        // The two native ramps meet at the spike tip, also after an editor flip or rotation.
        for(int side : {-1,1}) {
            auto half=source;
            half.center=source.point(.25f*side,0);
            half.size.width*=.5f;
            if(side>0)half.flipX=!half.flipX;
            emit(half);
        }
    }

    // Four color channels travel through a repeating diamond on the editor grid.
    // Anchor it to world coordinates so applying to a later section keeps the same phase.
    inline int phaseAt(Point p) {
        auto folded=[](float coord) {
            int cell=int(std::floor(std::fmod(double(coord)/30.,8.)));
            return std::abs((cell+8)%8-4);
        };
        return (folded(p.x)+folded(p.y))%4;
    }
}
