#pragma once
#include <matjson.hpp>
#include <algorithm>
#include <string>

namespace wintertype {
inline std::string lower(std::string s) {
    for(char& c:s) if(c>='A' && c<='Z') c+='a'-'A';
    return s;
}
inline std::string familyKey(std::string name) {
    name=lower(std::move(name));
    std::erase_if(name,[](char c){return c==' ' || c=='-' || c=='_';});
    return name;
}
inline std::string fontURL(std::string_view manifest,std::string const& family) {
    if(manifest.starts_with(")]}'")) manifest.remove_prefix(4);
    auto json=matjson::parse(manifest);
    if(!json) return {};
    auto const& refs=json.unwrap()["manifest"]["fileRefs"];
    if(!refs.isArray()) return {};
    auto regular=familyKey(family)+"regular";
    int best=99;
    std::string url;
    for(auto const& record:refs) {
        auto name=lower(record["filename"].asString().unwrapOr(""));
        auto link=record["url"].asString().unwrapOr("");
        if(!link.starts_with("https://fonts.gstatic.com/") ||
           !(name.ends_with(".ttf") || name.ends_with(".otf"))) continue;
        auto stem=name.substr(name.find_last_of('/')==name.npos?0:name.find_last_of('/')+1);
        stem.resize(stem.size()-4);
        int score=familyKey(stem)==regular ? 0 : name.find("italic")!=name.npos ? 6 :
            name.find('[')!=name.npos ? 1 : stem.ends_with("-regular") ? 2 :
            stem.ends_with("-medium") ? 3 : 4;
        if(score<best){best=score;url=std::move(link);}
    }
    return url;
}
}
