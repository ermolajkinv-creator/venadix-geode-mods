#pragma once
#include "../vendor/miniz/miniz.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>
#include <expected>
#include <string>
#include <vector>

namespace transfer {
namespace fs = std::filesystem;
template <class T = void>
using Outcome = std::expected<T, std::string>;
inline auto fail(std::string message) { return std::unexpected(std::move(message)); }
inline constexpr size_t maxMods = 4096;
inline constexpr uint64_t maxPackage = 1024ull << 20;
inline constexpr uint64_t maxTotal = 16ull << 30;
inline constexpr char marker[] = "winter-mod-transfer-v1.txt";
inline constexpr char signature[] = "Winter Mod Transfer 1\n";

struct File {
    FILE* fp = nullptr;
    File() = default;
    bool open(fs::path const& path, bool write) {
#ifdef _WIN32
        fp = _wfopen(path.c_str(), write ? L"wb" : L"rb");
#else
        fp = fopen(path.c_str(), write ? "wb" : "rb");
#endif
        return fp != nullptr;
    }
    File(File const&) = delete;
    ~File() { if (fp) fclose(fp); }
    bool close() {
        auto f = fp;
        fp = nullptr;
        return fclose(f) == 0;
    }
};

// A unique directory keeps partial output out of Geode's mod discovery and
// ensures that publishing a completed file is a same-filesystem operation.
struct WorkDir {
    fs::path path;
    WorkDir() = default;
    Outcome<> create(fs::path const& parent) {
        auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int i = 0; i != 128; ++i) {
            auto candidate = parent / (".winter-transfer-" + std::to_string(tick) + "-" + std::to_string(i));
            std::error_code ec;
            if (fs::create_directory(candidate, ec)) {
                path = std::move(candidate);
                return {};
            }
            if (ec && ec != std::errc::file_exists) return fail("Cannot create temporary folder: " + ec.message());
        }
        return fail("Cannot create temporary folder.");
    }
    WorkDir(WorkDir const&) = delete;
    ~WorkDir() { std::error_code ec; if (!path.empty()) fs::remove_all(path, ec); }
};

struct Source {
    fs::path path;
    std::string name;
    bool off;
};
struct Reader {
    File file;
    mz_zip_archive zip{};
    Reader() = default;
    Outcome<> open(fs::path const& path) {
        if (!file.open(path, false)) return fail("Cannot read file.");
        if (!mz_zip_reader_init_cfile(&zip, file.fp, 0, 0)) return fail("Invalid ZIP file.");
        return {};
    }
    Reader(Reader const&) = delete;
    ~Reader() { if (zip.m_pState) mz_zip_reader_end(&zip); }
    unsigned count() { return mz_zip_reader_get_num_files(&zip); }
    Outcome<mz_zip_archive_file_stat> stat(unsigned i) {
        mz_zip_archive_file_stat s{};
        if (!mz_zip_reader_file_stat(&zip, i, &s)) return fail("Damaged ZIP directory.");
        return s;
    }
    Outcome<std::string> name(unsigned i) {
        auto len = mz_zip_reader_get_filename(&zip, i, nullptr, 0);
        if (!len || len > 4096) return fail("Invalid ZIP entry name.");
        std::string s(len, '\0');
        mz_zip_reader_get_filename(&zip, i, s.data(), len);
        s.pop_back();
        if (s.find('\0') != s.npos) return fail("Invalid ZIP entry name.");
        return s;
    }
    Outcome<std::string> read(unsigned i, size_t limit) {
        auto info = stat(i);
        if (!info) return fail(info.error());
        auto size = info->m_uncomp_size;
        if (size > limit) return fail("Metadata is too large.");
        std::string data(static_cast<size_t>(size), '\0');
        if (!mz_zip_reader_extract_to_mem(&zip, i, data.data(), data.size(), 0)) return fail("Damaged ZIP entry.");
        return data;
    }
    int find(char const* name) { return mz_zip_reader_locate_file(&zip, name, nullptr, MZ_ZIP_FLAG_CASE_SENSITIVE); }
    // miniz's header validator assumes 64-bit descriptors for every member
    // of a ZIP64 archive. Streaming extraction accepts both widths and checks CRC.
    Outcome<> verify(unsigned i) {
        auto info = stat(i);
        if (!info) return fail(info.error());
        mz_uint64 written = 0;
        auto consume = [](void* context, mz_uint64 offset, void const*, size_t bytes) -> size_t {
            auto& count = *static_cast<mz_uint64*>(context);
            if (offset != count) return 0;
            count += bytes;
            return bytes;
        };
        if (!mz_zip_reader_extract_to_callback(&zip, i, consume, &written, 0) ||
            written != info->m_uncomp_size || (written == 0 && info->m_crc32 != 0))
            return fail("ZIP contents failed verification.");
        return {};
    }
    Outcome<> extract(unsigned i, fs::path const& to) {
        File out;
        if (!out.open(to, true)) return fail("Cannot write temporary package.");
        if (!mz_zip_reader_extract_to_cfile(&zip, i, out.fp, 0)) return fail("ZIP checksum or write failed.");
        if (!out.close()) return fail("File write failed. Check free space.");
        return {};
    }
};

