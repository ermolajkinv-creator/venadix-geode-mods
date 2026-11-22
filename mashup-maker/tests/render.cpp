#include "../src/mix.hpp"
#include "../src/timeline.hpp"
#include <iostream>

int main(int argc,char** argv) {
    if (argc != 9 && argc != 10) return 2;
    int duration=std::stoi(argv[8]);
    auto times=mashup::fileTimes(argc==10 ? std::stoi(argv[9]) : 0,std::stoi(argv[6]),std::stoi(argv[7]));
    if (!times) return 2;
    mashup::Mix m{argv[1],argv[2],std::stof(argv[4]),std::stof(argv[5]),times->trackB};
    std::atomic_bool cancel=false;
    auto error=mashup::render(m,argv[3],duration ? times->preview : 0,duration,cancel);
    if (!error.empty()) std::cerr<<error<<'\n';
    return !error.empty();
}
