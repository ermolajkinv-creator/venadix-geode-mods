#include "../src/fit.hpp"
#include <cassert>
#include <array>
using namespace classic_editor;

int main() {
    // At 100% the old port applied half the panel width a second time.
    for (float width : {355.f, 480.f, 569.f, 720.f}) {
        Span screen{2.f, width - 2.f};
        Span left{-43.f, 47.f}, right{width - 47.f, width + 43.f};
        Span copy{width - 105.f, width + 105.f};
        for (auto menu : {left, right, copy}) {
            float dx = shift(menu, screen);
            assert(menu.min + dx >= screen.min && menu.max + dx <= screen.max);
            assert(shift({menu.min + dx, menu.max + dx}, screen) == 0.f);
        }
        assert(shift({20,150},screen) == 0.f);
    }
    assert(shrink({0,400},{0,60},{0,300},{0,100}) == .75f);
    assert(shrink({0,40},{0,90},{0,300},{0,45}) == .5f);
    for (unsigned extras : {1u, 3u, 6u}) {
        float previousY = 100.f;
        for (unsigned i=0; i<3+extras; ++i) {
            auto s = slot(i, extras, 90, 90);
            assert(s.x-s.width/2 >= 0 && s.x+s.width/2 <= 90);
            assert(s.y-s.height/2 >= 0 && s.y+s.height/2 <= 90);
            if(i < 3) { assert(s.y < previousY); previousY = s.y; }
            else assert(s.x-s.width/2 > slot(0, extras, 90, 90).x + slot(0, extras, 90, 90).width/2);
        }
    }
}
