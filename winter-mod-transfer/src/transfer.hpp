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
inline Outcome<std::vector<fs::path>> diskFiles(Device const& device) {
    auto files = device.otherPackages;
    std::error_code ec;
    fs::directory_iterator it(device.directory, ec), end;
    while (!ec && it != end) {
        if (packagePath(it->path()) && it->is_regular_file(ec)) files.insert(it->path());
        if (!ec) it.increment(ec);
    }
    if (ec) return fail("Cannot read the mods folder: " + ec.message());
    return std::vector<fs::path>(files.begin(), files.end());
}
inline Outcome<ModMetadata> metadata(Reader& nested) {
    if (nested.count() > 32768) return fail("Too many files in package.");
    auto slot = nested.find("mod.json");
    if (slot < 0) return fail("Missing mod.json.");
    auto raw = nested.read(slot, 2u << 20);
    if (!raw) return fail(raw.error());
    auto parsed = matjson::parse(*raw);
    if (!parsed) return fail("Invalid mod.json.");
    auto meta = ModMetadata::create(parsed.unwrap());
    if (meta.wasCompletelyUnparseable() || !ModMetadata::validateID(meta.getID())) return fail("Invalid mod ID.");
    return meta;
}
inline Outcome<ModMetadata> fileMetadata(fs::path const& path) {
    Reader reader;
    if (auto opened = reader.open(path); !opened) return fail(opened.error());
    return metadata(reader);
}
inline Outcome<> refreshInstalled(Device& device) {
    auto files = diskFiles(device);
    if (!files) return fail(files.error());
    for (auto const& file : *files) {
        auto meta = fileMetadata(file);
        if (!meta) continue; // Invalid files still reserve their filename at publish time.
        auto id = std::string(meta->getID());
        device.installed[id] = meta->getVersion();
        if (venadix::filenameKey(file).ends_with(u8".disabled")) device.disabled.insert(id);
    }
    return {};
}

struct Message { std::string text; std::string detail; };
inline Message exportTo(Device const& device, fs::path const& dir) {
    WorkDir work;
    if (auto result = work.create(dir); !result) return {"Export failed", result.error()};
    std::vector<Source> mods;
    std::set<std::string> names;
    auto files = diskFiles(device);
    if (!files) return {"Export failed", files.error()};
    for (auto const& p : *files) {
        auto meta = fileMetadata(p);
        auto id = meta ? std::string(meta->getID()) : std::string{};
        auto stem = id.empty() ? std::string("package") : id;
        auto name = stem + ".geode";
        for (size_t i = 2; !names.insert(name).second; ++i) name = stem + "-" + std::to_string(i) + ".geode";
        mods.push_back({p, name, device.disabled.contains(id) || venadix::filenameKey(p).ends_with(u8".disabled")});
    }
    auto partial = work.path / "export.partial";
    if (auto result = writeBackup(partial, mods); !result) return {"Export failed", result.error()};
    if (auto result = verifyBackup(partial, mods.size()); !result) return {"Export failed", result.error()};
    auto stamp = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    auto stem = "Winter-Mods-" + std::to_string(stamp);
    for (unsigned seq = 0;; ++seq) {
        auto filename = stem + (seq ? "-" + std::to_string(seq) : "") + ".zip";
        auto target = dir / filename;
        auto ec = venadix::publishNew(partial, target);
        if (!ec) return {"Exported " + std::to_string(mods.size()) + " mods", asp::fs::Path::fromStdPath(target).string()};
        if (ec != std::errc::file_exists) return {"Export failed", "Cannot save ZIP: " + ec.message()};
    }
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
    if (bin < 0) return "No build for this device";
    auto binaryInfo = pkg.stat(bin);
    if (!binaryInfo || !binaryInfo->m_uncomp_size) return "Invalid package binary";
    std::set<std::string> names;
    uint64_t total = 0;
    for (unsigned i = 0; i < pkg.count(); ++i) {
        auto info = pkg.stat(i);
        auto entryName = pkg.name(i);
        if (!info || !entryName) return "Invalid package entry";
        auto& s = *info;
        auto& name = *entryName;
        if (!safeEntry(name) || !names.insert(name).second || s.m_is_encrypted || !s.m_is_supported ||
            ((s.m_external_attr >> 16) & 0170000) == 0120000) return "Invalid package entry";
        if (s.m_uncomp_size > maxPackage || s.m_uncomp_size > (2ull<<30)-total) return "Package too large";
        total += s.m_uncomp_size;
        if (!s.m_is_directory && !pkg.verify(i)) return "Package checksum failed";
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
inline Candidate inspect(Reader& archive, Member const& entry, fs::path const& dir, Device const& device) {
    Candidate row;
    row.off = entry.off;
    row.label = entry.name;
    row.staged = dir / (std::to_string(entry.index) + ".partial");
    Reader pkg;
    if (auto extracted = archive.extract(entry.index, row.staged); !extracted) row.reason = extracted.error();
    else if (auto opened = pkg.open(row.staged); !opened) row.reason = opened.error();
    else if (auto meta = metadata(pkg); !meta) row.reason = meta.error();
    else {
        row.id = meta->getID();
        row.label = row.id + " " + meta->getVersion().toVString();
        row.reason = device.installed.contains(row.id) ? "Already installed" : compatible(pkg, *meta);
        row.meta.emplace(std::move(*meta));
    }
    return row;
}
inline std::shared_ptr<Plan> preview(Device device, fs::path const& source) {
    auto plan = std::make_shared<Plan>();
    Reader zip;
    if (auto result = zip.open(source); !result) { plan->error = result.error(); return plan; }
    auto entries = members(zip);
    if (!entries) { plan->error = entries.error(); return plan; }
    if (auto result = refreshInstalled(device); !result) { plan->error = result.error(); return plan; }
    plan->work = std::make_shared<WorkDir>();
    if (auto result = plan->work->create(device.directory); !result) { plan->error = result.error(); return plan; }
    for (auto const& entry : *entries) plan->rows.push_back(inspect(zip, entry, plan->work->path, device));
    std::map<std::string, unsigned> counts;
    for (auto& row : plan->rows) if (!row.id.empty()) ++counts[row.id];
    for (auto& row : plan->rows) if (row.ready() && counts[row.id] > 1) row.reason = "Duplicate mod ID";
    checkDependencies(*plan, device);
    std::sort(plan->rows.begin(), plan->rows.end(), [](auto& a, auto& b){ return a.label < b.label; });
    for (auto const& row : plan->rows) if (!row.ready()) {
        std::error_code ignored;
        fs::remove(row.staged, ignored);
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
    if (auto scan = refreshInstalled(device); !scan) {
        result.msg = {"Install failed", scan.error()};
        return result;
    }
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
    return result;
}
}
