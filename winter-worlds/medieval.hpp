#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <string_view>

namespace winter::medieval {
struct Location {
    std::string_view name;
    unsigned sky, stone, mortar, highlight, ornament;
};
inline constexpr std::array locations{
    Location{"Marcher Keep",     0x628aba,0x444e60,0x85909b,0xf5dfaa,0xc96a55},
    Location{"Rose Abbey",       0xb497bd,0x514056,0xa37e87,0xffdbac,0xe889ae},
    Location{"Timber Borough",   0x88afba,0x563523,0x905e3f,0xf7dfaf,0xb6c786},
    Location{"Moss Aqueduct",    0x87aca9,0x374b45,0x788b72,0xdbe4ac,0x71bfbd},
    Location{"River Mill",       0x77adcc,0x344c55,0x946749,0xf6d598,0x89d7dd},
    Location{"Ember Smithy",     0x866974,0x382f37,0x796256,0xffc97c,0xfe8159},
    Location{"Saffron Market",   0x92b5cd,0x65402d,0xaf773f,0xffdc83,0xc95157},
    Location{"Border Beacon",    0x677995,0x343b51,0x757383,0xffcf81,0xd77a46},
    Location{"Merchants Wharf",  0x648f9f,0x324451,0x976e4b,0xf0d4a0,0x78bfc2},
    Location{"Royal Gatehouse",  0x9593b4,0x453951,0x89758f,0xf4deab,0xb989d0},
    Location{"Golden Brown",     0x287dff,0x4c331b,0xc69500,0xffdf83,0xd79c42}
};
inline constexpr size_t golden = locations.size()-1;
struct Lighting { std::string_view name; unsigned sky, shade, sun; int shadeMix, sunMix; };
inline constexpr std::array lighting{
    Lighting{"Original", 0,0,0,0,0},
    Lighting{"Morning",  0x459bf4,0x486993,0xffe6aa,20,24},
    Lighting{"Overcast", 0x95acbb,0x596a76,0xd4e1df,38,47},
    Lighting{"Sunset",   0xda7963,0x6d3b58,0xffac59,40,52},
    Lighting{"Moonlight",0x233359,0x263552,0xa7c6ff,60,67}
};
constexpr size_t lightIndex(std::string_view name) {
    for (size_t i=0;i<lighting.size();++i) if(lighting[i].name==name) return i;
    return 0;
}
constexpr unsigned blend(unsigned a,unsigned b,int percent) {
    unsigned out=0;
    for(int shift : {0,8,16}) out|=((((a>>shift)&255)*(100-percent)+((b>>shift)&255)*percent+50)/100)<<shift;
    return out;
}
// Geode's additive HSV on the white channel (1011), with three decimal places.
constexpr auto hsv(unsigned rgb) {
    int r=rgb>>16,g=(rgb>>8)&255,b=rgb&255;
    int high=std::max({r,g,b}), low=std::min({r,g,b}), d=high-low;
    int hue=d==0?0:high==r?60*(g-b)/d:high==g?120+60*(b-r)/d:240+60*(r-g)/d;
    if(hue>180) hue-=360;
    int sat=high?(1000*d+high/2)/high:0, dim=(1000*(255-high)+127)/255;
    std::array<char,32> out{}; int n=0;
    auto integer=[&](int v){ if(v<0){out[n++]='-';v=-v;} if(v>=100)out[n++]=char('0'+v/100);
        if(v>=10)out[n++]=char('0'+v/10%10);
        out[n++]=char('0'+v%10); };
    auto decimal=[&](int v){integer(v/1000);out[n++]='.';for(int k:{100,10,1})out[n++]=char('0'+v/k%10);};
    integer(hue);out[n++]='a';decimal(sat);out[n++]='a';if(dim)out[n++]='-';decimal(dim);
    for(char c:std::string_view("a1a1"))out[n++]=c;
    return out;
}
struct Paint {
    unsigned sky,stone,frame,glow,accent,secondary;
    std::array<std::array<char,32>,8> ink;
};
constexpr Paint paint(Location site,Lighting light) {
    unsigned stone=blend(site.stone,light.shade,light.shadeMix);
    unsigned frame=blend(site.mortar,light.shade,light.shadeMix);
    unsigned accent=blend(site.highlight,light.sun,light.sunMix);
    unsigned secondary=blend(site.ornament,light.sun,light.sunMix/2);
    unsigned glow=blend(frame,accent,57);
    return {light.sky?light.sky:site.sky,stone,frame,glow,accent,secondary,
        {hsv(frame),hsv(stone),hsv(glow),hsv(accent),hsv(secondary),
         hsv(blend(stone,frame,30)),hsv(blend(stone,frame,58)),hsv(blend(stone,frame,80))}};
}
inline constexpr auto paints=[]{
    std::array<std::array<Paint,lighting.size()>,locations.size()> all{};
    for(size_t i=0;i<locations.size();++i) for(size_t j=0;j<lighting.size();++j)
        all[i][j]=paint(locations[i],lighting[j]);
    return all;
}();

struct Point { int x,y; };
// Paths use a ten-unit engraving grid. Ink 0 catches the sun, ink 1 is the material.
template<class Line,class Dot>
void engrave(unsigned site,bool focal,bool mirror,Line line,Dot dot) {
    float xScale=mirror?-.049f:.049f;
    auto path=[&](int ink,std::initializer_list<Point> points) {
        auto a=points.begin(); for(auto b=a+1;b!=points.end();a=b++)
            line(a->x*xScale,a->y*.049f,b->x*xScale,b->y*.049f,ink?.033f:.045f,ink);
    };
    switch(site) {
    case 0: // merlons and arrow slit
        path(0,{{-5,-3},{-5,3},{-3,3},{-3,1},{-1,1},{-1,3},{1,3},{1,1},{3,1},{3,3},{5,3},{5,-3}});
        if(focal) path(1,{{0,-3},{0,-1}});break;
    case 1: // pointed lancet and tracery
        path(0,{{-3,-4},{-3,1},{0,5},{3,1},{3,-4},{-3,-4}});
        path(1,{{0,-4},{0,1}});if(focal)path(1,{{-3,1},{0,-1},{3,1}});break;
    case 2: // timber gable with diagonal bracing
        path(0,{{-5,0},{0,4},{5,0}});path(1,{{-4,0},{-4,-4},{4,-4},{4,0},{-4,0}});
        if(focal)path(0,{{-4,-4},{0,0},{4,-4}});break;
    case 3: // twin semicircular arches and a cap course
        path(0,{{-5,-4},{-5,0},{-4,2},{-2,2},{0,0},{0,-4},{0,0},{2,2},{4,2},{5,0},{5,-4}});
        path(1,{{-5,4},{5,4}});break;
    case 4: // octagonal waterwheel and its paddles
        path(0,{{-4,-2},{-4,2},{-2,4},{2,4},{4,2},{4,-2},{2,-4},{-2,-4},{-4,-2}});
        path(1,{{-4,-2},{4,2}});path(1,{{-2,4},{2,-4}});
        if(focal)dot(0,0,.065f,0);break;
    case 5: // anvil horn, heel and foot
        path(0,{{-5,2},{5,2},{3,0},{1,0},{1,-2},{3,-3},{-3,-3},{-1,-2},{-1,0},{-3,0},{-5,2}});
        if(focal)dot(.14f,.21f,.052f,1);break;
    case 6: // striped awning and stall
        path(0,{{-5,0},{-3,3},{3,3},{5,0},{-5,0}});
        path(1,{{-4,0},{-4,-4},{4,-4},{4,0}});if(focal)path(1,{{-1,3},{-2,0}});break;
    case 7: // beacon basket and flame
        path(1,{{-3,1},{-2,-1},{2,-1},{3,1},{-3,1}});path(1,{{-2,-4},{0,-1},{2,-4}});
        path(0,{{-2,2},{0,5},{0,3},{2,4},{1,2}});break;
    case 8: // pivot crane, jib and suspended load
        path(1,{{-4,-4},{-4,4},{4,2},{-4,-1}});path(0,{{4,2},{4,-2},{2,-2}});
        if(focal)path(0,{{-5,-4},{-2,-4}});break;
    case 9: // portcullis with pointed ends
        path(0,{{-4,-4},{-4,2},{0,4},{4,2},{4,-4}});path(1,{{-4,0},{4,0}});
        for(int x:{-2,0,2})path(1,{{x,2},{x,-2}});break;
    default: // The reference descends one tile per pier at x=945,1020,...,1245.
        for(int i=0;i<5;++i){
            int x=-5+i*2, y=4-i;
            path(0,{{x,y},{x+1,y}});path(1,{{x,y},{x,-3}});
        }
        if(focal)path(0,{{-5,-4},{4,-4}});break;
    }
}
}
