#include "../src/room.hpp"
#include <cassert>

using namespace room;

int main() {
    auto code=newCode();
    assert(groupRoom(code) && cleanCode(pretty(code))==code);
    auto old=code.substr(1);
    assert(!groupRoom(old) && cleanCode(pretty(old))==old);
    assert(cleanCode("D"+old).empty() && cleanCode(code+"A").empty());
    assert(route(code+"/2",true)!=route(code+"/3",true));
    assert(route(code+"/2",true)!=route(code+"/2",false));

    Document host, a, b;
    host.author=1; a.author=2; b.author=3;
    auto block=host.nextKey();
    host.edit(block,"1,1,2,15");
    auto initial=host.packet(a.author,0,0,true);
    auto base=initial.revision;
    for(auto const& c:initial.changes){ a.accept(c); b.accept(c); }
    auto added=a.nextKey();
    a.edit(added,"1,2,2,30");
    auto guest=a.packet(1,base,1,true);
    for(auto const& c:guest.changes)host.accept(c,true);
    auto merged=host.revision;
    assert(merged>base);
    for(auto const& c:guest.changes)host.accept(c,true);
    assert(host.revision==merged); // resend after a lost acknowledgement
    auto outgoing=host.packet(b.author,0,base,true);
    assert(outgoing.changes.size()==1 && outgoing.changes[0].writer==a.author);
    b.accept(outgoing.changes[0]);
    assert(host.packet(a.author,guest.revision,merged,true).changes.empty());
    b.edit(block,"");
    for(auto const& c:b.packet(1,merged,1,true).changes)host.accept(c,true);
    auto late=host.packet(8,0,0,true);
    assert(late.full && late.changes.size()==2 && host.entries.at(block).value.object.empty());
    for(size_t id=1;id<=maxBuilders;++id){
        Presence presence;
        presence.pointing=true;presence.x=float(id)*30;
        late.members.emplace(id,presence);
    }
    auto key=derive(code,"test");
    auto wire=seal(late,key);
    auto decoded=open(wire,key);
    assert(decoded && decoded->members==late.members && decoded->changes.size()==2);
    wire.back()^=1;
    assert(!open(wire,key));
    late.members.emplace(9,Presence{});
    assert(encode(late).empty());
    auto legacy=host.packet(2,1,0,true);
    legacy.presence=Presence{};
    assert(encode(legacy)[0]==1 && open(seal(legacy,key),key)->presence==legacy.presence);

    auto bad=encode(outgoing);bad[0]=2;
    assert(!decode(bad)); // missing roster
    outgoing.members.emplace(2,Presence{});
    bad=encode(outgoing);bad.pop_back();
    assert(!decode(bad));
}
