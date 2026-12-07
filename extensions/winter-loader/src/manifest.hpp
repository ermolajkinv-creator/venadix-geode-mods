#pragma once
#include "grid.hpp"
#include <matjson.hpp>
#include <charconv>
#include <expected>
#include <string>
#include <vector>

namespace wmod {
enum class Kind {Material, Stamp, Hud, Select, Community};
inline constexpr std::array labels{"Materials","Stamps","HUD","Select","Geode"};
inline constexpr std::array metrics{"percent","attempt","jumps","best","time","mode"};
struct Pack {
    Kind kind{};
    std::string id,name,author,version,description,target;
    std::array<unsigned,3> revision{};
    Grid grid;
    std::vector<unsigned> fields;
    std::vector<int> objects;
    unsigned anchor=0,color=0xffffff;
};
inline bool identifier(std::string_view s){
    if(s.size()<3 || s.size()>64 || s.front()=='.' || s.back()=='.' || s.find('.')==s.npos || s.find("..")!=s.npos)return false;
    return std::all_of(s.begin(),s.end(),[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.';});
}
inline bool caption(std::string_view s,size_t limit){
    return !s.empty() && s.size()<=limit && std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32 || c==127;});
}
inline bool rgb(std::string_view s,unsigned& color){
    if(s.size()!=6)return false;
    auto result=std::from_chars(s.data(),s.data()+6,color,16);
    return result.ec==std::errc{} && result.ptr==s.data()+6;
}
inline bool revision(std::string_view s,std::array<unsigned,3>& parts) {
    for(unsigned i=0;i<3;++i) {
        size_t pos=s.find('.');
        if((i==2)!=(pos==s.npos))return false;
        auto field=s.substr(0,pos);
        if(field.empty()||field.size()>5)return false;
        auto result=std::from_chars(field.data(),field.data()+field.size(),parts[i]);
        if(result.ec!=std::errc{}||result.ptr!=field.data()+field.size())return false;
        if(i<2)s.remove_prefix(pos+1);
    }
    return true;
}
inline std::expected<Pack,std::string> parse(std::string const& raw) {
    if(raw.size()>32768)return std::unexpected("Manifest exceeds 32 KiB.");
    auto doc=matjson::parse(raw);
    if(!doc || !doc.unwrap().isObject())return std::unexpected("Invalid manifest JSON.");
    auto const& j=doc.unwrap();
    if(j["wmod"].asInt().unwrapOr(0)!=1)return std::unexpected("Unsupported WMOD version.");
    auto str=[&](char const* key){return j[key].asString().unwrapOr("");};
    Pack p; p.id=str("id");p.name=str("name");p.author=str("author");p.description=str("description");p.version=str("version");
    if(!identifier(p.id)||!caption(p.name,60)||!caption(p.author,80)||!caption(p.description,200)||!revision(p.version,p.revision))
        return std::unexpected("Invalid package identity, version or description.");
    auto type=str("type");
    if(type=="geode"){
        p.kind=Kind::Community;p.target=str("mod");
        if(!identifier(p.target))return std::unexpected("Invalid Geode mod ID.");
    } else if(type=="select"){
        p.kind=Kind::Select;
        if(!j["objects"].isArray())return std::unexpected("Missing object IDs.");
        for(auto const& v:j["objects"]){
            auto id=v.asInt().unwrapOr(0);
            if(id<1||id>65535||p.objects.size()>=64)return std::unexpected("Invalid object ID list.");
            p.objects.push_back(int(id));
        }
        if(p.objects.empty())return std::unexpected("Empty object ID list.");
    } else if(type=="hud") {
        p.kind=Kind::Hud;auto anchor=str("anchor");
        constexpr std::array corners{"top-left","top-right","bottom-left","bottom-right"};
        auto corner=std::find(corners.begin(),corners.end(),anchor);
        if(corner==corners.end() || !rgb(str("color"),p.color))return std::unexpected("Invalid HUD placement or colour.");
        p.anchor=unsigned(corner-corners.begin());
        if(!j["fields"].isArray())return std::unexpected("Missing HUD fields.");
        for(auto const& value:j["fields"]){
            auto field=value.asString().unwrapOr("");auto it=std::find(metrics.begin(),metrics.end(),field);
            if(it==metrics.end() || std::find(p.fields.begin(),p.fields.end(),it-metrics.begin())!=p.fields.end())
                return std::unexpected("Unknown or repeated HUD field.");
            p.fields.push_back(unsigned(it-metrics.begin()));
        }
        if(p.fields.empty()||p.fields.size()>4)return std::unexpected("Use one to four HUD fields.");
    } else if(type=="material"||type=="stamp"){
        p.kind=type=="stamp"?Kind::Stamp:Kind::Material;
        auto& g=p.grid;auto span=j["span"].asInt().unwrapOr(0);
        if(span<1 || span>8 || !j["colors"].isArray() || !j["rows"].isArray())return std::unexpected("Invalid dimensions or palette.");
        g.span=unsigned(span);
        for(auto const& value:j["colors"]){
            if(g.colorCount==8 || !rgb(value.asString().unwrapOr(""),g.colors[g.colorCount]))return std::unexpected("Invalid palette colour.");
            ++g.colorCount;
        }
        bool painted=false;
        for(auto const& value:j["rows"]){
            auto row=value.asString().unwrapOr("");
            if(g.height>=maxRows || row.empty() || row.size()>maxCols || (g.height && g.width!=row.size()))return std::unexpected("Invalid grid dimensions.");
            g.width=unsigned(row.size());
            for(unsigned i=0;i<g.width;++i){
                char c=row[i];unsigned ink=transparent;
                if(c>='0' && c<'0'+int(g.colorCount)){ink=c-'0';painted=true;}
                else if(c!='.' || p.kind==Kind::Material)return std::unexpected("Grid references an unknown colour.");
                g.pixels[g.height*g.width+i]=uint8_t(ink);
            }
            ++g.height;
        }
        if(!g.valid()||!painted)return std::unexpected("Empty drawing.");
    } else return std::unexpected("Unsupported package type.");
    return p;
}
}

