#include "../../winter-move-player/src/lift.hpp"
#include "../src/ride.hpp"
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
// Follow a mix of curved, straight and stationary legs through export and playback.
void checkCurvedKeys() {
    namespace motion = wintertools::motion;
    std::vector<Step> route{{2, 0, 1, true}, {0, 2, .5, true}, {2, 0, 1}, {0, 0, 1, true}};
    auto records = parse(generate({0, 0}, route, Mode::Keyframes, 1, 3, 4, 5, {}, 6).records);
    Track ride;
    for (size_t i = 0; i < route.size(); ++i) {
        auto a = records[1 + i], b = records[2 + i];
        bool curved = a.contains(378);
        assert(curved == route[i].curved && (!curved || a.at(378) == 1));
        assert(ride.add(
            {ride.duration, a.at(10), {b.at(2) - a.at(2), b.at(3) - a.at(3)}, int(a.at(30)), 2, curved}));
    }
    assert(!records[1 + route.size()].contains(378));
    auto ease = [](float t, int, float) { return .5 - .5 * std::cos(t * std::numbers::pi); };
    assert(motion::sample(route, .5, false).y < 0);
    assert(motion::sample(route, .5, true).y == 0);
    assert(motion::sample(route, 2., false).y == 2);
    for (double elapsed : {0., .25, .5, .8, 1., 1.125, 1.5, 2., 2.5, 3., 3.5, 4.}) {
        auto p = motion::sample(route, elapsed, false);
        auto q = ride.displacement(elapsed, ease);
        assert(std::abs(p.x * 30 - q.x) < .00001 && std::abs(p.y * 30 - q.y) < .00001);
    }
    auto end = motion::sample(route, 3., false);
    assert(end.x == 4 && end.y == 2);
    auto single = motion::sample({{2, 0, 1, true}}, .5, false);
    assert(std::abs(single.x - 1) < 1e-8 && single.y == 0);
    auto moved = parse(generate({0, 0}, route, Mode::Moves, 1, 3, 4, 5, {10, 11, 12, 13}, 6).records);
    assert(!moved.empty());
    for (auto const& object : moved)
        assert(!object.contains(378));
    double minY = 0;
    motion::visitPath(route, false, [&](Point p) { minY = std::min(minY, p.y); });
    assert(minY < 0);
}
int main() {
    checkCurvedKeys();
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
        assert(frame.at(2) == p.x && frame.at(3) == p.y && frame.at(10) == s.seconds);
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
            assert(cap.at(1) == 1 && cap.at(135) == 1 && cap.at(495) == 1 && cap.at(496) == 1);
            assert(move.at(1) == 901 && move.at(11) == 1 && move.at(51) == cap.at(57));
            assert(move.at(3) > cap.at(3) && move.at(2) == cap.at(2) && move.at(30) == 13);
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
