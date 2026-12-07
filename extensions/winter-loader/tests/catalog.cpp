#include "../src/index-response.hpp"
#include "../../../winter-mod-transfer/src/archive.hpp"
#include <cassert>
#include <fstream>
#include <cmath>
#include <set>
#include <iostream>

int main(int argc,char** argv){
    assert(argc>=2);
    std::set<std::string> ids;
    std::array<int,5> counts{};
    for(auto const& entry:std::filesystem::directory_iterator(argv[1])){
        if(entry.path().extension()!=".wmod")continue;
        transfer::Reader reader;assert(reader.open(entry.path()));assert(reader.count()==1 && reader.find("manifest.json")==0);
        auto raw=reader.read(0,32768);assert(raw);
        auto p=wmod::parse(*raw);assert(p && ids.insert(p->id).second);
        assert(entry.path().stem()==p->id);++counts[size_t(p->kind)];
        if(p->grid.valid()){
            auto& g=p->grid;
            std::vector<unsigned> raster(g.width*g.height,wmod::transparent);
            g.rectangles([&](float x,float y,float u,float v,unsigned c){
                int left=std::lround(x*g.width),right=std::lround(u*g.width);
                int top=std::lround((1-v)*g.height),bottom=std::lround((1-y)*g.height);
                assert(left<right && top<bottom && c<g.colorCount);
                for(int j=top;j<bottom;++j)for(int i=left;i<right;++i){
                    assert(raster[j*g.width+i]==wmod::transparent);raster[j*g.width+i]=c;
                }
            });
            assert(std::equal(raster.begin(),raster.end(),g.pixels.begin()));
        }
    }
    assert((counts==std::array{16,16,8,6,8}));
    assert(!wmod::parse("{}") && !wmod::identifier("../outside") && !wmod::identifier("demo..bad"));
    auto manifest=R"({"wmod":1,"id":"example.tiles","name":"Tile","version":"1.0.0","author":"Test","description":"Example","type":"material","span":1,"colors":["123456"],"rows":["0"]})";
    auto m=matjson::parse(manifest).unwrap();assert(wmod::parse(m.dump()));
    m["rows"]=matjson::parse(R"(["1"])").unwrap();assert(!wmod::parse(m.dump()));
    m["rows"]=matjson::parse(R"(["."])").unwrap();assert(!wmod::parse(m.dump()));
    m["rows"]=matjson::parse(R"(["0","00"])").unwrap();assert(!wmod::parse(m.dump()));
    assert(!wmod::indexPage(matjson::Value::object()));
    auto empty=matjson::parse(R"({"payload":{"count":0,"data":[]}})").unwrap();assert(wmod::indexPage(empty)->mods.empty());
    for(int i=2;i<argc;++i){
        std::ifstream in(argv[i]);std::string raw((std::istreambuf_iterator<char>(in)),{});
        auto json=matjson::parse(raw);assert(json);auto page=wmod::indexPage(json.unwrap());
        assert(page && page->total>=int(page->mods.size()) && !page->mods.empty() && page->mods.size()<=5);
        for(auto& [id,name]:page->mods)assert(!name.empty() && wmod::identifier(id));
        std::cout<<page->total<<" results, first match "<<page->mods.front().first<<"\n";
    }
    std::cout<<ids.size()<<" packages verified\n";
}
