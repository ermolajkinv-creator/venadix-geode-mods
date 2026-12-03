#pragma once
#include "../vendor/miniz/miniz.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace transfer {
namespace fs = std::filesystem;
using Error = std::runtime_error;
inline constexpr size_t maxMods = 4096;
inline constexpr uint64_t maxPackage = 1024ull << 20;
inline constexpr uint64_t maxTotal = 16ull << 30;
inline constexpr char marker[] = "winter-mod-transfer-v1.txt";
inline constexpr char signature[] = "Winter Mod Transfer 1\n";

struct File {
    FILE* fp;
    File(fs::path const& path, bool write) {
#ifdef _WIN32
        fp = _wfopen(path.c_str(), write ? L"wb" : L"rb");
#else
        fp = fopen(path.c_str(), write ? "wb" : "rb");
#endif
        if (!fp) throw Error(write ? "Cannot write to this folder." : "Cannot read file.");
    }
    File(File const&) = delete;
    ~File() { if (fp) fclose(fp); }
    void close() {
        auto f = fp;
        fp = nullptr;
        if (fclose(f)) throw Error("File write failed. Check free space.");
    }
};

// A unique directory keeps partial output out of Geode's mod discovery and
// ensures that publishing a completed file is a same-filesystem operation.
struct WorkDir {
    fs::path path;
    explicit WorkDir(fs::path const& parent) {
        auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int i = 0; i != 128; ++i) {
            path = parent / (".winter-transfer-" + std::to_string(tick) + "-" + std::to_string(i));
            if (fs::create_directory(path)) return;
        }
        throw Error("Cannot create temporary folder.");
    }
    WorkDir(WorkDir const&) = delete;
    ~WorkDir() { std::error_code ec; fs::remove_all(path, ec); }
};

struct Source {
    fs::path path;
    std::string name;
    bool off;
};
struct Reader {
    File file;
    mz_zip_archive zip{};
    explicit Reader(fs::path const& path) : file(path, false) {
        if (!mz_zip_reader_init_cfile(&zip, file.fp, 0, 0)) throw Error("Invalid ZIP file.");
    }
    Reader(Reader const&) = delete;
    ~Reader() { mz_zip_reader_end(&zip); }
    unsigned count() { return mz_zip_reader_get_num_files(&zip); }
    mz_zip_archive_file_stat stat(unsigned i) {
        mz_zip_archive_file_stat s{};
        if (!mz_zip_reader_file_stat(&zip, i, &s)) throw Error("Damaged ZIP directory.");
        return s;
    }
    std::string name(unsigned i) {
        auto len = mz_zip_reader_get_filename(&zip, i, nullptr, 0);
        if (!len || len > 4096) throw Error("Invalid ZIP entry name.");
        std::string s(len, '\0');
        mz_zip_reader_get_filename(&zip, i, s.data(), len);
        s.pop_back();
        if (s.find('\0') != s.npos) throw Error("Invalid ZIP entry name.");
        return s;
    }
    std::string read(unsigned i, size_t limit) {
        auto size = stat(i).m_uncomp_size;
        if (size > limit) throw Error("Metadata is too large.");
        std::string data(static_cast<size_t>(size), '\0');
        if (!mz_zip_reader_extract_to_mem(&zip, i, data.data(), data.size(), 0)) throw Error("Damaged ZIP entry.");
        return data;
    }
    int find(char const* name) { return mz_zip_reader_locate_file(&zip, name, nullptr, MZ_ZIP_FLAG_CASE_SENSITIVE); }
    void extract(unsigned i, fs::path const& to) {
        File out(to, true);
        if (!mz_zip_reader_extract_to_cfile(&zip, i, out.fp, 0)) throw Error("ZIP checksum or write failed.");
        out.close();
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
inline std::vector<Member> members(Reader& reader) {
    if (reader.count() > maxMods+1) throw Error("Too many entries in backup.");
    auto version = reader.find(marker);
    if (version < 0 || reader.read(version, 80) != signature) throw Error("Choose a Winter Mod Transfer ZIP.");
    std::set<std::string> seen;
    std::vector<Member> result;
    uint64_t size = 0;
    for (unsigned i = 0; i < reader.count(); ++i) {
        auto name = reader.name(i);
        if (!seen.insert(name).second) throw Error("Duplicate ZIP entry.");
        if (name == marker) continue;
        auto slash = name.find('/');
        auto group = name.substr(0, slash);
        if (!safeEntry(name) || (group != "mods" && group != "disabled") || slash == name.npos ||
            name.find('/', slash+1) != name.npos || !name.ends_with(".geode")) throw Error("Unexpected entry in backup.");
        auto s = reader.stat(i);
        if (s.m_is_directory || s.m_is_encrypted || !s.m_is_supported || s.m_uncomp_size > maxPackage ||
            s.m_uncomp_size > maxTotal-size) throw Error("Unsupported archive size or entry.");
        size += s.m_uncomp_size;
        result.push_back({i, name.substr(slash+1), group == "disabled"});
    }
    if (result.empty()) throw Error("Backup contains no mods.");
    return result;
}
inline void writeBackup(fs::path const& path, std::vector<Source> const& sources) {
    if (sources.empty()) throw Error("No installed mod packages found.");
    if (sources.size() > maxMods) throw Error("Too many mods in backup.");
    File file(path, true);
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_cfile(&zip, file.fp, MZ_ZIP_FLAG_WRITE_ZIP64)) throw Error("Cannot create ZIP.");
    struct End { mz_zip_archive* zip; ~End() { mz_zip_writer_end(zip); } };
    {
        End close{&zip};
        if (!mz_zip_writer_add_mem(&zip, marker, signature, sizeof(signature)-1, 0)) throw Error("Cannot write ZIP header.");
        uint64_t total = 0;
        for (auto const& src : sources) {
            auto size = fs::file_size(src.path);
            if (size > maxPackage || size > maxTotal-total) throw Error("Mod backup exceeds size limit.");
            total += size;
            auto entry = (src.off ? "disabled/" : "mods/") + src.name;
            File input(src.path, false);
            if (!mz_zip_writer_add_cfile(&zip, entry.c_str(), input.fp, size, nullptr, nullptr, 0, 0, nullptr, 0, nullptr, 0) ||
                fs::file_size(src.path) != size) throw Error("Could not copy a mod. Retry the export.");
        }
        if (!mz_zip_writer_finalize_archive(&zip)) throw Error("Cannot finish ZIP. Check free space.");
    }
    file.close();
}
}
