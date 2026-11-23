#include "../src/motion-timeline.hpp"
#include <cassert>

using namespace motion;
static void check(Point p, double x, double y) {
    assert(std::abs(p.x - x) < 1e-7 && std::abs(p.y - y) < 1e-7);
}

int main() {
    Events a, b;
    // Overlapping group IDs, two zero-time moves at the same timestamp, then a return.
    addMove(a, 2, 4, 1, [](double u) { return Point{120*u, 0}; });
    addMove(b, 4, 2, 32, [](double u) { return Point{0, 60*u*u}; });
    addMove(a, 4, 0, 1, [](double) { return Point{-15, 0}; });
    addMove(b, 4, 0, 1, [](double) { return Point{0, 10}; });
    addMove(a, 6, 1, 1, [](double u) { return Point{-120*u, 0}; });
    merge(a, b);
    auto track = build(a);
    check(at(track, 20), -15, 70);
    check(at(track, 5), 75, 25);
    check(at(track, 4), 45, 10);
    check(at(track, 3.5), 45, 0);
    check(at(track, 2), 0, 0);
    check(at(track, 0), 0, 0);
    check(at(track, 6), 105, 70);
    check(at({}, 2), 0, 0);
    Events instant;
    addMove(instant, 0, 0, 1, [](double) { return Point{30, -30}; });
    check(at(build(instant), 0), 30, -30);
    Events elastic;
    addMove(elastic, 81, 1, 2, [](double u) { return Point{u == .5 ? 45. : 30., 0}; });
    check(at(build(elastic), 81.5), 45, 0);
    check(at(build(elastic), 82), 30, 0);
}
