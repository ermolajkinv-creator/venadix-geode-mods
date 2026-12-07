#pragma once
#include <array>
#include <algorithm>
#include <cstdint>

namespace wmod {
constexpr unsigned maxCols=20,maxRows=14,transparent=8;
struct Grid {
    unsigned width=0,height=0,span=1,colorCount=0;
    std::array<unsigned,8> colors{};
    std::array<uint8_t,maxCols*maxRows> pixels{};
    constexpr bool valid() const {return width && height;}
    // Combine equal horizontal runs on successive rows. Coordinates start at
    // the bottom left so the same drawing can be projected into editor space.
    template<class Emit> void rectangles(Emit emit) const {
        std::array<bool,maxCols*maxRows> visited{};
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){
            auto id=y*width+x; auto ink=pixels[id];
            if(visited[id] || ink==transparent)continue;
            unsigned right=x+1,bottom=y+1;
            while(right<width && !visited[y*width+right] && pixels[y*width+right]==ink)++right;
            for(;bottom<height;++bottom) {
                unsigned i=x;
                while(i<right && !visited[bottom*width+i] && pixels[bottom*width+i]==ink)++i;
                if(i!=right)break;
            }
            for(unsigned j=y;j<bottom;++j)for(unsigned i=x;i<right;++i)visited[j*width+i]=true;
            emit(float(x)/width,1.f-float(bottom)/height,float(right)/width,1.f-float(y)/height,ink);
        }
    }
};
constexpr Grid defaultGrid(){
    Grid g;g.width=2;g.height=2;g.colorCount=2;g.colors={0x243b53,0x4c879e};
    g.pixels[1]=1;g.pixels[2]=1;return g;
}
}

