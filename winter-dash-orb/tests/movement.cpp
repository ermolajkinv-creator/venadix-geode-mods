#include "../../editor-layout/route-edit.hpp"
#include "../../winter-move-player/src/lift.hpp"
#include "../../winter-move-player/src/passenger.hpp"
#include "../src/dash-clock.hpp"
#include "../src/ride.hpp"
#include "../../editor-layout/stroke-route.hpp"
#include "../../editor-layout/route-edit.hpp"
#include <cassert>
#include <map>
using namespace winterdash;
using Record = std::map<int, double>;

std::vector<Record> parse(std::string const& level) {
    std::istringstream in(level);
    std::vector<Record> objects;
    for (std::string line; std::getline(in, line, ';');) {
        std::istringstream fields(line);
        Record r;
        for (std::string key, value; std::getline(fields, key, ',');) {
            assert(std::getline(fields, value, ','));
            assert(r.emplace(std::stoi(key), std::stod(value)).second);
        }
        objects.push_back(r);
    }
    return objects;
}
// Rebuild playback from the serialized native frames, independently of the preview's input.
void checkDistanceTiming() {
    namespace motion = wintertools::motion;
    std::vector<Step> route{{1, 0, 7, true}, {0, 3, 7, true}, {0, 0, .5}, {2, 0, 5}, {4, 0, 5}};
    auto records = parse(generate({0, 0}, route, Mode::Keyframes, 1, 3, 4, 5, {}, 6, 10).records);
    std::vector<Leg> legs;
    std::vector<motion::KeyTiming> native;
    for (size_t i = 0; i < route.size(); ++i) {
        auto a = records[1 + i], b = records[2 + i];
        Point d{b.at(2) - a.at(2), b.at(3) - a.at(3)};
        assert(bool(a[378]) == route[i].curved && a[30] == 0);
        legs.push_back({0, a.at(10), d, 0, 2, bool(a[378])});
        native.push_back(
            {std::hypot(d.x, d.y), a.at(10), static_cast<motion::KeyTime>(int(a.at(379))), bool(a[375])});
    }
    assert(records.size() == route.size() + 3);
    assert(native[0].mode == motion::KeyTime::Dist && !native[0].referenceOnly && native[0].seconds == 4);
    assert(native[1].referenceOnly && native[1].mode == motion::KeyTime::Dist);
    assert(!native[2].referenceOnly && native[2].seconds == .5 && native[2].mode == motion::KeyTime::Time);
    assert(!native[3].referenceOnly && native[3].seconds == 6 && native[4].referenceOnly);
    assert(!records[1 + route.size()].contains(375) && !records[1 + route.size()].contains(378));

    auto track = Track::fromKeys(legs, native);
    auto timed = route;
    motion::resolveKeyTimes(motion::distanceKeys(route, 10),
                            [&](size_t i, motion::KeyRun, double seconds) { timed[i].seconds = seconds; });
    assert(track && track->duration == 10.5);
    std::vector<double> expected{1, 3, .5, 2, 4};
    for (size_t i = 0; i < expected.size(); ++i) {
        assert(track->legs[i].duration == expected[i] && timed[i].seconds == expected[i]);
    }
    auto ease = [](float t, int, float) { return .5 - .5 * std::cos(t * std::numbers::pi); };
    for (double elapsed : {0., .25, .5, 1., 2., 4., 4.25, 4.5, 6.5, 9., 10.5, 12.}) {
        auto p = motion::sample(timed, elapsed, false), q = track->displacement(elapsed, ease);
        assert(std::abs(p.x * 30 - q.x) < 1e-6 && std::abs(p.y * 30 - q.y) < 1e-6);
    }
    assert(motion::sample(timed, .5, false).y < 0);
    assert(motion::sample(timed, .5, true).y == 0);
    double minY = 0;
    motion::visitPath(route, false, [&](Point p) { minY = std::min(minY, p.y); });
    assert(minY < 0);
    auto single = motion::sample({{2, 0, 1, true}}, .5, false);
    assert(std::abs(single.x - 1) < 1e-8 && single.y == 0);
    auto hold = motion::sample(timed, 4.25, false);
    assert(hold.x == 1 && hold.y == 3);
    assert(motion::sample(timed, 9., false).x == 5.5);
    // Native edits to a reference position redistribute its main frame's fixed time.
    native[0].distance = 90;
    native[1].distance = 30;
    auto edited = Track::fromKeys(legs, native);
    assert(edited->duration == 10.5 && edited->legs[0].duration == 3 && edited->legs[1].duration == 1);
    // A main frame's easing applies once across the references.
    legs[0].easing = 13;
    auto eased = Track::fromKeys(legs, native);
    auto early = eased->displacement(1, ease);
    auto linear = edited->displacement(4 * ease(.25f, 13, 2), ease);
    assert(std::abs(early.x - linear.x) < 1e-6 && std::abs(early.y - linear.y) < 1e-6);
    native[0].mode = motion::KeyTime::Even;
    auto even = Track::fromKeys(legs, native);
    assert(even->legs[0].duration == 2 && even->legs[1].duration == 2);
    // A legacy Time frame keeps its own seconds, and an all-stationary route keeps its holds.
    auto old = Track::fromKeys({legs[0]}, {{30, 7, motion::KeyTime::Time, false}});
    assert(old->duration == 7 && old->legs[0].easing == 13);
    auto stationary = motion::distanceKeys({{0, 0, 2, true}, {0, 0, .75}}, 10);
    assert(stationary[0].seconds == 2 && stationary[1].seconds == .75 && !stationary[1].referenceOnly);
    auto moved = parse(generate({0, 0}, route, Mode::Moves, 1, 3, 4, 5, {10, 11, 12, 13, 14}, 6).records);
    assert(!moved.empty());
    for (auto const& r : moved)
        assert(!r.contains(379) && !r.contains(378) && !r.contains(375));
}
void checkNormalDashSpeed() {
    namespace motion = wintertools::motion;
    auto close = [](double a, double b) { return std::abs(a - b) < 1e-6; };
    Track old;
    assert(old.add({0, 4, {-30, 40}, 13, 2}));
    assert(old.add({4, .25, {}, 0, 2}));
    assert(old.add({4.25, 9, {60, 0}, 13, 2}));
    auto path = old.distancePath();
    for (int hz : {30, 60, 120, 240}) {
        motion::DashCursor cursor;
        for (int tick = 1; tick <= hz; ++tick) {
            double elapsed = double(tick) / hz;
            auto p = path->advance(cursor, 100. / hz, 1. / hz);
            double travelled = std::min(50., elapsed * 100);
            assert(close(p.x, -.6 * travelled + 100 * std::max(0., elapsed - .75)));
            assert(close(p.y, .8 * travelled));
        }
        auto checkpoint = cursor;
        auto faster = path->advance(cursor, 40, .1);
        auto slower = path->advance(checkpoint, 10, .1);
        assert(close(faster.x, 30) && path->finished(cursor));
        assert(close(slower.x, 5) && !path->finished(checkpoint));
    }
    // A manually edited gap is a pause. Concurrent moves retain the authored animation.
    Track gap;
    assert(gap.add({.5, .1, {100, 0}, 0, 2}));
    motion::DashCursor cursor;
    assert(close(gap.distancePath()->advance(cursor, 80, 1).x, 40));
    assert(gap.add({.55, 1, {0, 20}, 0, 2}) && !gap.distancePath());

    std::vector<Step> steps{{3, 4, 8, true}, {-3, 4, 4, true}, {0, 0, .25}, {2, 0, 1}};
    motion::Draft draft{steps, true, 20};
    motion::Timeline preview;
    double pace = 10;
    preview.rebuild(draft, pace);
    double curvedLength = motion::arcLength(motion::segment(steps, 0, false)) +
                          motion::arcLength(motion::segment(steps, 1, false));
    assert(curvedLength > 10 && close(preview.total, (curvedLength + 2) / pace + .25));
    auto keyframes = parse(generate({}, steps, Mode::Keyframes, 0, 1, 2, 4, {}, 3, 20, pace).records);
    assert(close(keyframes[1].at(10), curvedLength / pace) && keyframes[1].at(379) == 2);
    assert(keyframes[2].at(375) == 1 && keyframes[3].at(10) == .25);
    auto held = preview.position(curvedLength / pace + .15, false);
    assert(close(held.x, 0) && close(held.y, 8));
    // Uniform travel on bends using the preview and the level-unit playtest track.
    Track curves;
    for (auto step : steps)
        assert(curves.add({curves.duration, step.seconds, {step.dx * 30, step.dy * 30}, 0, 2, step.curved}));
    auto live = curves.distancePath();
    motion::DashCursor rider;
    for (int i = 1; i <= 160; ++i) {
        auto p = live->advance(rider, pace * 30 / 100, .01);
        auto q = preview.position(i / 100., false);
        assert(close(p.x, 30 * q.x) && close(p.y, 30 * q.y));
    }

    draft.keyframes = false;
    draft.steps[3].dx = .002; // Move rounds down to a stationary segment.
    preview.rebuild(draft, pace);
    auto moves = parse(generate({}, draft.steps, Mode::Moves, 0, 1, 2, 4, {5, 6, 7, 8}, 3, 20, pace).records);
    assert(close(preview.total, 2.25) && moves[3].at(10) == .5 && moves[3].at(30) == 0);
    assert(moves[4].at(63) == .5 && moves[6].at(63) == 1 && moves[9].at(10) == 1);
    auto mid = preview.position(.25, true);
    assert(close(mid.x, 1.5) && close(mid.y, 2));
}

