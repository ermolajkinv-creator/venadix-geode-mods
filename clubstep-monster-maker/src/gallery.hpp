#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <iterator>
#include <string>
#include <fmt/format.h>

namespace gallery {
    struct Piece {
        float x,y;
        char const* properties;
        std::array<std::uint8_t,3> groups{};
        std::uint8_t target=0, pivot=0;
    };
    struct Design {
        char const* title;
        std::span<Piece const> pieces;
        int visibleAndHiddenParts, groupCount;
        unsigned initiallyHiddenGroups;
        float left,bottom;
        int detailCount;

        std::span<Piece const> parts(bool detailed) const {
            return detailed ? pieces : pieces.first(pieces.size()-detailCount);
        }
    };
    #include "gallery-data.inc"

    inline void append(std::string& out,Piece const& piece,float x,float y,int layer,
                       std::span<int const> groupIDs) {
        fmt::format_to(std::back_inserter(out),"{},2,{:.4f},3,{:.4f},20,{}",
                       piece.properties,piece.x+x,piece.y+y,layer);
        if(!groupIDs.empty()) {
            bool first=true;
            for(auto group:piece.groups) {
                if(!group)break;
                out+=first?",57,":".";
                fmt::format_to(std::back_inserter(out),"{}",groupIDs[group]);
                first=false;
            }
            if(piece.target)fmt::format_to(std::back_inserter(out),",51,{}",groupIDs[piece.target]);
            if(piece.pivot)fmt::format_to(std::back_inserter(out),",71,{}",groupIDs[piece.pivot]);
        }
        out.push_back(';');
    }

    inline std::string preview(Design const& design,bool detailed) {
        std::string data;
        auto draw=[&](Piece const& p) {
            bool hidden=false;
            for(auto group:p.groups)hidden|=bool(design.initiallyHiddenGroups & (1u<<group));
            if(!hidden)append(data,p,360,360,0,{});
        };
        for(auto const& p:design.pieces.first(design.visibleAndHiddenParts))draw(p);
        if(detailed)for(auto const& p:design.pieces.last(design.detailCount))draw(p);
        return data;
    }
}
