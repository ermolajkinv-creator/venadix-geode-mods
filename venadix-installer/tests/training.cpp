#include "../src/training.hpp"
#include <cassert>
#include <iostream>

using namespace training;

void safeAttempts() {
    Attempt a;
    a.note(0,true);
    assert(!a.protectedRun);
    a.note(noclip,true);
    a.note(speed,false);
    a.note(0,false);
    assert(a.protectedRun && reasons(a.used)=="Noclip + Speedhack");
    a.restart(true);
    assert(a.protectedRun);
    a.restart(false);
    assert(!a.protectedRun && !a.used);
    a.note(replay|startPos,false);
    assert(!a.protectedRun);
    a.note(0,true);
    assert(a.protectedRun);
    a.restart(false);
    a.note(route,true);
    assert(a.protectedRun);
}

void recordings() {
    Recording manual{40,{{2,1,true,true},{2,3,true,false},{15,1,false,true},{40,3,false,false}}};
    auto loaded=decode(encode(manual));
    assert(loaded && loaded->events==manual.events && loaded->duration==40);
    size_t cursor=0;
    Tape sent;
    for (auto frame:{0,2,2,10,20,40}) advance(loaded->events,cursor,frame,[&](Input e){sent.push_back(e);});
    assert(sent==manual.events);
    assert(decode(encode({300,{}})));
    for (auto invalid:{"V2 4 0","V1 4 500001","V1 8 1\n9 1 1 1","V1 100 2\n51 1 1 1\n50 1 0 1","V1 1 0 junk"})
        assert(!decode(invalid));
}

void mobileStartsAndSlots() {
    for (size_t last:{0,1,2,19}) {
        for (size_t current=0;current<=last;++current) {
            auto next=cycleIndex(current,last,1);
            assert(next<=last && cycleIndex(next,last,-1)==current);
        }
    }
    assert(startPercent(0,400,false)==0 && startPercent(125,500,false)==25);
    assert(startPercent(800,500,false)==100 && !startPercent(20,0,false));
    assert(!startPercent(30,200,true));

    namespace fs=std::filesystem;
    auto dir=fs::temp_directory_path()/("venadix-replays-"+std::to_string(std::random_device{}()));
    if (!fs::create_directory(dir)) throw std::runtime_error("Temporary replay directory is in use");
    auto path=[&](bool route,unsigned slot){return dir/("level-1-"+tapeSuffix(route,slot));};
    auto old=dir/"level-1-manual.vnr";
    std::ofstream(old)<<"V1 58 2\n4 1 1 1\n57 1 0 1\n";
    assert(path(false,0)==old);
    auto info=inspectTake(old);
    assert(info.exists && info.info && info.info->duration==58 && info.info->count==2);
    assert(!inspectTake(path(false,1)).exists);
    std::ofstream(path(false,1))<<encode({90,{}});
    std::ofstream(path(false,2))<<"V1 -2 0\n";
    std::ofstream(path(true,0))<<encode({100,{}});
    assert(inspectTake(path(false,1)).info->duration==90);
    auto bad=inspectTake(path(false,2));
    assert(bad.exists && !bad.info);
    assert(inspectTake(path(true,2)).info->duration==100);
    assert(inspectTake(old).info->duration==58);
    fs::remove_all(dir);
}

// Small side-scrolling course. The runner must time two separate jumps and
// land between them. Search sees only inputs, death, and the distance reached.
struct Runner {
    int air=0, jumps=0;
    bool down=false;
    void input(Input e) {
        if (!e.p1 || e.button!=1) return;
        if (e.down && !down && !air) { air=25; ++jumps; }
        down=e.down;
    }
    bool alive(unsigned t) {
        bool obstacle=t==80 || t==175;
        bool cleared=!obstacle || (air>=3 && air<=22);
        if (air) --air;
        return cleared;
    }
};
void solvesAndReplays() {
    RouteSearch search(24);
    for (int attempt=0;attempt<1000;++attempt) {
        search.begin(false);
        Runner a;
        unsigned t=0;
        for (;t<200;++t) {
            search.step(t,[&](Input e){a.input(e);});
            if (!a.alive(t)) break;
        }
        search.finish(t,t);
        if (t<200) continue;
        assert(attempt>0 && a.jumps>=2);
        auto saved=decode(encode({t,search.current}));
        assert(saved);
        Runner b;
        size_t cursor=0;
        for (unsigned frame=0;frame<200;++frame) {
            advance(saved->events,cursor,frame,[&](Input e){b.input(e);});
            assert(b.alive(frame));
        }
        assert(a.jumps==b.jumps);
        std::cout<<"Route found and replayed on attempt "<<attempt+1<<"\n";
        return;
    }
    assert(false && "route search did not improve");
}
int main() {
    safeAttempts(); recordings(); mobileStartsAndSlots(); solvesAndReplays();
    RouteSearch platformer;
    platformer.begin(true);
    platformer.step(0,[](Input e){assert(e.button==3 && e.down);});
    platformer.finish(-800,12);
    assert(platformer.bestScore==-800);
}