void checkStationaryDash() {
    Track track;
    assert(track.add({0, 20, {0, 120}, 0, 2}));
    auto path = track.distancePath();
    for (int hz : {30, 60, 120, 240}) {
        for (bool onlyLevel : {false, true}) {
            DashClock clock;
            clock.rebase(14, 8);
            wintertools::motion::DashCursor cursor;
            for (int i = 1; i <= hz; ++i) {
                auto time = double(i) / hz;
                auto player = onlyLevel ? 14. : 14. + time;
                auto level = onlyLevel ? 8. + time : 8.;
                double dt = clock.tick(player, level);
                // The player's unmodified coordinates can be identical on every call.
                auto pos = path->advance(cursor, 100 * dt, dt);
                assert(std::abs(pos.y - time * 100) < 1e-7 && pos.x == 0);
                assert(clock.tick(player, level) == 0);
            }
            clock.rebase(9, 23); // a practice checkpoint with different clock origins
            assert(clock.tick(9, 23) == 0 && clock.tick(9, 23.125) == .125);
        }
    }
    assert(speedPortal(.7f) == 1 && speedPortal(.9f) == 0 && speedPortal(1.1f) == 2 &&
           speedPortal(1.3f) == 3 && speedPortal(1.6f) == 4);
}
void checkLiftPassenger() {
    using namespace winterlift;
    assert(canBoard(true, false, false, false, false));  // riding
    assert(!canBoard(true, false, false, true, true));   // queued touch, before GD applies the jump
    assert(!canBoard(true, true, true, false, true));    // one stale grounded flag at takeoff
    assert(!canBoard(true, false, true, false, true));   // released input, still moving away
    assert(!canBoard(false, false, false, false, true)); // falling back through the contact tolerance
    assert(canBoard(true, false, false, false, true));   // landed
    assert(onLift(-12, 12, 30, -15, 15, 30, false, true));
    assert(onLift(-12, 12, 27, -15, 15, 30, false, true)); // contact with the legacy block below its cap
    assert(onLift(-12, 12, 25, -15, 15, 25, true, true));
    assert(!onLift(15, 45, 30, -15, 15, 30, false, true));
    assert(!onLift(-12, 12, 40, -15, 15, 30, false, false));
    assert(!onLift(-12, 12, 0, -15, 15, 30, false, true));
    // Five 1.5-second legs like an authored slow diagonal ascent. Native classic
    // physics advances the cube every tick, even when a Move has no displacement.
    std::vector<Step> route{{1.4, .3, 1.5}, {.8, 1.1, 1.5}, {.5, 1.5, 1.5}, {.3, 1.7, 1.5}, {.3, 1.7, 1.5}};
    for (int hz : {30, 120, 240}) {
        Seat seat{-5, 16.5, false};
        auto rider = seat.position(100, 42, 95);
        for (int tick = 1; tick <= hz * 8; ++tick) {
            auto cap = wintertools::motion::sample(route, double(tick) / hz, true);
            double x = 100 + 30 * cap.x, y = 42 + 30 * cap.y;
            rider = seat.position(x, y, rider.x + 311.58 / hz);
            assert(std::abs(rider.x - x + 5) < 1e-7 && std::abs(rider.y - y - 16.5) < 1e-7);
        }
        assert(std::abs(rider.x - 194) < 1e-7 && std::abs(rider.y - 247.5) < 1e-7);
    }
    Seat vertical{0, -16.5, true};
    auto inverted = vertical.position(99, 80, 325);
    assert(inverted.x == 325 && inverted.y == 63.5);
}
int main() {
    {
        using namespace wintertools::motion;
        assert(strokeKeys({{0,0},{1,1}},17).empty());
        auto keys = strokeKeys({{1,1},{18,18},{35,24},{52,18},{69,1}},17);
        assert(keys.size() > 1 && keys.size() <= maxKeys);
        Timeline preview;
        Draft draft{keys,true,1.,0};
        preview.rebuild(draft,8.);
        Track track;
        double start = 0;
        for (auto k : keys) {
            assert(k.curved);
            assert(track.add({start,1.,{30*k.dx,30*k.dy},0,1,true}));
            start += 1.;
        }
        auto flight=track.distancePath();
        assert(flight);
        DashCursor rider;
        for (int tick=1;tick<=240;++tick) {
            auto a=flight->advance(rider,1.,1./240), b=preview.position(tick/240.,false);
            assert(std::hypot(a.x-30*b.x,a.y-30*b.y)<1e-6);
        }
    }
    checkStationaryDash();
    checkLiftPassenger();
    checkNormalDashSpeed();
    checkDistanceTiming();
    Point orb{240, 150};
    std::vector<Step> steps{{-2, 1, .5}, {0, 0, .35}, {1, -3, 2}};
    auto key = generate(orb, steps, Mode::Keyframes, 4, 10, 11, 7, {}, 19);
    auto r = parse(key.records);
    assert(r.size() == 6 && key.count == r.size());
    auto tap = r[0], anim = r.back();
    assert(tap.at(1) == 1594 && tap.at(504) == 1 && tap.at(135) == 1 && tap.at(57) == 10);
    assert(tap.at(2) == orb.x && tap.at(3) == orb.y && tap.at(51) == anim.at(57));
    assert(anim.at(62) == 1 && anim.at(1) == 3033 && anim.at(76) == r[1].at(57) && anim.at(51) == 10);
    auto moves = generate(orb, steps, Mode::Moves, 4, 10, 11, 7, {12, 13, 14}, 19);
    auto m = parse(moves.records);
    assert(m.size() == moves.count && m.size() == 8 && m[0] == tap);
    assert(m[1].at(1) == 1268 && m[1].at(57) == tap.at(51) && m[1].at(62) == 1);
    Point p = orb;
    auto track = std::make_shared<Track>();
    for (size_t i = 0; i < steps.size(); ++i) {
        auto frame = r[1 + i], timer = m[2 + 2 * i], move = m[3 + 2 * i];
        auto s = steps[i];
        assert(frame.at(1) == 3032 && frame.at(374) == i && frame.at(373) == 7);
        assert(frame.at(2) == p.x && frame.at(3) == p.y && frame.at(10) > 0);
        assert(timer.at(57) == m[1].at(51) && timer.at(62) == 1 && timer.at(63) == track->duration);
        assert(move.at(57) == timer.at(51) && move.at(51) == 10 && move.at(62) == 1 && move.at(1) == 901);
        assert(move.at(10) == s.seconds && move.at(30) == 13 && move.at(28) == 30 * s.dx &&
               move.at(29) == 30 * s.dy);
        assert(track->add({timer.at(63), move.at(10), {move.at(28), move.at(29)}, int(move.at(30)), 2}));
        p.x += move.at(28);
        p.y += move.at(29);
    }
    assert(r[4].at(2) == p.x && r[4].at(3) == p.y);
    Ride player{track, {500, 200}, 20};
    auto ease = [](float t, int type, float) {
        assert(type == 13);
        return .5 - .5 * std::cos(t * 3.141592653589793);
    };
    assert(!player.position(19, ease));
    auto halfway = player.position(20.25, ease).value();
    assert(std::abs(halfway.x - 470) < .0001);
    auto pause = player.position(20.7, ease).value();
    assert(pause.x == 440 && pause.y == 230);
    auto end = player.position(25, ease).value();
    assert(end.x == 470 && end.y == 140);
    assert(!generate(orb, {}, Mode::Moves, 0, 1, 2, 0, {}, 3).count);
    assert(!generate(orb, steps, Mode::Moves, 0, 1, 2, 0, {1}, 3).count);
    assert(!generate(orb, {{NAN, 0, 1}}, Mode::Keyframes, 0, 1, 2, 1, {}, 3).count);
    for (bool follow : {false, true})
        for (double distance : {-3., 4.}) {
            auto r = parse(winterlift::generate(30, 100, 60, {{0, distance, 2}}, follow, 3, 12, {}).records);
            assert(r.size() == 2);
            auto cap = r[0], move = r[1];
            assert(cap.at(1) == 1 && cap.at(135) == 1 && !cap.contains(495) && !cap.contains(496));
            assert(move.at(1) == 901 && move.at(11) == 1 && move.at(51) == cap.at(57));
            assert(move.at(3) - cap.at(3) == 3 && move.at(2) == cap.at(2) && move.at(30) == 13);
            assert(move.at(129) == .1 && move.at(128) == cap.at(128));
            assert(move.at(29) == distance * 30 && move.at(10) == 2 && move.at(58) == follow);
        }
    assert(!winterlift::generate(0, 0, 30, {{0, 2, 0}}, false, 0, 1, {}).count);
    namespace motion = wintertools::motion;
    std::vector<Step> edited{{1, 1, .5}, {2, 2, 1}, {0, 0, 2}};
    motion::moveKey(edited, 0, {-3, 4});
    assert(edited[0].dx == -3 && edited[0].dy == 4 && edited[1].dx == 6 && edited[1].dy == -1);
    motion::moveKey(edited, 1, {400, -700});
    assert(motion::endpoint(edited, 2).x == 97 && motion::endpoint(edited, 2).y == -96);
    auto last = motion::endpoint(edited, 3);
    assert(last.x == 3 && last.y == 3 && motion::eraseKey(edited, 1));
    assert(edited[1].dx == 6 && edited[1].dy == -1 && edited[1].seconds == 2);
    std::vector<Step> wide{{100, 0, 1}, {100, 0, 1}};
    assert(!motion::eraseKey(wide, 0) && wide.size() == 2);
    assert(!motion::valid({0, 0, .05}, .1) && motion::valid({0, 0, .05}, .05));
    for (double time : {0., .125, .5, .7, .85, 1.4, 2.85, 900.}) {
        auto p = motion::sample(steps, time, true);
        auto q = player.position(20 + time, ease).value();
        assert(std::abs((q.x - 500) / 30 - p.x) < .000001 && std::abs((q.y - 200) / 30 - p.y) < .000001);
    }
    assert(motion::sample({{.055, 0, 1}}, 2, false).x == .055);
    assert(motion::sample({{.055, 0, 1}}, 2, true).x == 2. / 30);
    std::vector<int> groups{21, 22, 23};
    for (bool classic : {false, true}) {
        auto lift = winterlift::generate(30, 100, 60, steps, classic, 3, 12, groups);
        auto rec = parse(lift.records);
        assert(lift.count == rec.size() && rec.size() == 7);
        assert(rec[0].at(57) == 12 && rec[1].at(11) == 1 && rec[1].at(51) == groups.front());
        assert(rec[1].at(3) > rec[0].at(3) && rec[1].at(128) == rec[0].at(128));
        for (size_t i = 0; i < steps.size(); ++i) {
            auto move = rec[2 + i * 2];
            assert(move.at(1) == 901 && move.at(57) == groups[i] && move.at(62) == 1);
            assert(move.at(51) == 12 && move.at(30) == 13 && move.at(58) == 0);
            assert(move.at(28) == 30 * steps[i].dx && move.at(29) == 30 * steps[i].dy &&
                   move.at(10) == steps[i].seconds);
            if (i + 1 < steps.size()) {
                auto spawn = rec[3 + i * 2];
                assert(spawn.at(1) == 1268 && spawn.at(62) == 1 && spawn.at(57) == groups[i]);
                assert(spawn.at(51) == groups[i + 1] && spawn.at(63) == steps[i].seconds);
            }
        }
    }
    auto vertical =
        parse(winterlift::generate(0, 0, 30, {{0, 2, 1}, {0, -3, 2}}, true, 0, 1, {2, 3}).records);
    assert(vertical[2].at(58) == 1 && vertical[4].at(58) == 1);
    assert(!winterlift::generate(0, 0, 30, steps, false, 0, 1, {}).count);
    assert(!winterlift::generate(0, 0, 30, {{0, 0, 1}}, true, 0, 1, {}).count);
}
