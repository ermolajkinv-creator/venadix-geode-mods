#include "../src/export.hpp"
#include <cassert>
#include <fstream>
#include <future>
#include <iterator>
#include <set>
#include <vector>
#if defined(__linux__)
#include <csignal>
#include <sys/resource.h>
#endif

using namespace wintergmd;

namespace {
// Stand-in for the native level coder. The test only supplies the level field
// and verifies that the export path preserves the encoder's entire output.
struct Dictionary {
    std::string objects;
    std::string getStringForKey(std::string_view key) {
        assert(key == "k4");
        return objects;
    }
    void setStringForKey(std::string_view key, std::string value) {
        assert(key == "k4");
        objects = std::move(value);
    }
    std::string saveRootSubDictToString() {
        return "<plist version=\"1.0\"><dict><k>k2</k><s>Ice &amp; Fire</s>"
            "<k>k45</k><i>3001</i><k>k4</k><s>" + objects + "</s></dict></plist>";
    }
};

struct Level {
    std::string encoded;
    std::string m_levelString;
    void encodeWithCoder(Dictionary* dict) { dict->objects = encoded; }
};

std::string read(fs::path const& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), {}};
}
}

int main(int argc, char** argv) {
    assert(argc == 2);
    fs::path directory = argv[1];
    fs::create_directories(directory);
    Dictionary dict;
    Level created{"encoded", "fallback"};
    auto original = serialize(created, dict);
    assert(original == dict.saveRootSubDictToString());
    assert(dict.objects == "encoded");
    Level downloaded{"", "downloaded"};
    auto data = serialize(downloaded, dict);
    assert(dict.objects == "downloaded");
    assert(data.find("Ice &amp; Fire") != data.npos && data.find("<i>3001</i>") != data.npos);
    Level missing{"", ""};
    assert(serialize(missing, dict).empty());

    assert(fileStem("", 0) == "Level");
    assert(fileStem("...", -1) == "Level");
    assert(fileStem("Con.txt", 1) == "_Con.txt - 1");
    assert(fileStem("../A:B*", 14) == "_A_B_ - 14");
    assert(fileStem(" .Снег. ", 42) == "Снег - 42");
    assert(fileStem(std::string(99, 'n') + "雪", 0) == std::string(99, 'n'));
    assert(fileStem(std::string("\xc0\xff"), 0) == "__");

    auto stem = fileStem("Снег", 42);
    auto first = quickSave(directory, stem, data);
    assert(first.error.empty() && read(first.path) == data);
    assert(matches(first.path, data));
    assert(!matches(first.path, data + "x"));
    assert(!matches(first.path, data.substr(1)));
    assert(!matches(first.path, std::string(data.size(), 'x')));
    assert(!quickSave(directory, "empty", {}).error.empty());
    assert(!fs::exists(directory / "empty.gmd"));
    auto partial = stage(directory / "waiting.gmd", data);
    assert(partial.error.empty() && matches(partial.path, data));
    assert(!fs::exists(directory / "waiting.gmd"));
    discard(partial.path);
    auto second = quickSave(directory, stem, "other");
    assert(second.path.filename() == utf8Path(stem + " (2).gmd"));
    assert(read(first.path) == data);
    std::vector<std::future<Output>> writes;
    for (int n = 0; n < 6; ++n)
        writes.push_back(std::async(std::launch::async, [&] { return quickSave(directory, stem, data); }));
    std::set<fs::path> paths;
    for (auto& write : writes) {
        auto output = write.get();
        assert(output.error.empty() && paths.insert(output.path).second && read(output.path) == data);
    }
    auto chosen = directory / "chosen.GMD";
    auto staged = directory / "chosen.GMD.0.tmp";
    std::ofstream(staged) << "unrelated";
    assert(saveAs(chosen, data).error.empty());
    assert(read(staged) == "unrelated");
    assert(!saveAs(chosen, {}).error.empty() && read(chosen) == data);
    std::string larger(2 * 1024 * 1024, 'x');
    assert(saveAs(chosen, larger).error.empty() && read(chosen) == larger);
    auto stale = directory / "Tabby.gmd";
    std::ofstream(stale).close();
    auto recovered = saveNew(stale, larger, true);
    assert(recovered.error.empty() && recovered.path.filename() == "Tabby (2).gmd");
    assert(matches(recovered.path, larger) && fs::file_size(stale) == 0);
    assert(!saveAs(directory / "bad.zip", data).error.empty());
    auto extended = saveAs(directory / "new", data);
    assert(extended.path == directory / "new.gmd" && read(extended.path) == data);
    assert(!saveAs(directory / "new", "replacement").error.empty() && read(extended.path) == data);
    auto blocked = directory / "blocked.gmd";
    fs::create_directory(blocked);
    assert(!saveAs(blocked, data).error.empty() && fs::is_directory(blocked));
    assert(!fs::exists(directory / "blocked.gmd.0.tmp"));
    assert(!quickSave(chosen, stem, data).error.empty());
#if defined(__linux__)
    // Simulate storage that accepts creation and then rejects the file write.
    rlimit originalLimit;
    assert(getrlimit(RLIMIT_FSIZE, &originalLimit) == 0);
    auto limited = originalLimit;
    limited.rlim_cur = 0;
    auto oldHandler = std::signal(SIGXFSZ, SIG_IGN);
    assert(setrlimit(RLIMIT_FSIZE, &limited) == 0);
    auto full = quickSave(directory, "disk-full", data);
    auto overwrite = saveAs(chosen, data);
    assert(setrlimit(RLIMIT_FSIZE, &originalLimit) == 0);
    std::signal(SIGXFSZ, oldHandler);
    assert(!full.error.empty() && !fs::exists(directory / "disk-full.gmd"));
    assert(!fs::exists(directory / "disk-full.gmd.0.tmp"));
    assert(!overwrite.error.empty() && read(chosen) == larger);
#endif
}
