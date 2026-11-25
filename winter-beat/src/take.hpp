#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace winterbeat {
using Millis = std::uint32_t;
// Store positions on the source recording. Never infer a beat from FPS or menu time.
inline std::optional<Millis> audioStart(double levelTime, double offset) {
    double ms = std::round((levelTime + offset) * 1000.);
    if (!std::isfinite(ms) || ms > std::numeric_limits<Millis>::max())
        return {};
    return static_cast<Millis>(std::max(0., ms));
}
inline double levelTime(Millis audio, double offset) { return std::max(0., audio / 1000. - offset); }

struct Take {
    static constexpr size_t limit = 4096;
    static constexpr Millis attack = 25, hold = 65, release = 210;
    Millis start = 0;
    std::vector<Millis> taps;
    bool add(Millis time) {
        if (time < start || taps.size() >= limit || (!taps.empty() && time <= taps.back()))
            return false;
        taps.push_back(time);
        return true;
    }
    float flash(Millis time) const {
        auto next = std::upper_bound(taps.begin(), taps.end(), time);
        if (next == taps.begin())
            return 0;
        Millis age = time - *std::prev(next);
        if (age < attack)
            return float(age) / attack;
        if (age < attack + hold)
            return 1;
        if (age < attack + hold + release)
            return 1.f - float(age - attack - hold) / release;
        return 0;
    }
    bool previewFinished(Millis time) const {
        return taps.empty() || (time >= taps.back() && time - taps.back() >= attack + hold + release);
    }
};
} // namespace winterbeat
