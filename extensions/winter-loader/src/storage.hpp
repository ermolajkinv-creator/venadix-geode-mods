#pragma once
#include "manifest.hpp"
#include "../../../venadix-installer/src/store.hpp"
#include "../../../winter-mod-transfer/src/transfer.hpp"

namespace wmod {
namespace fs=std::filesystem;
struct Entry {Pack pack; std::string raw;};
inline std::expected<Entry,std::string> readPack(fs::path const& path) {
    std::error_code ec;
    if(fs::file_size(path,ec)>65536 || ec)return std::unexpected("Cannot read WMOD file or file exceeds 64 KiB.");
    transfer::Reader zip;
    if(auto r=zip.open(path);!r)return std::unexpected(r.error());
    if(zip.count()!=1 || zip.find("manifest.json")!=0)return std::unexpected("WMOD v1 expects one manifest.json.");
    auto raw=zip.read(0,32768);if(!raw)return std::unexpected(raw.error());
    auto pack=parse(*raw);if(!pack)return std::unexpected(pack.error());
    return Entry{std::move(*pack),std::move(*raw)};
}
inline fs::path library(){return fs::path(geode::Mod::get()->getSaveDir().native())/"packs";}
inline std::expected<std::vector<Entry>,std::string> catalogue(){
    std::map<std::string,Entry> entries;
    std::error_code ec;auto local=library();fs::create_directories(local,ec);
    if(ec)return std::unexpected(ec.message());
    for(auto const& dir:{fs::path(geode::Mod::get()->getResourcesDir().native()),local}){
        fs::directory_iterator it(dir,ec),end;
        for(;!ec && it!=end;it.increment(ec)){
            if(it->path().extension()!=".wmod")continue;
            auto e=readPack(it->path());if(!e){geode::log::warn("Invalid WMOD: {}",e.error());continue;}
            auto key=e->pack.id;auto old=entries.find(key);
            if(old==entries.end() || old->second.pack.revision<e->pack.revision)entries.insert_or_assign(key,std::move(*e));
        }
        if(ec)return std::unexpected(ec.message());
    }
    std::vector<Entry> list;
    for(auto& [key,entry]:entries)list.push_back(std::move(entry));
    std::sort(list.begin(),list.end(),[](auto const& a,auto const& b){return a.pack.name<b.pack.name;});
    return list;
}
inline std::expected<Entry,std::string> importPack(fs::path const& file,std::vector<Entry> const& entries) {
    transfer::WorkDir work;auto root=library();
    if(auto r=work.create(root);!r)return std::unexpected(r.error());
    std::error_code ec;
    if(fs::file_size(file,ec)>65536 || ec)return std::unexpected("File exceeds the WMOD limit or cannot be read.");
    auto staged=work.path/"pack";fs::copy_file(file,staged,ec);if(ec)return std::unexpected(ec.message());
    auto e=readPack(staged);if(!e)return e;
    for(auto const& old:entries)if(old.pack.id==e->pack.id){
        if(old.pack.kind!=e->pack.kind)return std::unexpected("An update must keep its package type.");
        if(old.pack.revision>=e->pack.revision)return std::unexpected("This version or a newer one is already in your catalogue.");
    }
    if(auto err=venadix::publishNew(staged,root/(e->pack.id+"-"+e->pack.version+".wmod"));err)return std::unexpected(err.message());
    return e;
}
// Validate and publish exactly the staged bytes. Geode handles native loading at restart.
inline std::string importNative(transfer::Device device,fs::path const& file) {
    std::error_code ec;
    if(fs::file_size(file,ec)>transfer::maxPackage || ec)return "Cannot read this package or it is too large.";
    transfer::Plan plan;plan.work=std::make_shared<transfer::WorkDir>();
    if(auto r=plan.work->create(device.directory);!r)return r.error();
    transfer::Candidate row;row.staged=plan.work->path/"native.partial";
    fs::copy_file(file,row.staged,ec);if(ec)return ec.message();
    {
        transfer::Reader zip;if(auto r=zip.open(row.staged);!r)return r.error();
        auto m=transfer::metadata(zip);if(!m)return m.error();
        if(auto why=transfer::compatible(zip,*m);!why.empty())return why;
        row.id=std::string(m->getID());row.label=row.id;row.meta.emplace(std::move(*m));
    }
    plan.rows.push_back(std::move(row));
    auto& candidate=plan.rows.front();
    auto files=transfer::diskFiles(device);if(!files)return files.error();
    fs::path current;geode::VersionInfo installed;
    for(auto const& path:*files){
        auto old=transfer::fileMetadata(path);
        if(!old||old->getID()!=candidate.id)continue;
        if(!current.empty())return "Multiple copies installed. Resolve them in Geode first.";
        current=path;installed=old->getVersion();
    }
    if(!current.empty()){
        if(current.parent_path()!=device.directory)return "Manage this external package from Geode.";
        if(installed>=candidate.meta->getVersion())return "This version or a newer one is already installed.";
        if(auto r=transfer::refreshInstalled(device);!r)return r.error();
        transfer::checkDependencies(plan,device);if(!candidate.ready())return candidate.reason;
        auto digest=venadix::digest(candidate.staged);
        if(digest.empty())return "Could not verify the staged package.";
        auto why=venadix::installVerified(candidate.staged,current,digest,false,[&](auto const&){
            auto old=transfer::fileMetadata(current);
            return old && old->getID()==candidate.id && old->getVersion()==installed?std::string{}:std::string("Installed package changed. Retry.");
        });
        return why.empty()?"Updated. Restart Geometry Dash to load the new version.":why;
    }
    auto result=transfer::install(std::move(device),plan);
    if(!result.state.empty())return "Installed. Restart Geometry Dash to load the mod.";
    return plan.rows.front().reason.empty()?result.msg.text:plan.rows.front().reason;
}
}