inline bool safeEntry(std::string const& name) {
    if (name.empty() || name.front() == '/' || name.find_first_of("\\:") != name.npos) return false;
    size_t pos = 0;
    while (pos < name.size()) {
        auto end = name.find('/', pos);
        auto part = name.substr(pos, end == name.npos ? name.size()-pos : end-pos);
        if (part.empty() || part == "." || part == ".." ||
            std::any_of(part.begin(), part.end(), [](unsigned char c) { return c < 32; })) return false;
        if (end == name.npos) break;
        pos = end+1;
    }
    return true;
}
struct Member { unsigned index; std::string name; bool off; };
inline Outcome<std::vector<Member>> members(Reader& reader) {
    if (reader.count() > maxMods+1) return fail("Too many entries in backup.");
    auto version = reader.find(marker);
    if (version < 0 || reader.read(version, 80) != signature) return fail("Choose a Winter Mod Transfer ZIP.");
    std::set<std::string> seen;
    std::vector<Member> result;
    uint64_t size = 0;
    for (unsigned i = 0; i < reader.count(); ++i) {
        auto entryName = reader.name(i);
        if (!entryName) return fail(entryName.error());
        auto& name = *entryName;
        if (!seen.insert(name).second) return fail("Duplicate ZIP entry.");
        if (name == marker) continue;
        auto slash = name.find('/');
        auto group = name.substr(0, slash);
        if (!safeEntry(name) || (group != "mods" && group != "disabled") || slash == name.npos ||
            name.find('/', slash+1) != name.npos || !name.ends_with(".geode")) return fail("Unexpected entry in backup.");
        auto info = reader.stat(i);
        if (!info) return fail(info.error());
        auto& s = *info;
        if (s.m_is_directory || s.m_is_encrypted || !s.m_is_supported || s.m_uncomp_size > maxPackage ||
            s.m_uncomp_size > maxTotal-size) return fail("Unsupported archive size or entry.");
        size += s.m_uncomp_size;
        result.push_back({i, name.substr(slash+1), group == "disabled"});
    }
    if (result.empty()) return fail("Backup contains no mods.");
    return result;
}
inline Outcome<> writeBackup(fs::path const& path, std::vector<Source> const& sources) {
    if (sources.empty()) return fail("No installed mod packages found.");
    if (sources.size() > maxMods) return fail("Too many mods in backup.");
    File file;
    if (!file.open(path, true)) return fail("Cannot create backup in this folder.");
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_cfile(&zip, file.fp, MZ_ZIP_FLAG_WRITE_ZIP64)) return fail("Cannot create ZIP.");
    struct End { mz_zip_archive* zip; ~End() { mz_zip_writer_end(zip); } };
    {
        End close{&zip};
        if (!mz_zip_writer_add_mem(&zip, marker, signature, sizeof(signature)-1, 0)) return fail("Cannot write ZIP header.");
        uint64_t total = 0;
        for (auto const& src : sources) {
            std::error_code ec;
            auto size = fs::file_size(src.path, ec);
            if (ec) return fail("Cannot read package: " + src.name);
            if (size > maxPackage || size > maxTotal-total) return fail("Mod backup exceeds size limit.");
            total += size;
            auto entry = (src.off ? "disabled/" : "mods/") + src.name;
            File input;
            if (!input.open(src.path, false)) return fail("Cannot read package: " + src.name);
            if (!mz_zip_writer_add_cfile(&zip, entry.c_str(), input.fp, size, nullptr, nullptr, 0, 0, nullptr, 0, nullptr, 0) ||
                fs::file_size(src.path, ec) != size || ec) return fail("Could not copy a mod. Retry the export.");
        }
        if (!mz_zip_writer_finalize_archive(&zip)) return fail("Cannot finish ZIP. Check free space.");
    }
    if (!file.close()) return fail("File write failed. Check free space.");
    return {};
}

inline Outcome<> verifyBackup(fs::path const& path, size_t expectedCount) {
    Reader reader;
    if (auto opened = reader.open(path); !opened) return fail(opened.error());
    auto entries = members(reader);
    if (!entries) return fail(entries.error());
    if (entries->size() != expectedCount) return fail("Unexpected number of mods in backup.");
    for (auto const& entry : *entries) {
        if (auto result = reader.verify(entry.index); !result)
            return fail(entry.name + ": " + result.error());
    }
    return {};
}
}
