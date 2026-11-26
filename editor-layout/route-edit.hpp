#pragma once
#include "dash-distance.hpp"
#include <iomanip>
#include <limits>
#include <locale>
#include <optional>
#include <sstream>

namespace wintertools::motion {
struct Draft {
    std::vector<Step> steps;
    bool keyframes = false;
    double travelSeconds = 1;
    size_t key = 0;
    bool operator==(Draft const&) const = default;
};

class History {
    std::vector<Draft> past, future;
    void const* lastInput = nullptr;

    bool restore(std::vector<Draft>& from, std::vector<Draft>& to, Draft& route) {
        finishInput();
        if (from.empty())
            return false;
        to.push_back(std::move(route));
        route = std::move(from.back());
        from.pop_back();
        return true;
    }

  public:
    void finishInput() { lastInput = nullptr; }
    void record(Draft before, Draft const& after, void const* input = nullptr) {
        if (before == after)
            return;
        if (!input || lastInput != input) {
            if (past.size() == 32)
                past.erase(past.begin());
            past.push_back(std::move(before));
        }
        future.clear();
        lastInput = input;
    }
    bool undo(Draft& route) { return restore(past, future, route); }
    bool redo(Draft& route) { return restore(future, past, route); }
};

inline char const* splitKey(Draft& route, double minimum, bool normalSpeed = false) {
    auto& steps = route.steps;
    if (steps.size() == maxKeys)
        return "Maximum 32 keys.";
    auto index = route.key;
    auto s = steps[index];
    auto leg = segment(steps, index, !route.keyframes);
    bool timed = (!route.keyframes && !normalSpeed) || (leg.delta.x == 0 && leg.delta.y == 0);
    if (timed && s.seconds < 2 * minimum)
        return "Increase the duration before splitting.";
    Point half = segment(steps, index, false).offset(.5);

    auto seconds = std::max(minimum, s.seconds / 2);
    Step first{half.x, half.y, seconds, s.curved}, second{s.dx - half.x, s.dy - half.y, seconds, s.curved};
    if (!route.keyframes) {
        auto splitUnits = [](double distance, double& left, double& right) {
            long units = std::lround(distance * 30);
            long firstUnits = units / 2;
            left = double(firstUnits) / 30;
            right = distance - left;
            // At half-unit ties a floating-point subtraction can change how GD rounds the move.
            long remaining = units - firstUnits;
            if (std::lround(right * 30) != remaining) {
                double centre = double(remaining) / 30;
                right = std::nextafter(right, centre);
                if (std::lround(right * 30) != remaining)
                    right = centre;
            }
        };
        splitUnits(s.dx, first.dx, second.dx);
        splitUnits(s.dy, first.dy, second.dy);
    }
    if (!valid(first, minimum) || !valid(second, minimum))
        return "Split would exceed 100 blocks on one axis.";
    steps[index] = first;
    steps.insert(steps.begin() + index + 1, second);
    return nullptr;
}

inline char const* insertHold(Draft& route) {
    if (route.steps.size() == maxKeys)
        return "Maximum 32 keys.";
    ++route.key;
    route.steps.insert(route.steps.begin() + route.key, {0, 0, .5});
    return nullptr;
}

inline void reversePath(Draft& route) {
    std::reverse(route.steps.begin(), route.steps.end());
    for (auto& s : route.steps) {
        s.dx = -s.dx;
        s.dy = -s.dy;
    }
    route.key = route.steps.size() - 1 - route.key;
}

inline char const* roundTrip(Draft& route, bool normalSpeed = false) {
    if (route.steps.size() * 2 > maxKeys)
        return "Round trip needs at most 16 original keys.";
    bool moving =
        std::any_of(route.steps.begin(), route.steps.end(), [](Step s) { return s.dx != 0 || s.dy != 0; });
    if (!normalSpeed && moving && route.keyframes && route.travelSeconds > 30)
        return "Use 30 s or less to keep the return speed.";
    Draft back = route;
    reversePath(back);
    route.steps.insert(route.steps.end(), back.steps.begin(), back.steps.end());
    if (route.keyframes && moving)
        route.travelSeconds = std::min(60., route.travelSeconds * 2);
    return nullptr;
}

enum class Preset { Arch, Zigzag, Elevator };
inline void usePreset(Draft& route, Preset preset) {
    bool curve = route.keyframes;
    switch (preset) {
    case Preset::Arch:
        route.steps = {{1, 2, .6, curve}, {2, 1, .6, curve}, {2, -1, .6, curve}, {1, -2, .6, curve}};
        route.travelSeconds = 2.4;
        break;
    case Preset::Zigzag:
        route.steps = {{2, 2, .5}, {2, -2, .5}, {2, 2, .5}, {2, -2, .5}};
        route.travelSeconds = 2;
        break;
    case Preset::Elevator:
        route.steps = {{0, 4, 1.5}, {0, 0, 1}, {0, -4, 1.5}};
        route.travelSeconds = 3;
        break;
    }
    route.key = 0;
}

// Saved values are private to each mod. Version and validate the entire slot before replacing a draft.
inline std::string encode(Draft const& route) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10) << "WR1 " << route.keyframes << ' '
        << route.travelSeconds << ' ' << route.key << ' ' << route.steps.size();
    for (auto s : route.steps)
        out << ' ' << s.dx << ' ' << s.dy << ' ' << s.seconds << ' ' << s.curved;
    return out.str();
}
inline std::optional<Draft> decode(std::string const& data, bool dash) {
    if (data.size() > 8192)
        return {};
    std::istringstream in(data);
    in.imbue(std::locale::classic());
    std::string version;
    Draft route;
    size_t count;
    if (!(in >> version >> route.keyframes >> route.travelSeconds >> route.key >> count) ||
        version != "WR1" || (!dash && route.keyframes) || !std::isfinite(route.travelSeconds) ||
        route.travelSeconds < .05 || route.travelSeconds > 60 || count == 0 || count > maxKeys ||
        route.key >= count)
        return {};
    for (size_t i = 0; i < count; ++i) {
        Step s{};
        if (!(in >> s.dx >> s.dy >> s.seconds >> s.curved) || !valid(s, dash ? .05 : .1))
            return {};
        route.steps.push_back(s);
    }
    in >> std::ws;
    return in.eof() ? std::optional(std::move(route)) : std::nullopt;
}

