#include "../src/empty.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>

using namespace cleaner;
std::vector<uint8_t> gzip(std::string const& plain) {
    z_stream s{};
    assert(deflateInit2(&s, 6, Z_DEFLATED, 31, 8, Z_DEFAULT_STRATEGY) == Z_OK);
    std::vector<uint8_t> result(deflateBound(&s, plain.size()));
    s.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(plain.data()));
    s.avail_in = plain.size();
    s.next_out = result.data();
    s.avail_out = result.size();
    assert(deflate(&s, Z_FINISH) == Z_STREAM_END);
    result.resize(s.total_out);
    deflateEnd(&s);
    return result;
}

int main(int argc, char** argv) {
    assert(!emptyLayout("") && emptyLayout(";") && emptyLayout("kA2,1,kS38,;"));
    assert(emptyLayout("kA53,,kA54,0,,,,,,,kA11,0;;"));
    for (auto bad : {"kA,1;", "kA2,1", "kA2,1,;", "1,1,2,15;", "kA1,0;1,901,2,15;",
                     ";1,1;", "kA1,2;unknown", "kA1,0;garbage;", "kS38,abc,1,2;", ",;"})
        assert(!emptyLayout(bad) && !emptyCompressed(gzip(bad)));
    assert(validBase64("H4sI") && validBase64("_A==") && validBase64("/w"));
    for (auto bad : {"", "A", "A===", "A=BC", "AA==junk", "AA==" "AA==", "AA A"})
        assert(!validBase64(bad));
    auto data = gzip("kA1,0;");
    assert(emptyCompressed(data) && emptyCompressed(gzip("")));
    auto truncated = data; truncated.pop_back(); assert(!emptyCompressed(truncated));
    auto corrupt = data; corrupt.back() ^= 1; assert(!emptyCompressed(corrupt));
    data.push_back(0); assert(!emptyCompressed(data));
    assert(!emptyCompressed(gzip("kA1," + std::string(maxHeader, '1') + ";")));
    // Optional real (decoded) nonempty levels. Check the same header by itself.
    for (int i = 1; i < argc; ++i) {
        std::ifstream file(argv[i], std::ios::binary);
        std::string level{std::istreambuf_iterator<char>(file), {}};
        auto split = level.find(';');
        assert(split != level.npos && !emptyLayout(level) && !emptyCompressed(gzip(level)));
        auto settingsOnly = level.substr(0, split + 1);
        assert(emptyLayout(settingsOnly) && emptyCompressed(gzip(settingsOnly)));
    }
}
