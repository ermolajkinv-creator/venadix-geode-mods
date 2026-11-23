#pragma once
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <zlib.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace room {
using Bytes = std::vector<uint8_t>;
constexpr size_t maxBytes = 16 * 1024 * 1024, maxObjects = 80000, maxObjectBytes = 1024 * 1024;
constexpr std::string_view alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
constexpr size_t maxBuilders = 8, shortCodeSize = 10;
inline bool legacyGroupCode(std::string_view code) {
    return code.size() == 21 && code.front() == 'G';
}
inline bool groupRoom(std::string_view code) {
    return code.size() == shortCodeSize || legacyGroupCode(code);
}
inline std::string cleanCode(std::string_view s) {
    std::string out;
    for (char c : s) {
        if(c=='-' || c==' ' || c=='\t' || c=='\r' || c=='\n') continue;
        if(c>='a' && c<='z') c=char(c-'a'+'A');
        if(alphabet.find(c)==alphabet.npos) return {};
        out+=c;
    }
    return out.size()==20 || groupRoom(out) ? out : std::string{};
}
inline std::string newCode() {
    std::array<uint8_t,shortCodeSize> raw;
    if(RAND_bytes(raw.data(),raw.size())!=1) return {};
    static_assert(256 % alphabet.size() == 0);
    std::string s;
    for(auto x:raw) s+=alphabet[x % alphabet.size()];
    return s;
}
inline std::string pretty(std::string const& s) {
    std::string out;
    size_t start = legacyGroupCode(s) ? 1 : 0;
    size_t width = s.size() == shortCodeSize ? 5 : 4;
    if(start) out="G-";
    for(size_t i=start; i<s.size(); ++i) {
        if(i>start && (i-start)%width==0) out+='-';
        out+=s[i];
    }
    return out;
}
// Expand a short invitation once at join time, before deriving any public relay paths.
// Long invitations keep the exact key material used by previous releases.
inline std::string sessionSecret(std::string const& code) {
    if(code.size() != shortCodeSize) return code;
    constexpr unsigned char salt[] = "venadix-rooms-short-v1";
    std::array<unsigned char,32> key;
    if(EVP_PBE_scrypt(code.data(),code.size(),salt,sizeof(salt)-1,
                      16384,8,1,32*1024*1024,key.data(),key.size()) != 1) return {};
    return {reinterpret_cast<char const*>(key.data()),key.size()};
}
using Hash = std::array<uint8_t,32>;
inline Hash derive(std::string const& code, std::string const& purpose) {
    std::string material = "venadix-rooms-v1/"+purpose+"/"+code;
    Hash h; SHA256(reinterpret_cast<uint8_t const*>(material.data()),material.size(),h.data());return h;
}
inline std::string route(std::string const& code, bool fromHost) {
    constexpr char hex[]="0123456789abcdef";
    std::string path="/venadix-v1-";
    for(auto c:derive(code,fromHost?"host-route":"guest-route")){path+=hex[c>>4];path+=hex[c&15];}
    return path;
}
struct Key {uint64_t owner, serial; auto operator<=>(Key const&) const = default;};
struct Change {
    Key key;
    uint64_t clock, writer;
    std::string object; // An empty value is a deletion.
    bool supersedes(Change const& b) const {
        return std::tie(clock,writer)>std::tie(b.clock,b.writer);
    }
};
// Editor-world coordinates. This overlay never becomes part of the shared document.
struct Presence {
    bool pointing=false, selected=false;
    float x=0, y=0, left=0, bottom=0, right=0, top=0;
    bool operator==(Presence const&) const = default;
    bool valid() const {
        for(float n:{x,y,left,bottom,right,top})
            if(!std::isfinite(n) || std::abs(n)>1.e8f)return false;
        return !selected || (right>=left && top>=bottom);
    }
};
// Art IDs use their own keys; palette keys match Geometry Dash's editable channel IDs.
enum Art : uint16_t { Background=2000, Ground, Middleground, GroundLine };
inline bool paletteKey(unsigned k) {
    return (k>=1 && k<=1004) || k==1009 || k==1013 || k==1014;
}
inline constexpr uint64_t styleCapability=0x56535431;
struct Setting {
    uint16_t key;
    uint64_t clock, writer;
    Bytes value;
};
struct Packet {
    uint64_t author=0, revision=0, ackFor=0, ack=0;
    bool full=false;
    std::vector<Change> changes;
    std::optional<Presence> presence;
    std::map<uint64_t,Presence> members;
    bool hasStyle=false;
    std::vector<Setting> style;
};
struct Stored {Change value; uint64_t revision;};
struct Document {
    uint64_t author=0, serial=0, clock=0, revision=1;
    std::map<Key,Stored> entries;
    std::map<uint16_t,std::pair<Setting,uint64_t>> style;
    void editSetting(uint16_t key,Bytes value) {
        style[key]={{key,++clock,author,std::move(value)},++revision};
    }
    bool acceptSetting(Setting const& s,bool forward) {
        clock=std::max(clock,s.clock);
        auto it=style.find(s.key);
        if(it!=style.end() && std::tie(s.clock,s.writer)<=std::tie(it->second.first.clock,it->second.first.writer))return false;
        style[s.key]={s,forward?++revision:0};
        return true;
    }
    Key nextKey(){return {author,++serial};}
    void edit(Key key,std::string value) {
        entries.insert_or_assign(key,Stored{{key,++clock,author,std::move(value)},++revision});
    }
    bool newer(Change const& c) const {
        auto it=entries.find(c.key);return it==entries.end() || c.supersedes(it->second.value);
    }
    void accept(Change const& c, bool forward=false) {
        clock=std::max(clock,c.clock);
        if(newer(c)) entries.insert_or_assign(c.key,Stored{c,forward?++revision:0});
    }
    Packet packet(uint64_t peer,uint64_t received,uint64_t ack,bool initialized,bool withStyle=false) const {
        Packet p{author,initialized?revision:0,peer,received,initialized && !ack,{}};
        if(initialized && (p.full || ack<revision))for(auto const& [id,v]:entries)
            if(p.full || v.revision>ack)p.changes.push_back(v.value);
        p.hasStyle=withStyle;
        if(initialized && withStyle)for(auto const& [key,s]:style)
            if(p.full || s.second>ack)p.style.push_back(s.first);
        return p;
    }
};
inline void put(Bytes& b,uint64_t n,unsigned bytes) {
    for(unsigned i=0;i<bytes;++i){b.push_back(static_cast<uint8_t>(n));n>>=8;}
}
struct Reader {
    Bytes const& bytes;size_t pos=0;
    uint64_t take(unsigned count) {
        uint64_t n=0;for(unsigned i=0;i<count;++i)n|=uint64_t(bytes[pos++])<<(8*i);return n;
    }
    bool has(size_t n)const{return n<=bytes.size()-pos;}
};
inline bool validSetting(uint16_t key,Bytes const& value) {
    if(key>=Background && key<=GroundLine)return value.size()==1;
    if(!paletteKey(key))return false;
    if(value.empty())return true; // channel reset
    // RGB, player colour + 1, flags, copied channel, opacity, copy HSV.
    if(value.size()!=23 || value[3]>3 || value[4]>31)return false;
    Reader r{value,5};
    if(r.take(2)>1101)return false;
    float opacity=std::bit_cast<float>(uint32_t(r.take(4)));
    if(!std::isfinite(opacity) || opacity<0 || opacity>1)return false;
    for(int i=0;i<3;++i)if(!std::isfinite(std::bit_cast<float>(uint32_t(r.take(4)))))return false;
    return true;
}
inline bool validObject(std::string_view s) {
    if(s.empty()) return true;
    if(s.size()>maxObjectBytes || s.find_first_of(";\r\n")!=s.npos || s.find('\0')!=s.npos)return false;
    bool found=false;
    for(size_t i=0;i<s.size();) {
        size_t comma=s.find(',',i);
        if(comma==s.npos || comma==i)return false;
        auto k=s.substr(i,comma-i);
        if(!std::all_of(k.begin(),k.end(),[](char c){return c>='0'&&c<='9';}))return false;
        i=comma+1;auto end=s.find(',',i);
        auto val=s.substr(i,end==s.npos?s.size()-i:end-i);
        if(k=="1"){
            if(found || val.empty() || val.size()>6 || !std::all_of(val.begin(),val.end(),[](char c){return c>='0'&&c<='9';}) || val=="0")return false;
            found=true;
        }
        if(end==s.npos)break;
        i=end+1;
    }
    return found;
}
inline Bytes encode(Packet const& p) {
    if(p.changes.size()>maxObjects)return {};
    if(p.members.size()>maxBuilders)return {};
    Bytes b{static_cast<uint8_t>(p.hasStyle?3:(p.members.empty()?1:2)),static_cast<uint8_t>(p.full)};
    for(uint64_t n:{p.author,p.revision,p.ackFor,p.ack})put(b,n,8);
    put(b,p.changes.size(),4);
    for(auto const& c:p.changes) {
        if(c.object.size()>maxObjectBytes || b.size()+36+c.object.size()>maxBytes)return {};
        for(auto n:{c.key.owner,c.key.serial,c.clock,c.writer})put(b,n,8);
        put(b,c.object.size(),4);b.insert(b.end(),c.object.begin(),c.object.end());
    }
    if(p.hasStyle || !p.members.empty()){
        if(b.size()+1+p.members.size()*33>maxBytes)return {};
        put(b,p.members.size(),1);
        for(auto const& [id,v]:p.members){
            if(!id || !v.valid())return {};
            put(b,id,8);put(b,v.pointing|(v.selected<<1),1);
            for(float f:{v.x,v.y,v.left,v.bottom,v.right,v.top})put(b,std::bit_cast<uint32_t>(f),4);
        }
    }
    if(p.hasStyle){
        if(p.style.size()>1012)return {};
        put(b,p.style.size(),2);
        for(auto const& s:p.style){
            if(!validSetting(s.key,s.value))return {};
            put(b,s.key,2);put(b,s.clock,8);put(b,s.writer,8);put(b,s.value.size(),1);
            b.insert(b.end(),s.value.begin(),s.value.end());
        }
        if(b.size()>maxBytes)return {};
    }
    return b;
}
inline std::optional<Packet> decode(Bytes const& b) {
    if(b.size()<38 || b.size()>maxBytes || (b[0]<1 || b[0]>3) || b[1]>1)return {};
    Reader r{b,2};Packet p;
    p.full=b[1];p.author=r.take(8);p.revision=r.take(8);p.ackFor=r.take(8);p.ack=r.take(8);
    auto count=r.take(4);
    if(!p.author || count>maxObjects || count>(b.size()-38)/36 || (!p.revision && (p.full||count)))return {};
    for(unsigned i=0;i<count;++i){
        if(!r.has(36))return {};
        Change c{{r.take(8),r.take(8)},r.take(8),r.take(8),{}};
        auto len=r.take(4);
        if(!c.key.owner||!c.key.serial||!c.writer||!c.clock||c.clock>=(uint64_t(1)<<62)||len>maxObjectBytes||!r.has(len))return {};
        c.object.assign(reinterpret_cast<char const*>(b.data()+r.pos),len);r.pos+=len;
        if(!validObject(c.object))return {};
        p.changes.push_back(std::move(c));
    }
    if(b[0]>=2){
        if(!r.has(1))return {};
        size_t members=r.take(1);
        if((!members && b[0]==2) || members>maxBuilders || !r.has(members*33))return {};
        for(size_t i=0;i<members;++i){
            uint64_t id=r.take(8);auto flags=r.take(1);
            Presence v;v.pointing=flags&1;v.selected=flags&2;
            for(float* f:{&v.x,&v.y,&v.left,&v.bottom,&v.right,&v.top})
                *f=std::bit_cast<float>(static_cast<uint32_t>(r.take(4)));
            if(!id || flags>3 || !v.valid() || !p.members.emplace(id,v).second)return {};
        }
    }
    if(b[0]==3){
        p.hasStyle=true;
        if(!r.has(2))return {};
        auto count=r.take(2);
        if(count>1012 || (!p.revision && count) || !r.has(count*19))return {};
        std::array<bool,GroundLine+1> seen{};
        for(size_t i=0;i<count;++i){
            if(!r.has(19))return {};
            Setting s{uint16_t(r.take(2)),r.take(8),r.take(8),{}};
            auto len=r.take(1);
            if(!s.clock || s.clock>=(uint64_t(1)<<62) || !s.writer || s.key>=seen.size() || seen[s.key] || !r.has(len))return {};
            seen[s.key]=true;
            s.value.assign(b.begin()+r.pos,b.begin()+r.pos+len);r.pos+=len;
            if(!validSetting(s.key,s.value))return {};
            p.style.push_back(std::move(s));
        }
    }
    if(r.pos!=b.size())return {};
    return p;
}

// A fresh 96-bit nonce for every message, separate keys for the two directions.
// Authenticate first, then decompress into a bounded buffer.
inline Bytes seal(Packet const& p, Hash const& key) {
    auto plain=encode(p);if(plain.empty())return {};
    uLongf n=compressBound(plain.size());
    Bytes compressed;put(compressed,plain.size(),4);compressed.resize(4+n);
    if(compress2(compressed.data()+4,&n,plain.data(),plain.size(),Z_BEST_SPEED)!=Z_OK)return {};
    compressed.resize(4+n);
    // Legacy clients inflate the document and ignore any bytes following the
    // zlib stream. Both the document and this optional trailer are authenticated.
    if(p.presence){
        auto const& v=*p.presence;
        if(!v.valid())return {};
        compressed.push_back(1);
        compressed.push_back(uint8_t(v.pointing | (v.selected<<1)));
        for(float f:{v.x,v.y,v.left,v.bottom,v.right,v.top})put(compressed,std::bit_cast<uint32_t>(f),4);
    }
    Bytes wire(12+compressed.size()+16);if(RAND_bytes(wire.data(),12)!=1)return {};
    std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> ctx(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
    int used=0,tail=0;
    if(!ctx || EVP_EncryptInit_ex(ctx.get(),EVP_aes_256_gcm(),nullptr,key.data(),wire.data())!=1 ||
       EVP_EncryptUpdate(ctx.get(),wire.data()+12,&used,compressed.data(),compressed.size())!=1 ||
       EVP_EncryptFinal_ex(ctx.get(),wire.data()+12+used,&tail)!=1 ||
       EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_GCM_GET_TAG,16,wire.data()+12+compressed.size())!=1)return {};
    return wire;
}
inline std::optional<Packet> open(Bytes const& wire,Hash const& key) {
    if(wire.size()<33 || wire.size()>compressBound(maxBytes)+32+26)return {};
    size_t n=wire.size()-28;Bytes packed(n+16);
    std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> ctx(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
    int used=0,tail=0;
    if(!ctx || EVP_DecryptInit_ex(ctx.get(),EVP_aes_256_gcm(),nullptr,key.data(),wire.data())!=1 ||
       EVP_DecryptUpdate(ctx.get(),packed.data(),&used,wire.data()+12,n)!=1 ||
       EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_GCM_SET_TAG,16,const_cast<uint8_t*>(wire.data()+12+n))!=1 ||
       EVP_DecryptFinal_ex(ctx.get(),packed.data()+used,&tail)!=1)return {};
    Reader r{packed};uLongf size=r.take(4);
    if(size<38 || size>maxBytes)return {};
    Bytes out(size);uLongf actual=size;
    uLong consumed=static_cast<uLong>(n-4);
    if(uncompress2(out.data(),&actual,packed.data()+4,&consumed)!=Z_OK || actual!=size)return {};
    auto packet=decode(out);
    if(!packet || consumed==n-4)return packet;
    if(n-4-consumed!=26)return {};
    r.pos=4+consumed;
    if(r.take(1)!=1)return {};
    auto flags=r.take(1);
    if(flags>3)return {};
    Presence v;v.pointing=flags&1;v.selected=flags&2;
    for(float* f:{&v.x,&v.y,&v.left,&v.bottom,&v.right,&v.top})
        *f=std::bit_cast<float>(static_cast<uint32_t>(r.take(4)));
    if(!v.valid())return {};
    packet->presence=v;
    return packet;
}
}
