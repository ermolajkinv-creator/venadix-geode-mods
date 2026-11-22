#include "../src/training.hpp"
#include "../src/hub-model.hpp"
#include "../src/hud.hpp"
#include "../src/control-values.hpp"
#include <cassert>
#include <iostream>
#include <set>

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
    for (auto assist : {hitboxView,mirror,visiblePlayer,gravityGuide,autoClick,manual}) {
        a.restart(false);
        a.note(assist,true);
        a.note(0,false);
        assert(a.used==assist && a.protectedRun && !reasons(assist).empty());
    }
}

void levelList() {
    using namespace leveltools;
    std::set<std::string_view> keys,titles;
    for (int i=0;i<total;++i) {
        auto const& entry=entries[i];
        assert(entry.title && entry.key && *entry.title && *entry.key);
        assert(keys.insert(entry.key).second && titles.insert(entry.title).second);
        auto tool=static_cast<Tool>(i);
        auto other=exclusive(tool);
        assert(other==total || (other!=tool && exclusive(other)==tool));
    }
    std::array<bool,total> favourites{};
    auto all=hub::tools(hub::Page::Search,hub::Config::Menu,"",favourites);
    auto first=hub::tools(hub::Page::Level,hub::Config::Menu,"",favourites);
    assert(all.size()==total && first.size()==26 && first.back()==noclipHits);
    for (int count : {0,1,2,13,26,int(total)}) {
        float height=std::max(162.f,27.f*((count+1)/2));
        for (int i=0;i<count;++i)
            assert(hub::hit(float((i%2)*170+14),height-(i/2+.5f)*27,height,count)==i);
        assert(hub::hit(-1,1,height,count)==-1 && hub::hit(341,1,height,count)==-1);
        assert(hub::hit(2,0,height,count)==-1 && hub::hit(2,height+1,height,count)==-1);
        if (count%2) assert(hub::hit(171,height-(count/2+.5f)*27,height,count)==-1);
    }
    for (int i=0;i<7;++i) {
        assert(hub::hit(158,195-(i+.5f)*27,195,7,1)==i);
        assert(hub::hit(172,195-(i+.5f)*27,195,7,1)==-1);
    }
    for (auto [w,h]:{std::pair{355.f,320.f},{320.f,355.f},{568.f,320.f},{480.f,270.f},{734.f,320.f}}) {
        auto s=hub::panelFit(w,h);
        assert(s>0 && s<=1);
        float left=(w-s*hub::panelWidth)/2,top=(h-s*hub::panelHeight)/2;
        assert(left>=3.99f && top>=5.99f && (left>=33.99f || top>=33.99f));
        for (int col=0;col<2;++col) {
            float cell=17+109+170*col;
            assert(cell>118 && cell+170<hub::panelWidth-10);
        }
    }
    auto search=[&](std::string_view q) {return hub::tools(hub::Page::Search,hub::Config::Menu,q,favourites);};
    assert(search("rEspAWn").size()>=1);
    assert(search("СвОя НаДпИсЬ")==std::vector{customLabel});
    assert(search("unknown feature").empty());
    assert(hub::tools(hub::Page::Favourites,hub::Config::Menu,"",favourites).empty());
    favourites[glow]=true; favourites[drag]=true;
    assert((hub::tools(hub::Page::Favourites,hub::Config::Menu,"",favourites)==std::vector{glow,drag}));
    std::set<Tool> listed;
    for (auto page : {hub::Page::Level,hub::Page::Universal,hub::Page::Creator,hub::Page::Cosmetic,hub::Page::Speedhack,hub::Page::Icons,hub::Page::Labels,hub::Page::Config})
        for (auto cfg : {hub::Config::Menu,hub::Config::Button}) {
            auto subset=hub::tools(page,cfg,"",favourites);
            assert(std::set<Tool>(subset.begin(),subset.end()).size()==subset.size());
            listed.insert(subset.begin(),subset.end());
        }
    assert(listed.size()==total);
    using controls::Screen;
    for (auto screen : {Screen::Menu,Screen::Editor,Screen::Game,Screen::Pause,Screen::Finish}) {
        assert(controls::showLauncher(screen,false,true,true,true));
        assert(!controls::showLauncher(screen,true,true,true,true));
    }
    assert(controls::showLauncher(Screen::Pause,false,false,false,false));
    assert(!controls::showLauncher(Screen::Game,false,true,false,true));
    assert(!controls::mayHidePause(true,true,true,true) && !controls::mayHidePause(true,false,false,true));
    assert(!controls::mayHidePause(true,false,true,false) && controls::mayHidePause(true,false,true,true));
    assert(controls::parseSpeed("0.10")==.1f && controls::parseSpeed(",75")==.75f);
    assert(controls::parseSpeed("3")==3.f && !controls::parseSpeed("3.01"));
    assert(!controls::parseSpeed("") && !controls::parseSpeed("nan") && !controls::parseSpeed("1..2"));
    assert(!controls::parseSpeed("0.00") && !controls::parseSpeed("0.123"));
    assert(controls::previousSpeed(4)==1.f && controls::previousSpeed(2)==.75f);
    assert(controls::previousSpeed(-200)==.25f && controls::previousSpeed(50)==3.f);
    for (int i=0;i<total;++i) assert(hub::ru[i] && *hub::ru[i]);
    assert(exclusive(instantRestart)==respawn && exclusive(precise)==classic);
    assert(exclusive(hidePlayer)==showPlayer && exclusive(noMirror)==instantMirror);
    assert(std::is_sorted(delays.begin(),delays.end()) && delays.front()>0);
    assert(std::is_sorted(clickRates.begin(),clickRates.end()) && clickRates.front()>0);
}

void hudProfiles() {
    hud::Profile p;
    std::reverse(p.order.begin(),p.order.end());
    p.on[leveltools::fps]=p.on[leveltools::clock]=true;
    p.corner=3; p.text="Попытка 123";
    auto data=hud::encode(p);
    auto loaded=hud::decode(data);
    assert(loaded && loaded->text==p.text && loaded->order==p.order && loaded->on==p.on && loaded->corner==3);
    assert(!hud::decode(data+"extra") && !hud::decode(data.substr(0,data.size()-5)));
    auto duplicate=p; duplicate.order[0]=duplicate.order[1];
    assert(!hud::decode(hud::encode(duplicate)));
    p.on[leveltools::classic]=p.on[leveltools::precise]=true;
    assert(!hud::decode(hud::encode(p)));
    assert(!hud::decode(std::string(4097,'x')) && !hud::validText("two\nlines"));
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
    safeAttempts(); levelList(); hudProfiles(); recordings(); mobileStartsAndSlots(); solvesAndReplays();
    RouteSearch platformer;
    platformer.begin(true);
    platformer.step(0,[](Input e){assert(e.button==3 && e.down);});
    platformer.finish(-800,12);
    assert(platformer.bestScore==-800);
}
