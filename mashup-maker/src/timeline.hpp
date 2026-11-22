#pragma once
#include <zlib.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <locale>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>

namespace mashup {
constexpr int maxTimeMs = 86'400'000;

inline std::optional<int> offsetFromSettings(std::string_view data) {
    auto end = data.find(';');
    if (end==data.npos) return {};
    auto header = data.substr(0,end);
    if (!header.starts_with("k")) return {};
    while (!header.empty()) {
        auto comma = header.find(',');
        if (comma==header.npos) return {};
        auto key = header.substr(0,comma);
        header.remove_prefix(comma+1);
        auto next = header.find(',');
        if (key=="kA13") {
            auto value = header.substr(0,next);
            if (value.empty() || value.size()>32) return {};
            std::istringstream number{std::string(value)};
            number.imbue(std::locale::classic());
            double seconds;
            if (!(number >> seconds) || !number.eof() || !std::isfinite(seconds) ||
                std::abs(seconds)>maxTimeMs/1000.) return {};
            return static_cast<int>(std::lround(seconds*1000));
        }
        if (next==header.npos) break;
        header.remove_prefix(next+1);
    }
    return 0; // Levels without kA13 use the start of the song.
}

// Large levels can contain millions of objects. Only inflate the settings
// section, stopping at its semicolon. The input may be a prefix of the stream.
inline std::optional<int> offsetFromCompressed(std::span<std::uint8_t const> bytes) {
    if (bytes.empty()) return {};
    z_stream stream{};
    if (inflateInit2(&stream,15+32)!=Z_OK) return {};
    stream.next_in = const_cast<Bytef*>(bytes.data());
    stream.avail_in = static_cast<uInt>(bytes.size());
    std::array<char,4096> buffer;
    std::string settings;
    std::optional<int> result;
    while (settings.size()<1024*1024) {
        stream.next_out = reinterpret_cast<Bytef*>(buffer.data());
        stream.avail_out = buffer.size();
        int status = inflate(&stream,Z_NO_FLUSH);
        if (status!=Z_OK && status!=Z_STREAM_END) break;
        auto count = buffer.size()-stream.avail_out;
        auto end = std::string_view(buffer.data(),count).find(';');
        if (end!=std::string_view::npos) {
            settings.append(buffer.data(),end+1);
            result=offsetFromSettings(settings);
            break;
        }
        if (!count || status==Z_STREAM_END) break;
        settings.append(buffer.data(),count);
    }
    inflateEnd(&stream);
    return result;
}
struct Times {
    int trackB, preview;
};
// The exported WAV retains the original song's time zero. GD seeks into it
// when play starts, so only the B entry and the preview cursor are translated.
inline std::optional<Times> fileTimes(int levelStart,int bDelay,int previewFrom) {
    if (previewFrom<0) return {};
    auto b=std::int64_t(levelStart)+bDelay, p=std::int64_t(levelStart)+previewFrom;
    if (std::abs(b)>maxTimeMs || std::abs(p)>maxTimeMs) return {};
    return Times{static_cast<int>(b),static_cast<int>(p)};
}
}
