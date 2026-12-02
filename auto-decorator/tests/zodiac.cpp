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
        else if (i!=static_cast<size_t>(styles::Tab::Levels)) assert(!page.empty() && page.size()<=9);
        for (auto style:page) {
            assert(styles::tabFor(style)==static_cast<styles::Tab>(i));
            ++visible[static_cast<size_t>(style)];
        }
    }
    for (int count:visible) assert(count==1);
    assert(styles::pages[static_cast<size_t>(styles::Tab::Levels)].data()==styles::levelStyles.data());
    for (size_t count : {0u,1u,6u,7u,12u,13u,100u}) {
        auto n=styles::levelPageCount(count);
        assert(n==(count+5)/6);
        for (size_t i=0; i<count; ++i) {
            size_t matches=0;
            for (size_t page=0; page<n; ++page) matches+=styles::onLevelPage(i,page);
            assert(matches==1 && styles::onLevelPage(i,i/6));
        }
    }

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
