#pragma once
#include "image.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <utility>
#include <memory>

namespace mosaic::video {
using Time = int64_t; // microseconds
constexpr Time second = 1'000'000;
constexpr size_t maxObjects = 50'000;

struct Settings { int side = 32, fps = 6, seconds = 6; };
struct Frame { Time start; Plan art; };
struct Clip {
    std::vector<Frame> frames;
    Time duration = 0;
    size_t tiles = 0;
    std::string error;
    size_t controls() const { return 4 * frames.size() + 1; }
    size_t objectCount(bool follow) const { return tiles + controls() + size_t(follow); }
};
inline Clip failure(std::string message) {
    Clip result;
    result.error = std::move(message);
    return result;
}

// The platform reader returns one upright, opaque image at the requested presentation time.
template<class Reader>
Clip sample(Time duration, Settings settings, std::atomic_bool const& cancelled, Reader read) {
    if (duration <= 0 || settings.fps < 1 || settings.fps > 12 || settings.side < 1 ||
        settings.side > 48 || settings.seconds < 0 || settings.seconds > 10)
        return failure("Could not read this clip or its duration.");
    Clip result;
    result.duration = settings.seconds ? std::min(duration, settings.seconds * second) : duration;
    for (Time i = 0; ; ++i) {
        Time t = i * second / settings.fps;
        if (t >= result.duration) break;
        if (cancelled) return failure("Cancelled.");
        auto input = read(t);
        if (input.pixels.empty()) return failure("Could not decode a frame. Try an H.264 MP4.");
        auto grid = resized(input, settings.side);
        if (grid.pixels.empty()) return failure("The video returned an invalid frame.");
        // A small per-channel palette lets nearby pixels share native rectangles.
        for (auto& p : grid.pixels) {
            auto channel = [](int c) { return uint8_t(((c * 15 + 127) / 255) * 17); };
            p = {channel(p.r), channel(p.g), channel(p.b), 255};
        }
        if (!result.frames.empty()) {
            auto const& prev = result.frames.back().art.preview;
            if (grid.width != prev.width || grid.height != prev.height)
                return failure("This clip changes dimensions. Export it at a fixed size.");
            if (grid.pixels == prev.pixels) continue;
        }
        auto art = plan(grid, settings.side);
        result.tiles += art.tiles.size();
        result.frames.push_back({t, std::move(art)});
        if (2*result.frames.size()+2 > 9999)
            return failure("Too many frame groups. Reduce the FPS or choose a shorter clip.");
        if (result.objectCount(true) > maxObjects)
            return failure("Over 50000 objects. Choose fewer pixels, fewer FPS or a shorter clip.");
    }
    return result;
}

Clip decode(std::filesystem::path const&, Settings, std::atomic_bool const&);

struct Control {
    int id, target, member = 0;
    bool on = false, atOrigin = false;
    Time time = 0;
};
// Every timed Spawn crosses the same X. All delays are relative to one start,
// including the final hide. A speed portal cannot stretch the schedule.
inline std::vector<Control> controls(Clip const& clip, std::vector<int> const& art,
                                    std::vector<int> const& events) {
    std::vector<Control> out;
    for (size_t i = 0; i < art.size(); ++i) {
        out.push_back({1049, art[i], 0, false, true});
        out.push_back({1268, events[i], 0, false, false, clip.frames[i].start});
        if (i) out.push_back({1049, art[i-1], events[i]});
        out.push_back({1049, art[i], events[i], true});
    }
    out.push_back({1268, events.back(), 0, false, false, clip.duration});
    out.push_back({1049, art.back(), events.back()});
    return out;
}
}
