#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>

namespace mashup {
struct Mix {
    std::filesystem::path a, b;
    float gainA = .5f, gainB = .5f;
    std::int64_t offsetMs = 0;
    int pitchB = 0; // semitones, keeping the duration and entry time
};

struct Balance {
    float gainA = .5f, gainB = .5f;
    int pitchB = 0;
    bool tonalMatch = false;
};
std::string match(std::filesystem::path const& a, std::filesystem::path const& b,
                  Balance& result, std::atomic_bool const& cancelled);

// A zero preview length renders the complete mix from time zero.
std::string render(Mix const& mix, std::filesystem::path const& output,
                   std::int64_t startMs, int previewMs, std::atomic_bool const& cancelled);
}
