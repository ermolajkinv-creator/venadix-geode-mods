#include "../src/arc.hpp"
#include <cassert>
int main() {
    for (auto end : {ribbon::Point{30,0},{0,30},{31,53},{-25,10}}) {
        for (double rise : {-60.,0.,60.}) {
            ribbon::Arc curve{{0.,0.},end,rise};
            auto first=curve.point(0),last=curve.point(1),mid=curve.point(.5);
            assert(first.x==0 && first.y==0 && last.x==end.x && last.y==end.y);
            double dx=mid.x-end.x*.5,dy=mid.y-end.y*.5;
            assert(std::abs(std::hypot(dx,dy)-std::abs(rise))<1e-8);
            assert(std::abs(end.x*dx+end.y*dy)<1e-8);
            assert(curve.segments()>=4 && curve.segments()<=128);
        }
    }
    ribbon::Arc longArc{{0,0},{1000000,1000000},30};
    assert(longArc.segments()==128);
}
