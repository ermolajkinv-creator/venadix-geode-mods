#include "../src/relief.hpp"
#include "../src/black-blizzard.hpp"
#include "../src/tabby.hpp"
#include "../src/panels.hpp"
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
        else if(i==static_cast<size_t>(styles::Tab::Atlas)) assert(page.size()==20 && styles::levelPageCount(page.size())==4);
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

    styles::Panels<int> panels;
    // In reverse selection order two rows become one panel. Gaps, separately
    // animated groups and editor layers must not bridge to that panel.
    for(int y=1;y>=0;--y) for(int x=2;x>=0;--x)
        panels.add(3*y+x,{30.f*x,30.f*y,30.f*x+30,30.f*y+30},0,0,42);
    panels.add(6,{90,0,120,30},0,0,43);
    panels.add(7,{-30,0,0,30},1,0,42);
    panels.add(8,{120,0,150,30},0,0,42);
    panels.finish();
    assert(panels.get(0)->left==0 && panels.get(0)->right==90 && panels.get(0)->top==60);
    for(int i=1;i<6;++i) assert(panels.get(i)->right==panels.get(i)->left);
    for(int i=6;i<9;++i) assert(panels.get(i)->right-panels.get(i)->left==30);
    assert(!panels.get(9));
    styles::Panels<int> step;
    step.add(0,{-30,-30,0,0},0,0,0);
    step.add(1,{0,-30,30,0},0,0,0);
    step.add(2,{-30,0,0,30},0,0,0);
    step.finish();
    assert(step.get(0)->right==30 && step.get(0)->top==0);
    assert(step.get(2)->right==0 && step.get(2)->top==30);

    auto const& tabby=styles::resolve("Tabby");
    assert(tabby.style==styles::Style::Tabby && tabby.usesLandscape());
    assert(styles::tabFor(tabby.style)==styles::Tab::Levels);
    assert(styles::themes[static_cast<size_t>(tabby.style)].name==tabby.name);
    assert(relief::material(tabby.style).body==tabby.face);
    for (int x=-3; x<=3; ++x) for (int y=-3; y<=3; ++y) {
        auto stripe=styles::tabby::rainbow(x,y);
        assert(stripe!=styles::tabby::rainbow(x+1,y));
        assert(stripe!=styles::tabby::rainbow(x,y+1));
        assert(stripe==styles::tabby::rainbow(x+2,y));
    }
    for (auto band : styles::tabby::stripes) {
        assert(band.upper-band.lower==30 && !band.tint.empty());
        assert(band.left-15>=5444 && band.left+22+15<=5500);
        assert(band.lower-15>=-17 && band.upper+15<=79);
    }
    auto const& blizzard=styles::resolve("Black Blizzard");
    assert(blizzard.style==styles::Style::BlackBlizzard && blizzard.usesLandscape());
    assert(styles::tabFor(blizzard.style)==styles::Tab::Levels);
    assert(styles::themes[static_cast<size_t>(blizzard.style)].name==blizzard.name);
    assert(!relief::material(blizzard.style).body.empty());
    for (int x=-6; x<=6; ++x) for (int y=-6; y<=6; ++y) {
        int i=styles::blizzard::patchIndex(x,y);
        assert(i>=0 && i<3 && styles::blizzard::patchIndex(x+3,y)==i);
        assert(styles::blizzard::patchIndex(x+1,y)!=i);
    }
    for (auto patch:styles::blizzard::patches) {
        bool seen[4][8]{};
        for (auto glint:patch) {
            assert(glint.col>=0 && glint.col<8 && glint.row>=0 && glint.row<4);
            assert(glint.turns>=0 && glint.turns<4 && !seen[glint.row][glint.col]);
            seen[glint.row][glint.col]=true;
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
