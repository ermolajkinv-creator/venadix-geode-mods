#include "../src/pulse.hpp"
#include <cassert>
#include <sstream>
#include <string>

using namespace winterbeat;

int main() {
    assert(audioStart(20, 3.125) == 23125);
    assert(levelTime(23125, 3.125) == 20);
    assert(audioStart(1, -2) == 0 && levelTime(0, -2) == 2);
    assert(audioStart(5.125, -2) == 3125 && levelTime(3125, -2) == 5.125);
    assert(!audioStart(INFINITY, 0) && !audioStart(NAN, 0) && !audioStart(5e7, 0));
    Take tempo{0, {0,500,1000,4000,4500,5000}};
    assert(tempo.recentBpm() == 120);
    Take sparse{0, {100,600}};
    assert(!sparse.recentBpm());
    Take half{0, {0,400,1000}};
    assert(half.recentBpm() == 120);
    Take take{1000, {}};
    assert(take.previewFinished(0) && !take.add(999));
    assert(take.add(1000) && !take.add(1000));
    assert(take.flash(999) == 0 && take.flash(1000) == 0);
    assert(take.flash(1020) > .79f && take.flash(1025) == 1 && take.flash(1090) == 1);
    assert(take.flash(1195) == .5f && !take.previewFinished(1299));
    assert(take.flash(1300) == 0 && take.previewFinished(1300));
    assert(take.add(1050) && !take.add(1049));
    assert(take.flash(1049) == 1 && take.flash(1050) == 0 && take.flash(1075) == 1);
    assert(!take.previewFinished(1300) && take.previewFinished(1350));
    Take full;
    for (Millis i = 0; i < Take::limit; ++i)
        assert(full.add(i));
    assert(!full.add(Take::limit));
    auto end = std::numeric_limits<Millis>::max();
    Take late{end - 80, {}};
    assert(late.add(end - 40) && late.flash(end) == 1 && !late.previewFinished(end));

    std::ostringstream data;
    writePulse(data, -15.25f, 135.5f, 3, 0, 137, 255, 29, 7);
    assert(data.str() == "1,1006,2,-15.2500,3,135.5000,36,1,20,3,7,0,8,137,9,255,"
                         "45,0.025,46,0.065,47,0.210,48,0,51,29,52,1,86,1,170,7;");
    writePulse(data, 90.f, 0.f, 0, 255, 0, 16, 29, 0);
    assert(data.str().find(";1,1006,2,90.0000,3,0.0000") != std::string::npos);
}
