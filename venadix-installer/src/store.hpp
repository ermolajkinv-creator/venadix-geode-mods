#pragma once

#include "catalog-files.hpp"
#include <Geode/utils/crypto.hpp>
#include <asp/fs/std.hpp>
#include <chrono>
#include <filesystem>
#include <string>
#include <string_view>

namespace venadix {
    namespace fs = std::filesystem;

    inline std::string digest(fs::path const& path) {
        auto hash = geode::sha256File(asp::fs::Path::fromStdPath(path));
        return hash ? hash.unwrap().toString() : std::string{};
    }

    // The loader only sees a complete, verified package. A failed replacement leaves
    // the installed file in place. Staging beside the target keeps rename on one volume.
    template<class Check>
    std::string installVerified(fs::path const& source, fs::path const& target,
                                std::string_view expected, bool fresh, Check checkBeforeCommit) {
        std::error_code ec;
        auto const stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        fs::path stage;
        for (unsigned i = 0; ; ++i) {
            stage = target.parent_path() / (".venadix-" + std::to_string(stamp) + "-" + std::to_string(i));
            if (fs::create_directory(stage, ec)) break;
            if (ec || i == 15) return "Could not create a temporary folder for the installation.";
        }
        struct Cleanup {
            fs::path dir, file;
            ~Cleanup() {
                std::error_code ignore;
                fs::remove(file, ignore);
                fs::remove(dir, ignore);
            }
        } cleanup{stage, stage / "package.part"};
        if (!fs::copy_file(source, cleanup.file, fs::copy_options::none, ec))
            return "Could not copy the bundled mod. Check free space and folder access.";
        if (digest(cleanup.file) != expected) return "The bundled file failed its integrity check.";
        auto problem = checkBeforeCommit(cleanup.file);
        if (!problem.empty()) return problem;
        if (fresh) {
            if (auto error = publishNew(cleanup.file, target))
                return "Could not create the new package. " + error.message();
            return {};
        }
        fs::rename(cleanup.file, target, ec);
        if (ec) return "Geode could not replace the mod file. Check that the file is writable.";
        return {};
    }
}
