#include "../src/room.hpp"
#include <cassert>

using namespace room;

int main() {
    auto code=newCode();
    assert(code.size()==10 && groupRoom(code) && cleanCode(pretty(code))==code);
    assert(pretty(code).size()==11 && pretty(code)[5]=='-');
    std::string example="G23ABCD456";
    assert(pretty(example)=="G23AB-CD456" && groupRoom(example));
    assert(cleanCode(" \tg23ab-cd456\r\n")==example && cleanCode("g23abcd456")==example);
    std::string pairCode="GBCDEFGHJKLMNPQRSTUV";
    std::string longGroup="G"+pairCode;
    assert(!groupRoom(pairCode) && pretty(pairCode)=="GBCD-EFGH-JKLM-NPQR-STUV");
    assert(groupRoom(longGroup) && pretty(longGroup)=="G-GBCD-EFGH-JKLM-NPQR-STUV");
    for(auto const& legacy:{pairCode,longGroup}) {
        assert(cleanCode(pretty(legacy))==legacy && sessionSecret(legacy)==legacy);
    }
    for(auto bad:{"", "ABCDE-FGHJ", "ABCDE-FGHJKA", "ABCDE-0GHJK", "ABCDE-FGHIJ", "ABCDE!FGHJK"})
        assert(cleanCode(bad).empty());
    assert(cleanCode("D"+pairCode).empty());
    auto secret=sessionSecret(example);
    assert(secret=="\xdb\xf0\x9b\x94\xa8\x84\xcd\x76\x47\x27\xed\xbc\x51\x99\x2f\xe5"
                   "\xaa\xef\x5f\xc8\xda\xf0\x63\x8d\xd6\x67\xaf\x73\x4e\xd4\x3d\x3c");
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

    host.editSetting(Background,{17});host.editSetting(Ground,{8});
    auto snapshot=host.packet(a.author,0,0,true,true);
    assert(snapshot.style.size()==2 && snapshot.hasStyle && encode(snapshot)[0]==3);
    for(auto const& s:snapshot.style){a.acceptSetting(s,false);b.acceptSetting(s,false);}
    auto checkpoint=host.revision;
    a.editSetting(Background,{24});b.editSetting(Ground,{12});
    assert(host.acceptSetting(a.style.at(Background).first,true));
    assert(host.acceptSetting(b.style.at(Ground).first,true));
    auto styles=host.packet(3,0,checkpoint,true,true);
    styles.members.emplace(1,Presence{});
    auto restored=open(seal(styles,key),key);
    assert(restored && restored->style.size()==2 && restored->members==styles.members);
    for(auto const& s:restored->style){a.acceptSetting(s,false);b.acceptSetting(s,false);}
    assert(a.style.at(Ground).first.value==Bytes{12} && b.style.at(Background).first.value==Bytes{24});
    auto rev=host.revision;
    assert(!host.acceptSetting(a.style.at(Background).first,true) && host.revision==rev);
    assert(host.packet(2,0,rev,true,true).style.empty());
    assert(host.packet(2,0,0,true,false).style.empty()); // v1.3 peer
    Bytes color{100,140,225,0,7};
    put(color,42,2);
    for(float f:{.75f,-30.f,1.f,.8f})put(color,std::bit_cast<uint32_t>(f),4);
    assert(validSetting(1000,color) && validSetting(42,{}) && !validSetting(Background,{}));
    a.editSetting(1000,color);
    a.editSetting(42,{});
    auto rich=a.packet(1,0,0,true,true);
    auto roundtrip=open(seal(rich,key),key);
    assert(roundtrip && roundtrip->style.size()==rich.style.size());
    for(size_t i=0;i<rich.style.size();++i)assert(roundtrip->style[i].value==rich.style[i].value);
    auto truncated=encode(rich);truncated.pop_back();
    assert(!decode(truncated));
    rich.style.push_back(rich.style.front());
    assert(!decode(encode(rich))); // repeated key
    color[4]=0xff;
    assert(!validSetting(1000,color) && !validSetting(1101,{}));
}
