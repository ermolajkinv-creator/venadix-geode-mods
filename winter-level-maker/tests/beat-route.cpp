#include "../src/beat-route.hpp"
#include <cassert>
#include <limits>
using winter::clicks::Take;

int main() {
    Take take;
    take.input(false, 12.0, {120,15}, true, false);
    assert(take.beats.empty());
    take.input(true, 12.13, {166.25f,15}, true, false);
    take.input(true, 12.15, {173,19}, false, false); // A held keyboard or touch input.
    assert(take.beats.size() == 1 && !take.beats[0].obstacle);
    take.input(false, 12.18, {184,33}, false, false);
    take.observe(12.23, {201,51});
    take.observe(12.25, {211,63});
    assert(take.beats[0].press.x == 166.25f && take.beats[0].obstacle->x == 201);
    assert(take.beats[0].obstacle->y == 7.5f);

    take.input(true, 12.27, {221,71}, false, false);
    take.input(false, 12.28, {226,74}, false, false);
    take.input(true, 12.30, {237,76}, false, false);
    assert(take.beats.size() == 3 && !take.beats[1].obstacle);
    take.observe(12.39, {314,69}); // Actual position after a speed change.
    assert(take.beats.back().obstacle->x == 314 && take.beats.back().obstacle->y == 69);
    take.input(false, 12.41, {324,63}, false, false);
    take.input(true, 0, {1,15}, true, false); // A new attempt cannot append to this route.
    assert(take.finished && take.beats.size() == 3);

    Take inverted;
    inverted.input(true, 0, {400,125}, true, true);
    inverted.observe(.12, {365,85});
    assert(inverted.beats.front().obstacle->x == 365 && inverted.beats.front().obstacle->y == 132.5f);
    Take late;
    late.input(true, 0, {20,15}, true, false);
    late.observe(2., {420,115});
    assert(!late.beats.front().obstacle);
    late.input(false, 2.1, {421,120}, false, false);
    late.input(true, 2.2, {std::numeric_limits<float>::quiet_NaN(),15}, true, false);
    assert(late.beats.size() == 1);

    auto pattern = [](double start, double gap) {
        Take t;
        t.input(true, start, {0,15}, true, false);
        t.input(false, start+.05, {15,20}, false, false);
        t.input(true, start+gap, {120,15}, true, false);
        return t.pattern();
    };
    assert(pattern(0,.35) == pattern(20,.35));
    assert(pattern(0,.35) != pattern(0,.4));

    auto hop=[](Take& route,double t,float x,bool tapInAir=false) {
        route.input(true,t,{x,15},true,false);
        route.input(false,t+.035,{x+10,29},false,false);
        route.observe(t+.09,{x+28,52});
        route.observe(t+.20,{x+62,79});
        if(tapInAir) {
            route.input(true,t+.22,{x+70,77},false,false);
            route.input(false,t+.24,{x+78,73},false,false);
        }
        route.observe(t+.33,{x+103,57});
        route.observe(t+.48,{x+150,15});
    };
    Take route;
    hop(route,0,0);
    hop(route,.58,180);
    hop(route,1.16,360);
    hop(route,2.4,760);
    auto steps=terraces(route);
    assert(steps.size()==4 && steps[0].offset==0 && steps[1].offset==30 &&
           steps[2].offset==60 && steps[3].offset==30);
    assert(steps[0].platforms.size()==1 && steps[0].platforms[0].left==62);
    assert(steps[0].platforms[0].right>=route.beats[1].press.x);
    assert(steps[2].platforms.size()==2 && steps[2].platforms[0].right==steps[2].platforms[1].left);
    for(size_t i=0;i<steps.size();++i) {
        assert(!steps[i].spikes.empty());
        auto const& jump=route.beats[i];
        for(auto spike:steps[i].spikes)
            assert(spike.x>=jump.rising->x && spike.x+10.f<steps[i].platforms.front().left);
        assert(steps[i].platforms.front().left>jump.rising->x+15.f);
    }
    Take withAir;
    hop(withAir,0,0,true);
    auto air=terraces(withAir);
    assert(air.size()==2 && withAir.beats[1].press.x==70 && air[1].offset==0);
    assert(air[0].platforms.size()==1 && air[0].platforms[0].top==15 &&
           air[0].platforms[0].left==45 && air[0].platforms[0].right==86);
    Take partial;
    partial.input(true,0,{0,15},true,false);
    assert(terraces(partial).front().platforms.empty());
    route.beats[1].regularCube=false;
    for(auto const& step:terraces(route)) assert(step.platforms.empty() && step.offset==0);
    assert(terraces(inverted).front().platforms.empty());
}
