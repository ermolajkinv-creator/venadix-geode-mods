#include "../src/image.hpp"
#include <cassert>
#include <set>

using namespace mosaic;

int main() {
    Image detailed{128,32,std::vector<Pixel>(128*32, {54,63,72,255})};
    auto high = plan(detailed,128,Palette::Original,2000);
    assert(high.canvasWidth == 128 && high.preview.width == 128);
    Image image{96,64,std::vector<Pixel>(96*64)};
    for (int y = 0; y < image.height; ++y) for (int x = 0; x < image.width; ++x)
        image.pixels[y*image.width+x] = {uint8_t(x*2),uint8_t(y*4),uint8_t(x*11+y*7),
                                         uint8_t(x<5 ? 0 : 255)};

    for (auto palette : {Palette::Original,Palette::Arcade16,Palette::Pocket4,Palette::Winter}) {
        auto full = plan(image,96,palette);
        for (size_t cap : {0,1,250,500,1000}) {
            auto result = plan(image,96,palette,cap);
            assert(!cap || result.tiles.size() <= cap);
            assert(result.canvasWidth == 96 && result.canvasHeight == 64);
            auto& pic = result.preview;
            if (!cap || full.tiles.size() <= cap) assert(pic.pixels == full.preview.pixels);
            std::set<int> colors;
            std::vector<Pixel> rendered(pic.pixels.size());
            for (auto tile : result.tiles) {
                colors.insert(tile.color.r<<16 | tile.color.g<<8 | tile.color.b);
                for (int y=tile.y; y<tile.y+tile.height; ++y)
                    for (int x=tile.x; x<tile.x+tile.width; ++x) {
                        auto& pixel = rendered.at(y*pic.width+x);
                        assert(pixel.a == 0);
                        pixel = tile.color;
                    }
            }
            assert(rendered == pic.pixels);
            if (palette == Palette::Arcade16) assert(colors.size() <= 16);
            if (palette == Palette::Winter) {
                assert(colors.size() <= 8);
                for (auto t : result.tiles) assert(t.color.r < t.color.g && t.color.g < t.color.b);
            }
            if (palette == Palette::Pocket4) assert(colors.size() <= 4);
            if (!cap) for (size_t i=0; i<pic.pixels.size(); ++i)
                assert(pic.pixels[i].a == image.pixels[i].a);
        }
    }
    auto single = plan({1,1,{{255,255,255,255}}},96,Palette::Pocket4,1);
    assert(single.tiles.size()==1 && (single.tiles[0].color==Pixel{155,188,15,255}));
    auto empty = plan({2,2,std::vector<Pixel>(4)},96,Palette::Arcade16,1);
    assert(empty.tiles.empty() && empty.preview.width==2 && empty.canvasWidth==2);

    Image source{193,137,std::vector<Pixel>(193*137)};
    for (int y=0; y<source.height; ++y) for (int x=0; x<source.width; ++x)
        source.pixels[y*source.width+x]={uint8_t(x),uint8_t(y),uint8_t(x^y),uint8_t(1+(x+y)%255)};
    auto exact=sourcePlan(source,65536);
    assert(exact.sourceColors && exact.preview.pixels==source.pixels);
    assert(exact.tiles.size()==source.pixels.size() && exact.opacityLevels.size()==254);
    for (auto t : exact.tiles) {
        assert(t.width==1 && t.height==1 && t.color==source.pixels.at(t.y*source.width+t.x));
    }
    auto smaller=sourcePlan(source,4096);
    assert(smaller.canvasWidth==193 && smaller.canvasHeight==137);
    assert(smaller.preview.width<193 && smaller.objectCount()>0 && smaller.objectCount()<=4096);
    auto strip=sourcePlan({4,2,{{3,4,5,0},{3,4,5,1},{3,4,5,254},{3,4,5,255},
                                {7,8,9,0},{3,4,5,1},{3,4,5,254},{3,4,5,255}}},5);
    assert(strip.tiles.size()==3 && strip.objectCount()==5 && strip.preview.pixels[0]==Pixel{});
    assert(strip.opacityLevels==std::vector<uint8_t>({1,254}));
    for (auto t : strip.tiles) assert(t.height==2);
    assert(sourcePlan({1,1,{{1,2,3,128}}},1).objectCount()==0);
    auto flat=sourcePlan({512,512,std::vector<Pixel>(512*512,{120,180,30,90})},2);
    assert(flat.preview.width==512 && flat.objectCount()==2 && flat.tiles[0].width==512);
}
