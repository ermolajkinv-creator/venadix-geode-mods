#pragma once
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

namespace wintergmd {
namespace fs = std::filesystem;

// GMD uses the game's own XML dictionary. A downloaded level may omit k4 in
// its metadata even though its actual object stream is available in memory.
template <class Level, class Dictionary> std::string serialize(Level& level, Dictionary& dict) {
    level.encodeWithCoder(&dict);
    if (dict.getStringForKey("k4").empty()) {
        if (level.m_levelString.empty()) return {};
        dict.setStringForKey("k4", level.m_levelString);
    }
    return dict.saveRootSubDictToString();
}

inline std::string fileStem(std::string_view name, int id) {
    std::string result;
    constexpr size_t limit = 100;
    for (size_t i = 0; i < name.size();) {
        auto c = static_cast<unsigned char>(name[i]);
        if (c < 128) {
            if (result.size() == limit) break;
            bool invalid = c < 32 || c == 127 || std::string_view("<>:\"/\\|?*").find(char(c)) != name.npos;
            result += invalid ? '_' : char(c);
            ++i;
        } else {
            // Keep UTF-8 filenames intact, including at the length limit.
            size_t n = c >= 0xc2 && c <= 0xdf   ? 2
                       : c >= 0xe0 && c <= 0xef ? 3
                       : c >= 0xf0 && c <= 0xf4 ? 4
                                                : 0;
            bool valid = n && i + n <= name.size();
            for (size_t j = 1; valid && j < n; ++j)
                valid = (static_cast<unsigned char>(name[i + j]) & 0xc0) == 0x80;
            if (valid) {
                unsigned char next = name[i + 1];
                valid = !(c == 0xe0 && next < 0xa0) && !(c == 0xed && next >= 0xa0) &&
                        !(c == 0xf0 && next < 0x90) && !(c == 0xf4 && next >= 0x90);
            }
            if (!valid) {
                if (result.size() == limit) break;
                result += '_';
                ++i;
                continue;
            }
            if (result.size() + n > limit) break;
            result.append(name.substr(i, n));
            i += n;
        }
    }
    while (!result.empty() && (result.back() == ' ' || result.back() == '.'))
        result.pop_back();
    auto begin = result.find_first_not_of(" .");
    if (begin != result.npos) result.erase(0, begin);
    if (result.empty()) result = "Level";
    auto device = result.substr(0, result.find('.'));
    while (!device.empty() && device.back() == ' ')
        device.pop_back();
    for (auto& c : device)
        if (c >= 'a' && c <= 'z') c -= 32;
    if (device == "CON" || device == "NUL" || device == "AUX" || device == "PRN" ||
        (device.size() == 4 && (device.starts_with("COM") || device.starts_with("LPT")) && device[3] >= '1' &&
         device[3] <= '9'))
        result.insert(0, "_");
    if (id > 0) result += " - " + std::to_string(id);
    return result;
}

inline fs::path utf8Path(std::string_view s) {
    return fs::path(std::u8string(reinterpret_cast<char8_t const*>(s.data()), s.size()));
}

struct Output {
    fs::path path;
    std::string error;
};

inline FILE* openNew(fs::path const& path) {
#ifdef _WIN32
    return _wfopen(path.c_str(), L"wbx");
#else
    return std::fopen(path.c_str(), "wbx");
#endif
}

// Only removes files successfully created by this call, including on disk-full.
inline bool finish(FILE* out, fs::path const& path, std::string_view data) {
    bool ok = std::fwrite(data.data(), 1, data.size(), out) == data.size();
    if (std::fclose(out) != 0) ok = false;
    if (!ok) {
        std::error_code ec;
        fs::remove(path, ec);
    }
    return ok;
}

inline Output quickSave(fs::path const& directory, std::string const& stem, std::string_view data) {
    std::error_code ec;
    fs::create_directories(directory, ec);
    if (ec) return {{}, "Could not open the exports folder."};
    for (int n = 1; n <= 9999; ++n) {
        auto name = stem + (n == 1 ? std::string{} : " (" + std::to_string(n) + ")") + ".gmd";
        auto path = directory / utf8Path(name);
        if (auto out = openNew(path)) {
            if (finish(out, path, data)) return {path, {}};
            return {{}, "Could not finish saving. Check free space."};
        }
        if (errno != EEXIST) return {{}, "Could not create the file in the exports folder."};
    }
    return {{}, "Too many exports with this name. Choose Save as."};
}

inline bool gmdExtension(fs::path const& path) {
    auto ext = path.extension().u8string();
    for (auto& c : ext)
        if (c >= u8'A' && c <= u8'Z') c += 32;
    return ext == u8".gmd";
}

inline Output saveAs(fs::path target, std::string_view data) {
    if (!target.has_extension()) {
        target += ".gmd";
        // The picker didn't confirm replacement of this extended name.
        if (auto out = openNew(target)) {
            if (finish(out, target, data)) return {target, {}};
            return {{}, "Could not finish saving. Check free space."};
        }
        return {{}, "Could not create the .gmd file. Choose an unused filename."};
    }
    if (!gmdExtension(target)) return {{}, "Choose a filename ending in .gmd."};
    // Stage alongside the selected file. A write failure must preserve its old contents.
    for (int n = 0; n < 128; ++n) {
        auto temp = target;
        temp += "." + std::to_string(n) + ".tmp";
        auto out = openNew(temp);
        if (!out) {
            if (errno == EEXIST) continue;
            return {{}, "Folder isn't writable. Choose Downloads or Quick save."};
        }
        if (!finish(out, temp, data)) return {{}, "Could not finish saving. Check free space."};
        std::error_code ec;
        fs::rename(temp, target, ec);
        if (!ec) return {target, {}};
        fs::remove(temp, ec);
        return {{}, "Could not replace the selected file. Try Quick save."};
    }
    return {{}, "Could not create a temporary file. Choose another filename."};
}
} // namespace wintergmd
