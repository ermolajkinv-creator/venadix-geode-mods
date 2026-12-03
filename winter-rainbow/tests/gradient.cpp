#include "../src/area.hpp"
#include <cassert>
#include <map>

using namespace winterrainbow;

using Record = std::map<int, std::string>;
std::vector<Record> parse(AreaPlan const &plan) {
    std::vector<Record> result;
    std::istringstream file(plan.records);
    for (std::string obj; std::getline(file, obj, ';');) {
        std::istringstream fields(obj);
        Record r;
        for (std::string k, v; std::getline(fields, k, ',');) {
            assert(std::getline(fields, v, ','));
            assert(r.emplace(std::stoi(k), v).second);
        }
        result.push_back(r);
    }
    assert(result.size() == plan.count);
    return result;
}

int main() {
    Palette custom{false, {0, 17, 255}, {255, 201, 1}};
    assert(custom.at(0) == custom.start && custom.at(1) == custom.end);
    assert((custom.at(.5f) == RGB{128, 109, 128}));
    for (auto palette : {custom, Palette{}}) {
        auto reversed = palette;
        reversed.reverse = true;
        for (auto t : {0.f, .25f, .5f, .75f, 1.f}) assert(reversed.at(t) == palette.at(1.f-t));
    }
    assert((Palette{}.at(.5f) == RGB{59, 225, 94}));

    std::vector<Point> shapes{{45, 10}, {15, -2}, {15, 0}, {75, 0}};
    auto bands = split(shapes, Axis::Across);
    assert(bands.size() == 3 && bands[0].members == std::vector<size_t>({1, 2}));
    assert(bands[1].phase == .5f && bands.back().phase == 1);
    auto up = split(shapes, Axis::Up);
    assert(up.front().members.front() == 1 && up.back().members.front() == 0);
    assert(split({}, Axis::Up).empty() && split({{NAN, 2}}, Axis::Across).empty());
    assert(split({{100, 30}, {100, 30}}, Axis::Across).size() == 1);
    std::vector<Point> dense;
    for (int i = 0; i < 12000; ++i)
        dense.push_back({float(i), -9});
    auto grouped = split(dense, Axis::Across);
    assert(grouped.size() == 49);
    size_t count = 0;
    for (auto const &b : grouped)
        count += b.members.size();
    assert(count == dense.size());

    Channels channels;
    channels.reserve(999);
    channels.reserve(1001);
    for (int id = 998; id > 0; --id)
        assert(channels.next() == id);
    assert(channels.next() == 0);

    for (bool sweeping : {false, true})
        for (auto axis : {Axis::Across, Axis::Up}) {
            AreaWriter writer(4);
            writer.anchor({90, 150}, 22);
            writer.colour({0, 30}, 998, custom.start);
            writer.tint({1, 42}, 25, 22, 998, axis, 200, sweeping);
            if (sweeping)
                writer.move({10, 30}, 22, axis, 120);
            auto r = parse(writer.finish());
            assert(r.size() == (sweeping ? 4 : 3));
            assert(r[0].at(1) == "3638" && r[0].at(135) == "1" && r[0].at(57) == "22" && r[0].at(274) == "22");
            assert(r[1].at(1) == "899" && r[1].at(23) == "998" && r[1].at(9) == "255");
            auto const &tint = r[2];
            assert(tint.at(1) == "3010" && tint.at(71) == "22" && tint.at(51) == "25");
            assert(tint.at(260) == r[1].at(23) && tint.at(265) == "1" && tint.at(276) == "1");
            assert(tint.at(262) == (axis == Axis::Across ? "1" : "2"));
            assert(tint.at(263) == (sweeping ? "1" : "0") && tint.at(264) == tint.at(263));
            if (sweeping)
                assert(r[3].at(1) == "901" && r[3].at(51) == "22" &&
                       r[3].at(axis == Axis::Across ? 28 : 29) == "120");
        }
}
