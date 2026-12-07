#pragma once
#include "manifest.hpp"

namespace wmod {
struct IndexPage {std::vector<std::pair<std::string,std::string>> mods; int total=0;};
inline std::expected<IndexPage,std::string> indexPage(matjson::Value const& json){
    auto const& payload=json["payload"];auto const& rows=payload["data"];auto count=payload["count"].asInt().unwrapOr(-1);
    if(!rows.isArray()||count<0||count>10000000)return std::unexpected("Unexpected index response.");
    IndexPage result;result.total=int(count);
    for(auto const& item:rows) {
        auto id=item["id"].asString().unwrapOr("");
        if(!identifier(id))continue;
        auto const& versions=item["versions"];
        auto name=versions.isArray() && versions.size()?versions[0]["name"].asString().unwrapOr(id):id;
        result.mods.emplace_back(id,caption(name,100)?name:id);
    }
    return result;
}
}
