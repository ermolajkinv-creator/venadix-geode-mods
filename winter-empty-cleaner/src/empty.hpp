#pragma once
#include <zlib.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace cleaner {
constexpr std::size_t maxHeader = 256 * 1024;

inline bool emptyLayout(std::string_view data) {
    auto end = data.find(';');
    if (end == data.npos || end > maxHeader || data.find_first_not_of(';', end) != data.npos)
        return false;
    auto header = data.substr(0, end);
    if (header.empty()) return true;

    // Editor settings are comma-separated key/value pairs. Object records have
    // numeric keys. Reject truncated headers and unknown record formats.
    bool hasSetting = false;
    for (;;) {
        auto sep = header.find(',');
        if (sep == header.npos) return false;
        auto key = header.substr(0, sep);
        header.remove_prefix(sep + 1);
        sep = header.find(',');
        auto value = header.substr(0, sep);
        // Some GD versions leave unused key/value slots in the header.
        if (!key.empty() || !value.empty()) {
            if (key.size() < 3 || key.front() != 'k' || (key[1] != 'S' && key[1] != 'A')
                || key.find_first_not_of("0123456789", 2) != key.npos) return false;
            hasSetting = true;
        }
        if (std::any_of(value.begin(), value.end(), [](unsigned char ch) {
            return ch < 32 || ch == 127;
        })) return false;
        if (sep == header.npos) return hasSetting;
        header.remove_prefix(sep + 1);
    }
}

inline bool validBase64(std::string_view data) {
    if (data.empty() || data.size() > 2 * maxHeader) return false;
    auto pad = data.find('=');
    auto body = data.substr(0, pad);
    if (body.empty() || body.size() % 4 == 1) return false;
    if (pad != data.npos && (data.size() % 4 || data.size() - pad > 2 ||
        data.find_first_not_of('=', pad) != data.npos)) return false;
    return body.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_+/") == body.npos;
}

inline bool emptyCompressed(std::span<std::uint8_t const> bytes) {
    if (bytes.empty() || bytes.size() > 2 * maxHeader) return false;
    z_stream stream{};
    if (inflateInit2(&stream, 15 + 32) != Z_OK) return false;
    stream.next_in = const_cast<Bytef*>(bytes.data());
    stream.avail_in = static_cast<uInt>(bytes.size());
    std::array<char, 4096> buffer;
    std::string plain;
    bool empty = false;
    while (plain.size() <= maxHeader) {
        stream.next_out = reinterpret_cast<Bytef*>(buffer.data());
        stream.avail_out = buffer.size();
        int result = inflate(&stream, Z_NO_FLUSH);
        auto count = buffer.size() - stream.avail_out;
        if (result != Z_OK && result != Z_STREAM_END) break;
        plain.append(buffer.data(), count);
        if (plain.size() > maxHeader) break;
        if (result == Z_STREAM_END) {
            // Require a valid checksum and consume the entire compressed payload.
            empty = stream.avail_in == 0 && (plain.empty() || emptyLayout(plain));
            break;
        }
        if (!count) break;
    }
    inflateEnd(&stream);
    return empty;
}
}
