#include "../src/mix.hpp"
#include <iostream>

int main(int argc,char** argv) {
    if (argc != 9) return 2;
    mashup::Mix m{argv[1],argv[2],std::stof(argv[4]),std::stof(argv[5]),std::stoll(argv[6])};
    std::atomic_bool cancel=false;
    auto error=mashup::render(m,argv[3],std::stoll(argv[7]),std::stoi(argv[8]),cancel);
    if (!error.empty()) std::cerr<<error<<'\n';
    return !error.empty();
}
