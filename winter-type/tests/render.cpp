#include "../src/render.hpp"
#include <fstream>
#include <cassert>
#include <iterator>

int main(int argc,char** argv) {
    assert(argc==2);
    std::ifstream file(argv[1],std::ios::binary);
    std::vector<uint8_t> font((std::istreambuf_iterator<char>(file)),{});
    using namespace wintertype;
    mosaic::Pixel blue{25,76,202,255},ice{96,235,248,255};
    for(auto axis:{Direction::Across,Direction::Down,Direction::Solid}) {
        auto result=render(font,"Winter Снег",blue,ice,axis);
        assert(result.error.empty() && !result.plan.tiles.empty());
        auto& img=result.plan.preview;
        std::vector<mosaic::Pixel> rebuilt(img.pixels.size());
        for(auto tile:result.plan.tiles)
            for(int y=tile.y;y<tile.y+tile.height;++y)
                for(int x=tile.x;x<tile.x+tile.width;++x)
                    rebuilt[y*img.width+x]=tile.color;
        assert(rebuilt==img.pixels && result.plan.opacityLevels.size()==1);
        int lo=255,hi=0;
        for(auto p:rebuilt) if(p.a) {lo=std::min(lo,int(p.r));hi=std::max(hi,int(p.r));}
        assert(lo==blue.r && hi==(axis==Direction::Solid?blue.r:ice.r));
    }
    assert(!render(font,"   ",blue,ice,Direction::Solid).error.empty());
    assert(!render(font,"漢",blue,ice,Direction::Across).error.empty());
    assert(!render({},"Test",blue,ice,Direction::Across).error.empty());
}
