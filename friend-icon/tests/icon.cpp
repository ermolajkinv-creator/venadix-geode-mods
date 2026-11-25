#include "../src/profile.hpp"
#include "../src/raster.hpp"
#include "../src/avatar-plan.hpp"
#include <cassert>
#include <cmath>
#include <vector>

using namespace friendicon;
using mosaic::Pixel;

int main() {
    // The editor avatar and exported art share a square canvas. Only the bright
    // outside ring receives the group Pulse, even when the cube has the same tint.
    mosaic::Image badge{288,288,{}};
    for (int y=0;y<288;++y) for (int x=0;x<288;++x) {
        double radius=std::hypot(x+.5-144,y+.5-144)/288;
        badge.pixels.push_back(radius<.20 || (radius>.450 && radius<.463) ?
            Pixel{168,246,255,255} : Pixel{9,27,42,255});
    }
    auto avatar=avatarPlan(badge);
    assert(avatar.canvasWidth==144 && avatar.canvasHeight==144 && avatar.sourceColors);
    size_t pulsed=0;
    for (auto tile:avatar.tiles) if (isAvatarRim(tile,avatar.preview.width)) {
        ++pulsed;
        assert(tile.color.g>140 && std::hypot(tile.x+tile.width*.5-72,tile.y+tile.height*.5-72)>62);
    }
    assert(pulsed>16 && pulsed<avatar.tiles.size() && avatar.opacityLevels.empty());
    assert(avatarPlan({128,64,{}}).tiles.empty());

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
    assert(iconPlan(raw,100,100).tiles.empty());
    assert(iconPlan(raw,50,40).tiles.empty());
    assert(blockPixelSize({}) == 0.f);
    // Asymmetric icon with an internal hole, a translucent rim and a unique upper-left pixel.
    for (int y=16; y<76; ++y) for (int x=10; x<90; ++x)
        raw[y*100+x] = x<14 ? Pixel{0,0,128,128} : Pixel{240,110,10,255};
    for (int y=30; y<60; ++y) for (int x=40; x<60; ++x) raw[y*100+x]={};
    for (int y=16; y<24; ++y) for (int x=10; x<18; ++x) raw[y*100+x]={255,255,255,255};
    auto plan=iconPlan(raw,100,100);
    auto const& image=plan.preview;
    assert(image.width==72 && image.height==54);
    assert(plan.canvasWidth*blockPixelSize(plan)==30.f);
    assert(plan.canvasHeight*blockPixelSize(plan)==22.5f);
    assert((image.pixels.front()==Pixel{255,255,255,255}));
    assert((image.pixels.back()==Pixel{240,110,10,255}));
    assert((image.pixels[53*72]==Pixel{0,0,255,128}));
    assert(image.pixels[27*72+36].a==0);
    std::vector<Pixel> restored(image.pixels.size());
    for (auto tile:plan.tiles) for (int y=tile.y; y<tile.y+tile.height; ++y)
        for (int x=tile.x; x<tile.x+tile.width; ++x) restored[y*image.width+x]=tile.color;
    assert(restored==image.pixels);

    // One-sample markings survive even on a skin that used to trip the 1400-object budget.
    std::vector<Pixel> markings(72*72);
    for (int y=0; y<72; ++y) for (int x=0; x<72; ++x) {
        uint8_t alpha=static_cast<uint8_t>(8*((x+y)%31+1));
        markings[y*72+x]=(x+y)%2 ? Pixel{alpha,0,0,alpha} : Pixel{0,alpha,0,alpha};
    }
    auto detailed=iconPlan(markings,72,72);
    assert(detailed.tiles.size()==72*72 && detailed.opacityLevels.size()==31);
    assert(detailed.canvasHeight*blockPixelSize(detailed)==30.f);
    for (int i=0; i<72*72; ++i) {
        auto pixel=detailed.preview.pixels[i];
        assert(pixel.r==(markings[i].r ? 255 : 0));
        assert(pixel.g==(markings[i].g ? 255 : 0));
        assert(std::abs(int(pixel.a)-int(markings[i].a))<=4);
    }

    // A thin vertical outline has empty margins and one faint outlying sample
    // that disappears when filtered. Only visible art should count towards its size.
    std::vector<Pixel> tall(200*200);
    for (int y=60; y<180; ++y) for (int x=40; x<100; ++x)
        tall[y*200+x]={16,0,0,16};
    tall[40*200+40]={4,0,0,4};
    auto outline=iconPlan(tall,200,200);
    float unit=blockPixelSize(outline);
    assert(!outline.tiles.empty() && outline.canvasHeight*unit==30.f);
    assert(std::abs(outline.canvasWidth*unit-15.f)<unit);
    assert(outline.preview.pixels.front().a && outline.preview.pixels.back().a);
}
