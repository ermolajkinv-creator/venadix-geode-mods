#pragma once
#include "archive.hpp"
#include "../../venadix-installer/src/catalog-files.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/VersionInfo.hpp>
#include <asp/fs/std.hpp>
#include <map>

namespace transfer {
using namespace geode::prelude;
struct Device {
    fs::path directory;
    std::map<std::string, VersionInfo> installed;
    std::set<std::string> disabled;
    std::set<fs::path> otherPackages;
};
inline Device snapshot() {
    Device device{fs::path(dirs::getModsDir().native())};
    auto loader = Loader::get()->getInstalledMod("geode.loader");
    // A package can already be installed on disk without a registered Mod
    // object until the next game launch.
    constexpr std::string_view prefix = "should-load-";
    if (loader) for (auto const& value : loader->getSaveContainerConst()) {
        auto key = value.getKey();
        if (key && key->starts_with(prefix) && !value.asBool().unwrapOr(true))
            device.disabled.insert(key->substr(prefix.size()));
    }
    for (auto mod : Loader::get()->getAllMods()) {
        auto id = std::string(mod->getID());
        device.installed[id] = mod->getVersion();
        if (mod->isInternal()) continue;
        auto path = fs::path(mod->getPackagePath().native());
        if (!path.empty() && path.parent_path() != device.directory) device.otherPackages.insert(path);
    }
    return device;
}
inline bool packagePath(fs::path const& p) {
    auto key = venadix::filenameKey(p);
    return key.ends_with(u8".geode") || key.ends_with(u8".geode.disabled");
}
inline std::vector<fs::path> diskFiles(Device const& device) {
    auto files = device.otherPackages;
    for (auto const& entry : fs::directory_iterator(device.directory))
        if (packagePath(entry.path()) && entry.is_regular_file()) files.insert(entry.path());
    return {files.begin(), files.end()};
}
inline ModMetadata metadata(Reader& nested) {
    if (nested.count() > 32768) throw Error("Too many files in package.");
    auto slot = nested.find("mod.json");
    if (slot < 0) throw Error("Missing mod.json.");
    auto parsed = matjson::parse(nested.read(slot, 2u << 20));
    if (!parsed) throw Error("Invalid mod.json.");
    auto meta = ModMetadata::create(parsed.unwrap());
    if (meta.wasCompletelyUnparseable() || !ModMetadata::validateID(meta.getID())) throw Error("Invalid mod ID.");
    return meta;
}
inline std::string knownID(fs::path const& file) {
    try { Reader r(file); return metadata(r).getID(); }
    catch (std::exception const&) { return {}; }
}
inline void refreshInstalled(Device& device) {
    for (auto const& file : diskFiles(device)) {
        try {
            Reader zip(file);
            auto meta = metadata(zip);
            auto id = std::string(meta.getID());
            device.installed[id] = meta.getVersion();
            if (venadix::filenameKey(file).ends_with(u8".disabled")) device.disabled.insert(id);
        } catch (std::exception const&) { /* Corrupt files still reserve their filename at publish time. */ }
    }
}

struct Message { std::string text; std::string detail; };
inline Message exportTo(Device const& device, fs::path const& dir) {
    try {
        WorkDir work(dir);
        std::vector<Source> mods;
        std::set<std::string> names;
        for (auto const& p : diskFiles(device)) {
            auto id = knownID(p);
            auto stem = id.empty() ? std::string("package") : id;
            auto name = stem + ".geode";
            for (size_t i = 2; !names.insert(name).second; ++i) name = stem + "-" + std::to_string(i) + ".geode";
            mods.push_back({p, name, device.disabled.contains(id) || venadix::filenameKey(p).ends_with(u8".disabled")});
        }
        auto partial = work.path / "export.partial";
        writeBackup(partial, mods);
        {
            Reader zip(partial);
            auto entries = members(zip);
            if (entries.size() != mods.size()) throw Error("Export verification failed.");
            for (auto const& entry : entries)
                if (!mz_zip_validate_file(&zip.zip, entry.index, 0)) throw Error("Export checksum failed.");
        }
        auto stamp = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        auto stem = "Winter-Mods-" + std::to_string(stamp);
        for (unsigned seq = 0;; ++seq) {
            auto filename = stem + (seq ? "-" + std::to_string(seq) : "") + ".zip";
            auto target = dir / filename;
            auto ec = venadix::publishNew(partial, target);
            if (!ec) return {"Exported " + std::to_string(mods.size()) + " mods", asp::fs::Path::fromStdPath(target).string()};
            if (ec != std::errc::file_exists) throw Error("Cannot save ZIP in this folder.");
        }
    } catch (std::exception const& e) { return {"Export failed", e.what()}; }
}

struct Candidate {
    std::string label, id, reason;
    std::optional<ModMetadata> meta;
    fs::path staged;
    bool off = false;
    bool ready() const { return meta.has_value() && reason.empty(); }
};
struct Plan {
    std::shared_ptr<WorkDir> work;
    std::vector<Candidate> rows;
    std::string error;
    size_t readyCount() const { return std::count_if(rows.begin(), rows.end(), [](auto& r){ return r.ready(); }); }
};
inline std::string compatible(Reader& pkg, ModMetadata const& meta) {
    if (meta.checkPlatformSupported().isErr()) return "Different platform";
    if (meta.checkGameVersion().isErr()) return "Different GD version";
    if (meta.checkGeodeVersion().isErr()) return "Different Geode version";
    if (meta.hasErrors()) return "Invalid mod metadata";
    auto binary = std::string(meta.getBinaryName());
    auto bin = pkg.find(binary.c_str());
    if (bin < 0 || !pkg.stat(bin).m_uncomp_size) return "No build for this device";
    std::set<std::string> names;
    uint64_t total = 0;
    for (unsigned i = 0; i < pkg.count(); ++i) {
        auto s = pkg.stat(i);
        auto name = pkg.name(i);
        if (!safeEntry(name) || !names.insert(name).second || s.m_is_encrypted || !s.m_is_supported ||
            ((s.m_external_attr >> 16) & 0170000) == 0120000) return "Invalid package entry";
        if (s.m_uncomp_size > maxPackage || s.m_uncomp_size > (2ull<<30)-total) return "Package too large";
        total += s.m_uncomp_size;
        if (!s.m_is_directory && !mz_zip_validate_file(&pkg.zip, i, 0)) return "Package checksum failed";
    }
    return {};
}
inline void checkDependencies(Plan& plan, Device const& device) {
    // Drop unsatisfied candidates to a fixed point: one missing dependency can
    // disqualify another package on the next pass.
    bool changed;
    do {
        changed = false;
        auto available = device.installed;
        auto disabled = device.disabled;
        for (auto const& row : plan.rows) if (row.ready()) {
            available[row.id] = row.meta->getVersion();
            if (row.off) disabled.insert(row.id);
        }
        for (auto& row : plan.rows) if (row.ready()) {
            for (auto const& dep : row.meta->getDependencies()) {
                if (!dep.isRequired()) continue;
                auto it = available.find(dep.getID());
                bool enabled = row.off || !disabled.contains(dep.getID());
                if (enabled && it != available.end() && dep.getVersion().compare(it->second)) continue;
                row.reason = (enabled ? "Requires " : "Enable ") + dep.getID();
                changed = true;
                break;
            }
        }
    } while (changed);
}
inline std::shared_ptr<Plan> preview(Device device, fs::path const& source) {
    auto plan = std::make_shared<Plan>();
    try {
        Reader zip(source);
        auto entries = members(zip);
        plan->work = std::make_shared<WorkDir>(device.directory);
        refreshInstalled(device);
        for (auto const& entry : entries) {
            Candidate row;
            row.off = entry.off;
            row.label = entry.name;
            row.staged = plan->work->path / (std::to_string(entry.index) + ".partial");
            try {
                zip.extract(entry.index, row.staged);
                Reader pkg(row.staged);
                auto meta = metadata(pkg);
                row.id = meta.getID();
                row.label = row.id + " " + meta.getVersion().toVString();
                if (device.installed.contains(row.id)) row.reason = "Already installed";
                else row.reason = compatible(pkg, meta);
                row.meta.emplace(std::move(meta));
            } catch (std::exception const& e) { row.reason = e.what(); }
            plan->rows.push_back(std::move(row));
        }
        std::map<std::string, unsigned> counts;
        for (auto& row : plan->rows) if (!row.id.empty()) ++counts[row.id];
        for (auto& row : plan->rows) if (row.ready() && counts[row.id] > 1) row.reason = "Duplicate mod ID";
        checkDependencies(*plan, device);
        std::sort(plan->rows.begin(), plan->rows.end(), [](auto& a, auto& b){ return a.label < b.label; });
        for (auto const& row : plan->rows) if (!row.ready()) fs::remove(row.staged);
    } catch (std::exception const& e) {
        plan->error = e.what();
        plan->rows.clear();
        plan->work.reset();
    }
    return plan;
}
struct Installed {
    Message msg;
    std::vector<std::pair<std::string,bool>> state;
};
inline Installed install(Device device, Plan& plan) {
    Installed result;
    size_t added = 0, failed = 0;
    try {
        refreshInstalled(device);
        for (auto& row : plan.rows) if (row.ready() && device.installed.contains(row.id)) {
            row.reason = "Already installed";
        }
        checkDependencies(plan, device);
        // Publish prerequisites first. Recheck after each pass so a disk error
        // cannot leave a dependent installed without its required package.
        while (plan.readyCount()) {
            bool progressed = false;
            for (auto& row : plan.rows) if (row.ready()) {
                auto const& dependencies = row.meta->getDependencies();
                bool waiting = std::any_of(dependencies.begin(), dependencies.end(), [&](auto const& dep) {
                    return dep.isRequired() && !device.installed.contains(dep.getID());
                });
                if (waiting) continue;
                progressed = true;
                auto ec = venadix::publishNew(row.staged, device.directory / (row.id + ".geode"));
                if (ec) {
                    row.reason = ec == std::errc::file_exists ? "Filename occupied" : "Could not write package";
                    ++failed;
                    continue;
                }
                device.installed[row.id] = row.meta->getVersion();
                if (row.off) device.disabled.insert(row.id);
                result.state.emplace_back(row.id, row.off);
                row.reason = "Installed";
                ++added;
            }
            checkDependencies(plan, device);
            if (!progressed) {
                for (auto& row : plan.rows) if (row.ready()) {
                    row.reason = "Cyclic dependency";
                    ++failed;
                }
            }
        }
        result.msg = {"Installed " + std::to_string(added) + " mods",
                      failed ? std::to_string(failed) + " could not be installed. Review the list." :
                      (added ? "Restart Geometry Dash to load them." : "No new mods to install.")};
    } catch (std::exception const& e) { result.msg = {"Installed " + std::to_string(added) + " mods", e.what()}; }
    return result;
}
}
