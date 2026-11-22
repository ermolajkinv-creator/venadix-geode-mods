#include "../placement.hpp"
#include <cassert>
using namespace venadix::layout;

static std::vector<Rect> shortcuts(float w,float h) {
    auto button=[&](float x,float y,float halfWidth,float down=10) {
        return Rect{w-x-halfWidth,h-y-down,w-x+halfWidth,h-y+10};
    };
    return {button(42,55,30,31),button(111,55,24),button(179,55,25),
            button(111,79,21),button(179,79,12),button(43,99,28),
            button(111,101,21),button(179,101,16)};
}

static void check(std::vector<Rect> const& menus,Rect area,std::vector<Rect> const& obstacles,
                  std::vector<Shift> const& shifts) {
    assert(menus.size()==shifts.size());
    for (size_t i=0;i<menus.size();++i) {
        auto r=menus[i].moved(shifts[i]);
        assert(area.contains(r));
        for (auto b:obstacles) assert(!b.intersects(r));
        for (size_t j=0;j<i;++j) assert(!menus[j].moved(shifts[j]).intersects(r));
    }
}

int main() {
    for (float width:{420.f,480.f,568.f,640.f,712.f,800.f}) {
        auto menus=shortcuts(width,320);
        Rect safe{12,4,width-12,316};
        std::vector<Rect> fixed{{0,0,width,88},{0,284,width,320}};
        auto original=arrange(menus,safe,fixed);
        check(menus,safe,fixed,original);
        for (auto s:original) assert(s.x==0 && s.y==0);

        // Raised sidebar on a phone: native edit buttons reach into all three rows.
        fixed.push_back({width-120,95,width,259});
        fixed.push_back({0,92,52,251});
        auto shifted=arrange(menus,safe,fixed);
        check(menus,safe,fixed,shifted);
        assert(shifted.front().x!=0 || shifted.front().y!=0);
        // Separately installed mods can occupy the old toolbar position too.
        auto withAddon=fixed;
        withAddon.push_back({width/2-33,246,width/2+31,263});
        std::vector<Rect> subset{menus[0],menus[2],menus[6]};
        check(subset,safe,withAddon,arrange(subset,safe,withAddon));
        // Switching modes moves the sidebar back down.
        fixed[2].top=190;
        auto restored=arrange(menus,safe,fixed);
        check(menus,safe,fixed,restored);
        assert(restored.front().x==0 && restored.front().y==0);
    }
    // No single rectangle fits. Both shortcuts can still be tapped at full size.
    Rect screen{0,0,120,40};
    std::vector<Rect> split{{0,0,40,40},{42,0,82,40}};
    std::vector<Rect> obstacle{{45,0,70,40}};
    check(split,screen,obstacle,arrange(split,screen,obstacle));
    // A single standalone mod and an asymmetric notch.
    std::vector<Rect> solo{{140,20,175,46}};
    check(solo,{14,5,153,80},{},arrange(solo,{14,5,153,80},{}));
    assert(arrange({},screen,{}).empty());
}
