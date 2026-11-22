#include "../src/ridges.hpp"

#include <algorithm>
#include <cassert>
#include <numeric>
#include <random>
#include <vector>

int main() {
    std::mt19937 shuffle(1716);
    for (int count = 1; count <= 96; ++count) {
        std::vector<int> cells(count);
        std::iota(cells.begin(), cells.end(), -44);
        std::shuffle(cells.begin(), cells.end(), shuffle);
        ridges::Runs strip;
        for (auto cell : cells) {
            strip.add(cell);
            strip.add(cell);
        }
        int start = -44;
        int chunks = 0;
        while (start < -44 + count) {
            int width = strip.spanStartingAt(start);
            assert(width >= 1 && width <= 6);
            for (int i = 1; i < width; ++i) assert(strip.spanStartingAt(start + i) == 0);
            start += width;
            ++chunks;
        }
        assert(start == -44 + count && chunks == (count + 5) / 6);
        assert(strip.spanStartingAt(-45) == 0 && strip.spanStartingAt(start) == 0);
    }

    ridges::Runs broken;
    for (int cell : {6, 3, 2, 5, 1, 9}) broken.add(cell);
    assert(broken.spanStartingAt(1) == 3);
    assert(broken.spanStartingAt(4) == 0);
    assert(broken.spanStartingAt(5) == 2);
    assert(broken.spanStartingAt(9) == 1);
}
