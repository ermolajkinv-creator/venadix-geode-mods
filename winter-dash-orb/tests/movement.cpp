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
int main() {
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
            auto r = parse(winterlift::generate(30, 100, 60, distance, 2, follow, 3, 12));
            assert(r.size() == 2);
            auto cap = r[0], move = r[1];
            assert(cap.at(1) == 1 && cap.at(135) == 1 && cap.at(495) == 1 && cap.at(496) == 1);
            assert(move.at(1) == 901 && move.at(11) == 1 && move.at(51) == cap.at(57));
            assert(move.at(3) > cap.at(3) && move.at(2) == cap.at(2) && move.at(30) == 13);
            assert(move.at(29) == distance * 30 && move.at(10) == 2 && move.at(58) == follow);
        }
    assert(winterlift::generate(0, 0, 30, 2, 0, false, 0, 1).empty());
}
