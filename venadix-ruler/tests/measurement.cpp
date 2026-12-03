#include "../src/measurement.hpp"
#include <cassert>

int main() {
    using namespace ruler;
    Bounds a{0,0,2,2}, b{5,6,7,8};
    auto pair = measurePair(a,b);
    assert(pair.gapX == 3 && pair.gapY == 4 && pair.edgeGap == 5);
    assert(std::abs(*pair.angleDegrees - std::atan2(6.,5.) * 180 / std::numbers::pi) < .00001);
    assert(measurePair(b,a).angleDegrees == pair.angleDegrees);
    assert(!measurePair(a,a).angleDegrees && measurePair(a,a).edgeGap == 0);
    assert(*measurePair(a,{0,20,2,22}).angleDegrees == 90);
    assert(*measurePair(a,{20,0,22,2}).angleDegrees == 0);
    assert(*measurePair(a,{2,-2,4,0}).angleDegrees == 135);
    assert(measurePair(a,{2,.5,4,1.5}).edgeGap == 0);
    assert(displayLength(60,true) == 2 && displayLength(60,false) == 60);
}
