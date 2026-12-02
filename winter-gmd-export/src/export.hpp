#pragma once
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <fstream>
#ifdef __linux__
#include <fcntl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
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

inline bool matches(fs::path const& path, std::string_view expected) {
    std::ifstream input(path, std::ios::binary);
    if (!input || expected.empty()) return false;
    char buffer[8192];
    while (!expected.empty()) {
        auto n = std::min(sizeof(buffer), expected.size());
        input.read(buffer, static_cast<std::streamsize>(n));
        if (input.gcount() != static_cast<std::streamsize>(n) ||
            std::string_view(buffer, n) != expected.substr(0, n)) return false;
        expected.remove_prefix(n);
    }
    return input.peek() == std::char_traits<char>::eof() && !input.bad();
}

inline void discard(fs::path const& path) {
    std::error_code ec;
    fs::remove(path, ec);
}

// Keep the incomplete stream out of the list of .gmd files. Close and read
// it back before publishing it, including when replacing an older export.
inline Output stage(fs::path const& target, std::string_view data) {
    if (data.empty()) return {{}, "The level contains no data."};
    for (int n = 0; n < 128; ++n) {
        auto temp = target;
        temp += "." + std::to_string(n) + ".tmp";
        auto out = openNew(temp);
        if (!out) {
            if (errno == EEXIST) continue;
            return {{}, "Folder isn't writable. Try Quick save."};
        }
        bool complete = std::fwrite(data.data(), 1, data.size(), out) == data.size();
        if (std::fclose(out) == 0 && complete && matches(temp, data)) return {temp, {}};
        discard(temp);
        return {{}, "Could not verify the export. Check free space."};
    }
    return {{}, "Too many temporary files. Choose another filename."};
}

// Publish a completed file without overwriting an existing level.
inline std::error_code publishNew(fs::path const& temp, fs::path const& target) {
#if defined(__linux__) && defined(__NR_renameat2)
    if (::syscall(__NR_renameat2, AT_FDCWD, temp.c_str(), AT_FDCWD, target.c_str(), 1 /* RENAME_NOREPLACE */) == 0)
        return {};
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP && errno != EPERM)
        return {errno, std::generic_category()};
#endif
    // On filesystems without no-replace rename, reserve the destination only
    // after completing the write. A collision never truncates the other file.
    auto reservation = openNew(target);
    if (!reservation) return {errno, std::generic_category()};
    std::error_code ec;
    if (std::fclose(reservation) != 0) ec = {errno, std::generic_category()};
    else fs::rename(temp, target, ec);
    if (ec) discard(target);
    return ec;
}

inline Output verified(fs::path const& target, std::string_view data) {
    if (matches(target, data)) return {target, {}};
    return {{}, "Could not verify the saved file. Try Quick save."};
}

inline Output saveNew(fs::path const& first, std::string_view data, bool numberDuplicates) {
    auto pending = stage(first, data);
    if (!pending.error.empty()) return pending;
    auto target = first;
    for (int n = 1; n <= 9999; ++n) {
        if (n > 1) {
            target = first.parent_path() / first.stem();
            target += " (" + std::to_string(n) + ").gmd";
        }
        auto ec = publishNew(pending.path, target);
        if (!ec) return verified(target, data);
        if (ec != std::errc::file_exists || !numberDuplicates) break;
    }
    discard(pending.path);
    return {{}, "Could not create the .gmd file. Try a different name or folder."};
}

inline Output quickSave(fs::path const& directory, std::string const& stem, std::string_view data) {
    if (data.empty()) return {{}, "The level contains no data."};
    std::error_code ec;
    fs::create_directories(directory, ec);
    if (ec) return {{}, "Could not open the exports folder."};
    return saveNew(directory / utf8Path(stem + ".gmd"), data, true);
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
        return saveNew(target, data, false);
    }
    if (!gmdExtension(target)) return {{}, "Choose a filename ending in .gmd."};
    auto pending = stage(target, data);
    if (!pending.error.empty()) return pending;
    std::error_code ec;
    fs::rename(pending.path, target, ec);
    if (!ec) return verified(target, data);
    discard(pending.path);
    return {{}, "Could not replace the selected file. Try Quick save."};
}
} // namespace wintergmd
