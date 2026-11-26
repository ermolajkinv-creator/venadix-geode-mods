#include "../route-edit.hpp"
#include <cassert>
using namespace wintertools::motion;

void editGeometry() {
    Draft d{{{1, 2, 3, true}, {4, 0, 1, true}}, true, 4};
    auto end = endpoint(d.steps, 2);
    auto midpoint = sample(d.steps, 1.5, false);
    assert(!splitKey(d, .05));
    assert(d.steps[0].dx == midpoint.x && d.steps[0].dy == midpoint.y && d.steps[1].curved);
    assert(std::abs(endpoint(d.steps, 3).x - end.x) < 1e-12);
    assert(!insertHold(d) && d.key == 1 && d.steps[d.key].seconds == .5);
    assert(!splitKey(d, .05) && d.steps[1].seconds == .25 && d.steps[2].seconds == .25);
    auto before = d;
    reversePath(d);
    assert(d.steps.front().dx == -4 && d.key == d.steps.size() - 1 - before.key);
    reversePath(d);
    assert(d == before);
    assert(!roundTrip(d) && d.steps.size() == 2 * before.steps.size() && d.travelSeconds == 8);
    auto target = endpoint(d.steps, d.steps.size());
    assert(std::hypot(target.x, target.y) < 1e-12);
    Timeline timeline;
    timeline.rebuild(d);
    assert(std::abs(timeline.total - 9) < 1e-10);
    d.travelSeconds = 31;
    before = d;
    assert(roundTrip(d) && d == before);
    d.steps.assign(maxKeys, {0, 1, .3});
    before = d;
    assert(insertHold(d) && splitKey(d, .05) && roundTrip(d) && d == before);

    // Native Moves round each component independently, including half-unit ties.
    for (int i = -99; i <= 99; ++i) {
        auto dx = i / 60.;
        Draft m{{{dx, -dx, 2}}, false};
        assert(!splitKey(m, .1));
        auto delta = sample(m.steps, 2, true);
        assert(std::lround(delta.x * 30) == std::lround(dx * 30));
        assert(std::lround(delta.y * 30) == std::lround(-dx * 30));
        assert(m.steps[0].seconds == 1 && m.steps[1].seconds == 1);
    }
    Draft shortHold{{{0, 0, .1}}, false};
    before = shortHold;
    assert(splitKey(shortHold, .1) && shortHold == before);
}

void playbackAndSlots() {
    for (bool keys : {true, false}) {
        Draft route;
        route.keyframes = keys;
        for (auto p : {Preset::Arch, Preset::Zigzag, Preset::Elevator}) {
            usePreset(route, p);
            assert(route.key == 0 && route.keyframes == keys);
            for (auto step : route.steps)
                assert(valid(step, .1));
            route.key = route.steps.size() - 1;
            assert(decode(encode(route), true) == route);
            if (keys)
                assert(!decode(encode(route), false));
            else
                assert(decode(encode(route), false) == route);
        }
        Timeline t;
        t.rebuild(route);
        assert(t.total == 4 && t.steps[1].seconds == 1);
        assert(t.advance(2, 10, false) == 4);
        assert(t.advance(2, 10, true) == 0);
        assert(t.advance(3.75, 13, true) == .75);
        assert(sample(t.steps, 2, !keys).y == 4);
    }
    Draft precise{{{1. / 3, -2. / 7, .05, true}}, true, .35};
    assert(decode(encode(precise), true) == precise);
    for (auto bad :
         {"", "WR2 0 1 0 1 1 1 1 0", "WR1 1 1 2 1 1 1 1 1", "WR1 1 1 0 33", "WR1 1 1 0 1 1 1 1 1 extra",
          "WR1 1 1 0 1 nan 1 1 1", "WR1 1 1 0 1 101 0 1 0", "WR1 1 1 0 1 1 1 .049 0", "WR1 1 1 0 1 1"})
        assert(!decode(bad, true));
}

void liftTiming() {
    Draft route{{{1.4, .3, 1.5}, {.8, 1.1, 1.5}, {.5, 1.5, 1.5}, {.3, 1.7, 1.5}, {.3, 1.7, 1.5}}};
    Timeline original, faster;
    original.rebuild(route);
    for (int speed : {1, 2, 3, 4}) {
        faster.rebuild(route, 0, speed);
        assert(faster.total == 7.5 / speed);
        for (int tick = 0; tick <= 60; ++tick) {
            auto before = original.position(original.total * tick / 60, true);
            auto after = faster.position(faster.total * tick / 60, true);
            assert(std::hypot(before.x - after.x, before.y - after.y) < 1e-8);
        }
    }
    route.steps.insert(route.steps.begin() + 2, {.001, 0, 1.25}); // rounds to a stationary Move
    faster.rebuild(route, 0, 2);
    assert(faster.total == 5 && faster.steps[2].seconds == 1.25);
    auto start = faster.position(1.5, true), end = faster.position(2.75, true);
    assert(start.x == end.x && start.y == end.y && route.steps[0].seconds == 1.5);
}

void history() {
    History h;
    Draft draft{{{1, 1, 1}}, true};
    int finger;
    Draft original = draft;
    for (double x : {2., 3., 4.}) {
        auto before = draft;
        draft.steps[0].dx = x;
        h.record(before, draft, &finger);
    }
    auto dragged = draft;
    h.finishInput();
    assert(!insertHold(draft));
    h.record(dragged, draft);
    auto paused = draft;
    assert(h.undo(draft) && draft == dragged && h.undo(draft) && draft == original && !h.undo(draft));
    assert(h.redo(draft) && draft == dragged && h.redo(draft) && draft == paused && !h.redo(draft));
    h.undo(draft);
    auto edited = draft;
    edited.steps[0].dy = 8;
    h.record(draft, edited);
    assert(!h.redo(edited));
    for (int i = 0; i < 40; ++i) {
        auto before = edited;
        edited.travelSeconds = i + 2;
        h.record(before, edited);
    }
    int count = 0;
    while (h.undo(edited))
        ++count;
    assert(count == 32);
}

int main() {
    editGeometry();
    playbackAndSlots();
    liftTiming();
    history();
}
