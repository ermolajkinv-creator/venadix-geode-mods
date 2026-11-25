#include "../../winter-move-player/src/lift.hpp"
#include "../src/path.hpp"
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
    for (bool touch : {false, true}) {
        auto key = generate(orb, steps, Mode::Keyframes, 4, 10, 11, 7, {}, touch);
        auto r = parse(key.records);
        assert(r.size() == 5 && key.count == r.size());
        auto anim = r.back();
        assert(anim.at(1) == 3033 && anim.at(76) == r.front().at(57) && anim.at(51) == 10 &&
               anim.at(11) == touch);
        assert(anim.at(2) == (touch ? 240 : 150));
        Point p = orb;
        auto moves = generate(orb, steps, Mode::Moves, 4, 10, 11, 7, {12, 13, 14}, touch);
        auto m = parse(moves.records);
        assert(m.size() == moves.count && m.size() == 7);
        assert(m.front().at(1) == 1268 && m.front().at(11) == touch);
        double elapsed = 0;
        for (size_t i = 0; i < steps.size(); ++i) {
            auto s = steps[i];
            assert(r[i].at(1) == 3032 && r[i].at(374) == i && r[i].at(373) == 7);
            assert(r[i].at(2) == p.x && r[i].at(3) == p.y && r[i].at(10) == s.seconds);
            auto timer = m[1 + 2 * i], move = m[2 + 2 * i];
            assert(timer.at(57) == m.front().at(51) && timer.at(62) == 1 && timer.at(63) == elapsed);
            assert(move.at(57) == timer.at(51) && move.at(51) == 10 && move.at(62) == 1 && move.at(1) == 901);
            assert(move.at(10) == s.seconds && move.at(30) == 13 && move.at(28) == 30 * s.dx &&
                   move.at(29) == 30 * s.dy);
            elapsed += s.seconds;
            p.x += move.at(28);
            p.y += move.at(29);
        }
        assert(r[3].at(2) == p.x && r[3].at(3) == p.y);
    }
    assert(!generate(orb, {}, Mode::Moves, 0, 1, 2, 0, {}, false).count);
    assert(!generate(orb, steps, Mode::Moves, 0, 1, 2, 0, {1}, false).count);
    assert(!generate(orb, {{NAN, 0, 1}}, Mode::Keyframes, 0, 1, 2, 1, {}, false).count);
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
