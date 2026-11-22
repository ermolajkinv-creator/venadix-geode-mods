#include "../src/timeline.hpp"
#include <cassert>
#include <vector>

using namespace mashup;
int main() {
    assert(offsetFromSettings("kA2,0,kA13,106.500000;1,1,2,15;")==106500);
    assert(offsetFromSettings("kA13,-0.125,kA6,1;")==-125);
    assert(offsetFromSettings("kA6,1;1,1,kA13,99;")==0);
    assert(!offsetFromSettings("kA13,106"));
    assert(!offsetFromSettings("kA13,abc;"));
    assert(!offsetFromSettings("kA13,106.5junk;"));
    assert(!offsetFromSettings("kA13,1e99;"));
    std::string raw="kS38,"+std::string(17000,'5')+",kA13,106.500000;";
    uLongf length=compressBound(raw.size());
    std::vector<std::uint8_t> zipped(length);
    assert(compress(zipped.data(),&length,reinterpret_cast<Bytef const*>(raw.data()),raw.size())==Z_OK);
    zipped.resize(length);
    assert(offsetFromCompressed(zipped)==106500);
    assert(!offsetFromCompressed(std::span{zipped}.first(8)));
    assert(!fileTimes(maxTimeMs,20000,0));
    assert(!fileTimes(0,0,-1));
}
