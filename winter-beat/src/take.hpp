#pragma once
#include <algorithm>
#include <array>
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
    std::optional<int> recentBpm() const {
        if (taps.size() < 3) return {};
        std::array<Millis, 8> gaps{};
        size_t count = std::min(gaps.size(), taps.size() - 1);
        for (size_t i = 0; i < count; ++i) {
            size_t end = taps.size() - 1 - i;
            gaps[i] = taps[end] - taps[end - 1];
        }
        std::sort(gaps.begin(), gaps.begin() + count);
        double median = (double(gaps[(count - 1) / 2]) + gaps[count / 2]) * .5;
        if (median <= 0.) return {};
        return static_cast<int>(std::lround(60000. / median));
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
