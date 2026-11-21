#pragma once

#include <openssl/sha.h>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace venadix {
    namespace fs = std::filesystem;

    inline std::string digest(fs::path const& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input) return {};
        SHA256_CTX context;
        SHA256_Init(&context);
        std::array<char, 16384> buffer{};
        while (input) {
            input.read(buffer.data(), buffer.size());
            SHA256_Update(&context, buffer.data(), static_cast<size_t>(input.gcount()));
        }
        if (input.bad() || !input.eof()) return {};
        std::array<unsigned char, SHA256_DIGEST_LENGTH> bytes{};
        SHA256_Final(bytes.data(), &context);
        constexpr char hex[] = "0123456789abcdef";
        std::string hash;
        for (auto b : bytes) {
            hash += hex[b >> 4];
            hash += hex[b & 15];
        }
        return hash;
    }

    // The loader only sees a complete, verified package. A failed replacement leaves
    // the installed file in place. Staging beside the target keeps rename on one volume.
    template<class Check>
    std::string installVerified(fs::path const& source, fs::path const& target,
                                std::string_view expected, Check checkBeforeCommit) {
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
        fs::rename(cleanup.file, target, ec);
        if (ec) return "Geode could not replace the mod file. Check that the file is writable.";
        return {};
    }
}
