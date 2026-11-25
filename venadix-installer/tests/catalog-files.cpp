#include "../src/catalog-files.hpp"
#include <cassert>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
std::string contents(fs::path const& p) {
    std::ifstream stream(p);
    return {std::istreambuf_iterator<char>(stream), {}};
}

int main(int argc, char** argv) {
    assert(argc == 2);
    fs::path dir = argv[1];
    std::set<std::u8string> occupied;
    std::string id = "venadix.winter-type";
    auto canonical = dir / (id + ".geode");
    assert(venadix::firstInstallPath(dir,id,occupied) == canonical);
    for (auto name : {"Venadix.Winter-Type.GEODE", "venadix.winter-type-1.geode"})
        occupied.insert(venadix::filenameKey(dir / name));
    auto alternate = dir / (id + "-2.geode");
    assert(venadix::firstInstallPath(dir,id,occupied) == alternate);

    auto staged = dir / "package.part";
    std::ofstream(staged) << "verified package";
    std::ofstream(canonical) << "another mod";
    assert(venadix::publishNew(staged,canonical));
    assert(contents(canonical) == "another mod" && contents(staged) == "verified package");
    assert(!venadix::publishNew(staged,alternate));
    assert(contents(alternate) == "verified package" && !fs::exists(staged));
}
