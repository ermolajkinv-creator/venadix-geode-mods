#pragma once
#include <cerrno>
#include <filesystem>
#include <set>
#include <string>
#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace venadix {
    namespace fs = std::filesystem;

    // Shared Android storage and Windows may compare filenames case-insensitively.
    inline std::u8string filenameKey(fs::path const& path) {
        auto key = path.filename().u8string();
        for (auto& c : key) if (c >= u8'A' && c <= u8'Z') c += u8'a' - u8'A';
        return key;
    }

    inline fs::path firstInstallPath(fs::path const& directory, std::string const& id,
                                     std::set<std::u8string> const& occupied) {
        auto name = id + ".geode";
        for (size_t suffix = 1; occupied.contains(filenameKey(name)); ++suffix)
            name = id + "-" + std::to_string(suffix) + ".geode";
        return directory / name;
    }

    // Commit a verified package without replacing a file created since our scan.
    inline std::error_code publishNew(fs::path const& staged, fs::path const& target) {
#if defined(_WIN32)
        if (MoveFileW(staged.c_str(), target.c_str())) return {};
        return {static_cast<int>(GetLastError()), std::system_category()};
#else
        using Rename = int (*)(int, char const*, int, char const*, unsigned);
        static auto renameExclusive = reinterpret_cast<Rename>(dlsym(RTLD_DEFAULT, "renameat2"));
        if (renameExclusive) {
            constexpr unsigned noReplace = 1; // RENAME_NOREPLACE
            if (!renameExclusive(AT_FDCWD, staged.c_str(), AT_FDCWD, target.c_str(), noReplace)) return {};
            if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP)
                return {errno, std::generic_category()};
        }
        // Older Android storage providers lack exclusive rename. Reserve the name
        // first, then replace our own reservation with the complete staged file.
        int reservation = ::open(target.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (reservation < 0) return {errno, std::generic_category()};
        ::close(reservation);
        std::error_code ec;
        fs::rename(staged, target, ec);
        if (ec) {
            std::error_code ignored;
            fs::remove(target, ignored);
        }
        return ec;
#endif
    }
}
