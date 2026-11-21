#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace geometry {
    struct Point {
        float x, y;
        Point operator+(Point b) const { return {x+b.x,y+b.y}; }
        Point operator*(float s) const { return {x*s,y*s}; }
    };
    using Polygon = std::vector<Point>;

    inline float cross(Point a, Point b, Point p) {
        return (b.x-a.x)*(p.y-a.y) - (b.y-a.y)*(p.x-a.x);
    }

    inline Polygon clip(Polygon subject, Polygon const& outline) {
        for (size_t i = 0; i < outline.size() && !subject.empty(); ++i) {
            auto a = outline[i], b = outline[(i+1) % outline.size()];
            Polygon result;
            auto prev = subject.back();
            float d = cross(a,b,prev);
            for (auto p : subject) {
                float next = cross(a,b,p);
                if ((d < 0) != (next < 0)) {
                    float t = d/(d-next);
                    result.push_back({prev.x+(p.x-prev.x)*t, prev.y+(p.y-prev.y)*t});
                }
                if (next >= 0) result.push_back(p);
                prev = p;
                d = next;
            }
            subject = std::move(result);
        }
        return subject;
    }

    template<class Pose,class PointT,class Size>
    auto trianglePieces(PointT a, PointT b, PointT c, Size triangle) {
        auto length = [](PointT p, PointT q) { return std::hypot(p.x-q.x,p.y-q.y); };
        float ab = length(a,b), bc = length(b,c), ca = length(c,a);
        // Keep right triangles as one native object. Split all others at the
        // altitude of their longest edge, so both right triangles fit inside.
        auto right = [](float l, float m, float n) { return std::abs(l*l+m*m-n*n) <= .00002f*n*n; };
        if (right(bc,ca,ab)) { std::swap(b,c); }
        else if (!right(ab,bc,ca) && !right(ca,ab,bc)) {
            if (bc >= ab && bc >= ca) { auto p=a; a=b; b=c; c=p; }
            else if (ca >= ab) { auto p=b; b=a; a=c; c=p; }
        }
        if ((b.x-a.x)*(c.y-a.y) < (b.y-a.y)*(c.x-a.x)) std::swap(a,b);
        float len = length(a,b);
        if (len < .001f) return std::array<std::pair<PointT,Pose>,2>{};
        PointT dir{(b.x-a.x)/len,(b.y-a.y)/len};
        PointT normal{-dir.y,dir.x};
        float height = (c.x-a.x)*normal.x + (c.y-a.y)*normal.y;
        float foot = std::clamp((c.x-a.x)*dir.x + (c.y-a.y)*dir.y,0.f,len);
        float angle = std::atan2(-dir.y,dir.x)*180.f/std::numbers::pi_v<float>;
        using Piece = std::pair<PointT,Pose>;
        return std::array{
            Piece{a+dir*(foot*.5f)+normal*(height*.5f),{foot/triangle.width,height/triangle.height,angle,false}},
            Piece{a+dir*((foot+len)*.5f)+normal*(height*.5f),{(len-foot)/triangle.width,height/triangle.height,angle,true}}
        };
    }

}
