#pragma once
#include "sequence.hpp"
#include <iomanip>
#include <locale>
#include <string_view>
#include <sstream>

namespace circles {
    // Preserve all saved settings on a legacy rail except the previous HSV dimming.
    // A normal GD group assignment makes the opacity editable after export.
    inline std::string withEdgeAlpha(std::string_view saved,int group) {
        if(saved.ends_with(';'))saved.remove_suffix(1);
        std::string out,groups;
        while(!saved.empty()) {
            auto comma=saved.find(',');
            if(comma==saved.npos)return {};
            auto key=saved.substr(0,comma);
            saved.remove_prefix(comma+1);
            comma=saved.find(',');
            auto value=saved.substr(0,comma);
            if(key=="57")groups=value;
            else if(key!="41" && key!="42" && key!="43" && key!="44") {
                out.append(key).append(",").append(value).append(",");
            }
            if(comma==saved.npos)break;
            saved.remove_prefix(comma+1);
        }
        if(out.empty())return {};
        return out+"57,"+(groups.empty()?"":groups+".")+std::to_string(group)+";";
    }

    inline std::string edgeAlphaRecord(int group,float y,int layer,int layer2) {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out<<"1,1007,2,0,3,"<<std::fixed<<std::setprecision(4)<<y
           <<",36,1,20,"<<layer<<",61,"<<layer2<<",51,"<<group<<",10,0,35,0.55;";
        return out.str();
    }

    inline std::string record(Trigger const& t,int layer,int layer2) {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out<<std::fixed<<std::setprecision(4)<<"1,"<<t.id<<",2,"<<t.x<<",3,"<<t.y
           <<",36,1,20,"<<layer<<",61,"<<layer2;
        if(t.id==899 || t.id==1006)out<<",7,"<<t.color.r<<",8,"<<t.color.g<<",9,"<<t.color.b;
        if(t.id==899)out<<",23,"<<t.target<<",10,0,35,1";
        else out<<",51,"<<t.target;
        if(t.id==1006)out<<",48,0,52,0,45,"<<t.fadeIn<<",46,"<<t.hold<<",47,"<<t.fadeOut<<",86,1";
        if(t.id==1268)out<<",63,"<<t.delay;
        if(t.id==1049)out<<",56,0";
        if(t.phaseGroup)out<<",57,"<<t.phaseGroup<<"."<<t.runGroup<<",62,1,87,1";
        return out.str()+";";
    }
}
