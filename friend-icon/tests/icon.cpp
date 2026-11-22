#include "../src/profile.hpp"
#include "../src/raster.hpp"
#include <cassert>
#include <vector>

using namespace friendicon;
using mosaic::Pixel;

int main() {
    auto account=findAccount("1:Orbit2:16:9|1:Orbit:2:17:14:4:16:341#999:0:10","oRBit");
    assert(account && account->id==341 && account->type==4);
    assert(!findAccount("-1","Orbit") && !findAccount("1:Orbit2:16:341","Orbit"));
    assert(!findAccount("1:Orbit:16:12x","Orbit"));
    auto profile=readProfile("1:Orbit:20::16:341:21:19:25:63:10:0:11:6:28:1:51:0",*account,"orbit");
    assert(profile && profile->icon==63 && profile->type==4 && profile->glow==0);
    assert(profile->primary==0 && profile->secondary==6);
    assert(!readProfile("1:Orbit:16:12:25:63:10:0:11:6",*account,"Orbit"));
    assert(!readProfile("1:Orbit2:16:341:25:63:10:0:11:6",*account,"Orbit"));
    assert(!readProfile("1:Orbit:16:341:21:19:10:0:11:6",*account,"Orbit"));

    auto displayed=findAccount("1:Orbit:16:341:9:54:14:4","Orbit");
    auto visible=readProfile("1:Orbit:16:341:25:63:10:0:11:6",*displayed,"Orbit");
    assert(visible && visible->icon==54);

    auto old=findAccount("1:Old:16:5","Old");
    assert(old && old->type==0);
    auto legacy=readProfile("1:Old:16:5:21:7:10:5:11:9:28:1",*old,"old");
    assert(legacy && legacy->glow==9);
    constexpr std::array keys{"21","22","23","24","25","26","43","53","54"};
    for (int type=0;type<9;++type) {
        auto data=std::string("16:3:1:User:11:4:10:0:28:0:51:2:")+keys[type]+":8";
        auto p=readProfile(data,Account{3,type},"USER");
        assert(p && p->type==type && p->icon==8 && !p->glow);
    }

    std::vector<Pixel> raw(100*100);
    assert(iconImage(raw,100,100).pixels.empty());
    assert(iconImage(raw,50,40).pixels.empty());
    // Asymmetric icon with an internal hole, a translucent rim and a unique upper-left pixel.
    for(int y=16;y<76;++y) for(int x=10;x<90;++x)
        raw[y*100+x] = x<14 ? Pixel{0,0,128,128} : Pixel{240,110,10,255};
    for(int y=30;y<60;++y) for(int x=40;x<60;++x) raw[y*100+x]={};
    for(int y=16;y<24;++y) for(int x=10;x<18;++x) raw[y*100+x]={255,255,255,255};
    auto image=iconImage(raw,100,100);
    assert(image.width==48 && image.height==36);
    assert((image.pixels.front()==Pixel{255,255,255,255}));
    assert((image.pixels.back()==Pixel{240,110,10,255}));
    assert((image.pixels[35*48]==Pixel{0,0,255,128}));
    assert(image.pixels[18*48+24].a==0);
    auto plan=mosaic::sourcePlan(image,1400);
    assert(plan.sourceColors && plan.objectCount()<=1400 && !plan.tiles.empty());
    std::vector<Pixel> restored(image.pixels.size());
    for(auto tile:plan.tiles) for(int y=tile.y;y<tile.y+tile.height;++y)
        for(int x=tile.x;x<tile.x+tile.width;++x) restored[y*image.width+x]=tile.color;
    assert(restored==image.pixels);
}