struct Timeline {
    std::vector<Step> steps;
    double total = 0;
    DashDistance path;
    double pace = 0;
    void rebuild(Draft const& route, double normalPace = 0, int liftSpeed = 1) {
        pace = normalPace;
        path = {};
        steps = route.steps;
        if (pace > 0) {
            for (size_t i = 0; i < steps.size(); ++i) {
                auto leg = segment(steps, i, !route.keyframes);
                path.append(leg, steps[i].seconds);
                if (auto length = arcLength(leg); length > 0)
                    steps[i].seconds = length / pace;
            }
        } else if (route.keyframes)
            resolveKeyTimes(distanceKeys(steps, route.travelSeconds),
                            [&](size_t i, KeyRun, double duration) { steps[i].seconds = duration; });
        else if (liftSpeed > 1) {
            for (auto& s : steps)
                if (std::lround(s.dx * 30) || std::lround(s.dy * 30))
                    s.seconds /= liftSpeed;
        }
        total = 0;
        for (auto s : steps)
            total += s.seconds;
    }
    Point position(double time, bool moves) const {
        if (pace <= 0)
            return sample(steps, time, moves);
        DashCursor cursor;
        return path.advance(cursor, time * pace, time);
    }
    double advance(double time, double delta, bool loop) const {
        if (total <= 0)
            return 0;
        double next = time + delta;
        return loop ? std::fmod(next, total) : std::min(next, total);
    }
};
} // namespace wintertools::motion
