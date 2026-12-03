#include "../src/archive.hpp"
#include "../../venadix-installer/src/catalog-files.hpp"
#include <fstream>
#include <iostream>

using namespace transfer;
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    try {
        fs::path path(argv[2]);
        std::string action(argv[1]);
        if (action == "export") {
            std::vector<Source> mods;
            for (int i = 3; i < argc; ++i)
                mods.push_back({argv[i], fs::path(argv[i]).filename().string(), i == 4});
            writeBackup(path, mods);
        } else if (action == "import" && argc == 4) {
            Reader zip(path);
            auto entries = members(zip);
            fs::path dest(argv[3]);
            WorkDir staging(dest);
            for (auto const& entry : entries) {
                auto temp = staging.path / "package.partial";
                zip.extract(entry.index, temp);
                Reader inner(temp);
                if (inner.find("mod.json") < 0 || !mz_zip_validate_archive(&inner.zip, 0)) throw Error("Invalid mod");
                auto installed = dest / entry.name;
                if (auto ec = venadix::publishNew(temp, installed)) {
                    if (ec != std::errc::file_exists) throw Error(ec.message());
                    fs::remove(temp);
                }
            }
        } else return 2;
    } catch (std::exception const& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
