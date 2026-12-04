#include "../src/archive.hpp"
#include "../../venadix-installer/src/catalog-files.hpp"
#include <iostream>

using namespace transfer;
Outcome<> run(int argc, char** argv) {
    fs::path path(argv[2]);
    std::string action(argv[1]);
    if (action == "export") {
        std::vector<Source> mods;
        for (int i = 3; i < argc; ++i)
            mods.push_back({argv[i], fs::path(argv[i]).filename().string(), i == 4});
        if (auto result = writeBackup(path, mods); !result) return result;
        return verifyBackup(path, mods.size());
    }
    if (action == "verify" && argc == 4) return verifyBackup(path, std::strtoul(argv[3], nullptr, 10));
    if (action != "import" || argc != 4) return fail("Unknown command");
    Reader zip;
    if (auto result = zip.open(path); !result) return result;
    auto entries = members(zip);
    if (!entries) return fail(entries.error());
    fs::path dest(argv[3]);
    WorkDir staging;
    if (auto result = staging.create(dest); !result) return result;
    for (auto const& entry : *entries) {
        auto temp = staging.path / "package.partial";
        if (auto result = zip.extract(entry.index, temp); !result) return result;
        {
            Reader inner;
            if (auto result = inner.open(temp); !result) return result;
            if (inner.find("mod.json") < 0) return fail("Invalid mod");
            for (unsigned i = 0; i < inner.count(); ++i)
                if (auto result = inner.verify(i); !result) return result;
        }
        auto installed = dest / entry.name;
        if (auto ec = venadix::publishNew(temp, installed)) {
            if (ec != std::errc::file_exists) return fail(ec.message());
            fs::remove(temp, ec);
            if (ec) return fail(ec.message());
        }
    }
    return {};
}
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    auto result = run(argc, argv);
    if (result) return 0;
    std::cerr << result.error() << '\n';
    return 1;
}
