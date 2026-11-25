#include "../src/studio-model.hpp"
#include <cassert>
using namespace winterbeat::studio;
bool near(float a, float b) { return std::abs(a - b) < .001f; }
int main() {
    std::vector<Frame> keys{{0, {}, 0}, {1.5f, {60, -30}, 45}, {3.f, {60, 60}, -45}};
    auto mid = pose(keys, .75f);
    assert(near(mid.offset.x, 30) && near(mid.offset.y, -15) && near(mid.angle, 22.5f));
    assert(near(pose(keys, 1.5f).angle, 45) && near(pose(keys, 5).offset.y, 60));
    auto turn = rotate({0, 15}, 90);
    assert(near(turn.x, 15) && near(turn.y, 0));
    std::vector<Point> line{{0, 0}, {3, 0}, {3, 0}, {10, 0}, {10, 12}};
    auto marks = stamps(line, 6, 1.3f, 35, 100);
    assert(marks.size() == 4 && near(marks[1].pos.x, 6) && near(marks[2].pos.y, 2) && near(marks[3].pos.y, 8));
    auto same = stamps({{0, 0}, {10, 0}, {10, 12}}, 6, 1.3f, 35, 100);
    for (size_t i = 0; i < marks.size(); ++i) {
        assert(marks[i].scale == 1.3f && std::abs(marks[i].angle) <= 35 && near(marks[i].angle, same[i].angle));
    }
    assert(stamps(line, 6, 1, 0, 2).size() == 2 && stamps({}, 6, 1, 0, 100).empty());
    std::vector<Point> box{{0, 0}, {30, 0}, {30, 30}, {0, 30}};
    auto lit = lighting(box, {15, 40}, 60);
    assert(lit.size() == 1 && lit.front().a.y == 30 && near(lit.front().power, 5.f / 6));
    std::reverse(box.begin(), box.end());
    assert(near(lighting(box, {15, 40}, 60).at(0).power, 5.f / 6));
    assert(lighting(box, {15, 100}, 60).empty() && lighting(box, {15, 15}, 60).empty());
    assert(lighting(box, {40, 40}, 60).size() == 2);
    assert(lighting({{0, 0}, {30, 0}, {30, 30}}, {5, 25}, 60).size() == 1);
    Point from{10, 10}, to{10, 90};
    assert(near(wavePhase(from, from, to, false), 0) && near(wavePhase(to, from, to, false), 1));
    assert(near(wavePhase({10, 50}, from, to, true), 0) && near(wavePhase(to, from, to, true), 1));
    assert(near(wavePhase({10, 30}, from, to, true), wavePhase({10, 70}, from, to, true)));
    assert(near(wavePhase({10, 30}, to, from, false), .75));
}
