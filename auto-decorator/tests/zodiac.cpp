#include "../src/relief.hpp"
#include <cassert>

int main() {
    // Adjacent chunks and independently decorated selections must agree about the
    // diamond positions, including when they straddle the editor's zero axes.
    for (int chunkX=-8; chunkX<=8; ++chunkX) {
        for (int chunkY=-6; chunkY<=6; ++chunkY) {
            int diamonds=0;
            for (int x=chunkX*5; x<chunkX*5+5; ++x) {
                for (int y=chunkY*3; y<chunkY*3+3; ++y) {
                    if (!relief::zodiac::emberDiamond(x,y)) continue;
                    ++diamonds;
                    for (int dx=-1; dx<=1; ++dx)
                        for (int dy=-1; dy<=1; ++dy)
                            if (dx || dy) assert(!relief::zodiac::emberDiamond(x+dx,y+dy));
                }
            }
            assert(diamonds==1);
        }
    }

    std::array<int,styles::themes.size()> visible{};
    ++visible[static_cast<size_t>(styles::Style::Winter)]; // pinned outside the grid
    for (size_t i=0; i<styles::pages.size(); ++i) {
        auto page=styles::pages[i];
        if (i==static_cast<size_t>(styles::Tab::FrutigerAero)) assert(page.size()==10);
        else assert(!page.empty() && page.size()<=9);
        for (auto style:page) {
            assert(styles::tabFor(style)==static_cast<styles::Tab>(i));
            ++visible[static_cast<size_t>(style)];
        }
    }
    for (int count:visible) assert(count==1);

    auto const& winter=styles::resolve("Winter");
    assert(winter.style==styles::Style::Winter && !winter.zodiac() && !winter.realistic());
    assert(styles::themes[static_cast<size_t>(winter.style)].name=="Winter");
    for (auto style : styles::zodiacStyles) {
        auto const& theme=styles::themes[static_cast<size_t>(style)];
        assert(styles::resolve(theme.name).style==style);
        assert(styles::tabFor(style)==styles::Tab::Zodiac);
        assert(theme.zodiacHaloOrder()+2<theme.frameOrder);
    }
}
