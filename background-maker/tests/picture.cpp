#include "../src/picture.hpp"
#include <cassert>
int main() {
    using namespace background;
    mosaic::Image source{1,3,{{255,0,0,255},{0,0,0,0},{0,0,255,255}}};
    auto pieces=pictureArt(source);
    assert(pieces.size() >= 4 && pieces.size()<=1001);
    assert(pieces.front().w==panelWidth && pieces.front().h==panelHeight);
    float top=0,bottom=panelHeight;
    for(size_t i=1;i<pieces.size();++i) {
        auto const& p=pieces[i];assert(p.depth==imageTileDepth);
        assert(p.x-p.w/2>=0 && p.x+p.w/2<=panelWidth);
        if(p.color.r>220)top=std::max(top,p.y);
        if(p.color.b>220)bottom=std::min(bottom,p.y);
    }
    assert(top>bottom);
    assert(pictureArt({}).empty());
}
