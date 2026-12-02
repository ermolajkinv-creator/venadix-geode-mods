#include "../src/mix.hpp"
#include "../src/timeline.hpp"
#include <iostream>

int main(int argc,char** argv) {
    if (argc==4 && std::string_view(argv[1])=="match") {
        mashup::Balance result;
        std::atomic_bool cancel=false;
        if (!mashup::match(argv[2],argv[3],result,cancel).empty()) return 1;
        std::cout<<result.gainA<<' '<<result.gainB<<' '<<result.pitchB<<' '<<result.tonalMatch;
        return 0;
    }
    if (argc < 9 || argc > 11) return 2;
    int duration=std::stoi(argv[8]);
    auto times=mashup::fileTimes(argc>=10 ? std::stoi(argv[9]) : 0,std::stoi(argv[6]),std::stoi(argv[7]));
    if (!times) return 2;
    mashup::Mix m{argv[1],argv[2],std::stof(argv[4]),std::stof(argv[5]),times->trackB, argc==11 ? std::stoi(argv[10]) : 0};
    std::atomic_bool cancel=false;
    auto error=mashup::render(m,argv[3],duration ? times->preview : 0,duration,cancel);
    if (!error.empty()) std::cerr<<error<<'\n';
    return !error.empty();
}
