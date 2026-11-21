#pragma once
#include "sequence.hpp"
#include <iomanip>
#include <locale>
#include <sstream>

namespace circles {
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
