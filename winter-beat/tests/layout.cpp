#include "../src/bpm-layout.hpp"
#include <cassert>
#include <limits>
int main() {
    using winterbeat::layout::plan;
    for (double bpm : {40.,85.5,120.,217.,300.}) {
        for (double offset : {-2.25,0.,20.5}) {
            auto beats=plan(bpm,8,.25,offset);
            assert(beats && beats->size()==32 && beats->front().time>=1.-1e-8);
            double last=-2; bool prevPad=false;
            for (auto b:*beats) {
                double n=(b.time+offset-.25)*bpm/60;
                assert(std::abs(n-std::round(n))<1e-7);
                assert(b.downbeat==(std::lround(n)%4==0));
                if (b.spikes) { assert(b.time-last+1e-8 >= (prevPad ? 1.15 : .75)); last=b.time; prevPad=b.pad; }
            }
            assert(last>0);
        }
    }
    auto longRun=*plan(120,16,0,0);
    assert(std::any_of(longRun.begin(),longRun.end(),[](auto autoBeat) { return autoBeat.pad && autoBeat.spikes; }));
    assert(plan(120,1,1.25,0)->front().time==1.25);
    assert(plan(120,64,0,0)->size()==256);
    assert(!plan(0,8,0,0) && !plan(120,65,0,0) && !plan(120,0,0,0));
    assert(!plan(std::numeric_limits<double>::quiet_NaN(),8,0,0));
    assert(!plan(120,1,0,std::numeric_limits<double>::infinity()));
}
