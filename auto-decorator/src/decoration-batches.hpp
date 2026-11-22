#pragma once

#include <algorithm>
#include <chrono>
#include <string>
#include <string_view>

class DecorationBatches {
    std::string records;
    size_t offset = 0;
    size_t count = 0;
    size_t target = 24;
    static constexpr size_t maxBatch = 64;

public:
    bool append(std::string_view motif) {
        if (motif.empty()) return true;
        if (motif.back() != ';') return false;
        records.append(motif);
        count += std::count(motif.begin(), motif.end(), ';');
        return true;
    }

    bool empty() const { return count == 0; }
    bool ready() const { return count >= target; }

    // Keep the rest of a long motif for subsequent frames.
    std::string take(size_t& taken) {
        taken = std::min(count, target);
        auto end = offset;
        for (size_t i = 0; i < taken; ++i) end = records.find(';', end) + 1;
        auto batch = records.substr(offset, end - offset);
        count -= taken;
        offset = end;
        if (offset >= records.size() - offset) {
            records.erase(0, offset);
            offset = 0;
        }
        return batch;
    }

    void recordPasteTime(std::chrono::steady_clock::duration elapsed, size_t taken) {
        using namespace std::chrono_literals;
        if (elapsed > 5ms) target = std::max<size_t>(1, taken / 2);
        else if (elapsed < 2ms && taken == target) target = std::min(maxBatch, target + 4);
    }
};
