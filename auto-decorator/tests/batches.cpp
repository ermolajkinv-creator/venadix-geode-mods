#include "../src/decoration-batches.hpp"

#include <cassert>
#include <chrono>
#include <string>

int main() {
    using namespace std::chrono_literals;
    DecorationBatches batches;
    std::string expected, result;
    auto paste = [&](auto elapsed) {
        size_t count = 0;
        auto batch = batches.take(count);
        assert(count > 0 && count <= 64);
        assert(static_cast<size_t>(std::count(batch.begin(), batch.end(), ';')) == count);
        batches.recordPasteTime(elapsed, count);
        result += batch;
        return count;
    };

    assert(batches.append("") && batches.empty());
    assert(!batches.append("1,3638") && batches.empty());
    for (int i = 0; i < 4477; ++i) {
        std::string motif;
        int details = i == 802 ? 1500 : i % 9;
        for (int j = 0; j < details; ++j) {
            motif += "1,3638,2," + std::to_string(i) + ",3," + std::to_string(j) + ";";
        }
        expected += motif;
        assert(batches.append(motif));
        while (batches.ready()) paste(1ms);
    }
    while (!batches.empty()) paste(1ms);
    assert(result == expected);

    // A slow editor reduces work down to one record. Faster frames recover.
    assert(batches.append(std::string(200, ';')));
    for (size_t n : {64, 32, 16, 8, 4, 2, 1, 1}) assert(paste(20ms) == n);
    assert(paste(1ms) == 1);
    assert(paste(1ms) == 5);
}
