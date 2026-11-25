#include <asp/fs/std.hpp>
#include "store.hpp"
#include "panel.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/loader/Dirs.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/general.hpp>
#include <array>
#include <set>

using namespace geode::prelude;
namespace fs = std::filesystem;

namespace {
    struct Package {
        char const* id;
        char const* title;
        char const* description;
        VersionInfo version;
        VersionInfo loader;
        char const* sha256;
        bool arm32;
        ccColor3B color;
    };

    const std::array packages{
        Package{"editortools.auto-decorator", "Winter Auto Decorator", "25 styles with glowing edges and detailed inlays",
                {1,28,0}, {6,0,0}, "353260106e9dc41d7c770ec29ad3d3f688e3a7cc88828875807cbf4eee1e0b83",
                false, {151, 240, 104}},
        Package{"venadix.collab-rooms", "Winter Collab Rooms", "Share objects, backgrounds and colours with eight editors",
                {1,7,0}, {6,0,0}, "bf6ebd99ae78f753ac7116d6452ac9ada6399a07ee7741eed4df689eec8351c5",
                true, {96, 207, 244}},
        Package{"venadix.toolkit", "Winter Toolkit", "Move preview, structures and selection tools",
                {1,4,0}, {6,0,0}, "4af3aec5e3876496b6f73659c65db8624f0b2d7ce4cd5552ccf66d2e43e45b8d",
                true, {245, 185, 100}},
        Package{"venadix.ruler", "Winter Ruler", "Selection size, center distance and gaps",
                {1,2,0}, {6,0,0}, "fb8459c9bcdce9ec54782ca5e8f8ffbb388f4492ebf01a85434c87148a68a8de",
                true, {124, 230, 207}},
        Package{"venadix.clubstep-monster-maker", "Winter Clubstep Monster Maker", "Monster clusters with Auto Decorator",
                {1,8,0}, {6,0,0}, "4905c517e99301b2b390dacccc825fc31aaa58a3ae3815660776604d16726ef0", false, {187,149,255}},
        Package{"venadix.image-importer", "Winter Image Importer", "Import images and videos with timed Toggles",
                {1,5,0}, {6,0,0}, "39adf6da3482f30c716bf46cd28c5d4fab207a78a33ba43fb4d5aa63e18c0d3a", true, {111,205,246}},
        Package{"venadix.nine-circles", "Winter Nine Circles", "Outline and glow with editable edge opacity",
                {1,10,0}, {6,0,0}, "e76adf90e7e5328beb15dc33ccbf319a16c6d0cacf3cc73ef13a1f61726a04b7", true, {255,174,66}},
        Package{"venadix.background-maker", "Winter Background Maker", "Timed player X lock and seven backgrounds",
                {1,7,0}, {6,0,0}, "ad517c3ace2311f85c6f1f0ef6d4797c93e6d08726d35ac1efed9099ba1e8793", true, {139,211,225}},
        Package{"venadix.friend-icon", "Winter Friend Icon", "Insert a detailed one-block player icon",
                {1,3,0}, {6,0,0}, "0e40eea94f8b51f5d00d27f45be48cbca1d7ffbdc1bdc5c6ba7a8d8feb28dcb6", true, {170,216,155}},
        Package{"venadix.jukebox-helper", "Winter Jukebox Helper", "Video audio from Termux into Jukebox",
                {1,2,0}, {6,0,0}, "a50080939ffe3f1185babb674da65dad98f6795159179392fadaaf6d46634200", true, {247,161,119}},
        Package{"venadix.mashup-maker", "Winter Mashup Maker", "Mix two tracks and preview the result",
                {1,2,0}, {6,0,0}, "b613d9f958bb887be4d1f4d4dd315bc347aca897049b563e9a68e7d888324b14", true, {191,156,248}}
    };
    constexpr size_t count = packages.size();
    constexpr size_t rows = count;
    constexpr size_t decorator = 0, monsters = 4, jukebox = 9, mashup = 10;

    struct Match {
        fs::path path;
        VersionInfo version;
        bool conflict = false;
    };
    struct Inventory {
        std::array<Match, count> disk;
        bool readable = false;
    };

    Inventory scan() {
        Inventory result;
        std::error_code ec;
        auto const directory = fs::path(dirs::getModsDir().native());
        // Geode already indexed other running mods. Only inspect unknown filenames and catalog packages.
        std::set<fs::path> unrelated;
        for (auto* mod : Loader::get()->getAllMods()) {
            if (std::none_of(packages.begin(),packages.end(),[&](auto const& p){return mod->getID()==p.id;}))
                unrelated.insert(mod->getPackagePath().native());
        }
        for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
            auto const path = it->path();
            if (path.extension() != ".geode" || unrelated.contains(path)) continue;
            auto status = it->symlink_status(ec);
            if (ec) break;
            if (!fs::is_regular_file(status) && !fs::is_symlink(status)) continue;
            auto meta = ModMetadata::createFromGeodeFile(asp::fs::Path::fromStdPath(path));
            for (size_t i = 0; i < count; ++i) {
                if (meta.getID() != packages[i].id) continue;
                auto& match = result.disk[i];
                if (!match.path.empty() || meta.hasErrors() || fs::is_symlink(status)) match.conflict = true;
                match.path = path;
                match.version = meta.getVersion();
            }
        }
        result.readable = !ec;
        return result;
    }

    struct Action {
        char const* text;
        fs::path destination;
        bool available() const { return !destination.empty(); }
    };

    constexpr bool usesJukebox(size_t package) { return package==jukebox || package==mashup; }

    bool needsJukebox() {
        auto mod = Loader::get()->getInstalledMod("fleym.nongd");
        return !mod || mod->getVersion() < VersionInfo(3,9,0) || !mod->isOrWillBeEnabled();
    }

    Action actionFor(size_t i, Inventory const& inventory) {
        auto const& p = packages[i];
        auto const& disk = inventory.disk[i];
        auto* loader = Loader::get();
#ifndef GEODE_IS_ANDROID
        if (i == jukebox) return {"Android only", {}};
#endif
#ifdef GEODE_IS_ANDROID32
        if (!p.arm32) return {"ARM64 only", {}};
#endif
        if (!loader->isModVersionSupported(p.loader))
            return {"Needs Geode 6", {}};
        if (!inventory.readable) return {"Folder unavailable", {}};
        if (disk.conflict) return {"Check mod files", {}};
        auto* installed = loader->getInstalledMod(p.id);
        if (installed && installed->getRequestedAction() != ModRequestedAction::None)
            return {"Restart game", {}};
        if (installed && (disk.path.empty() || installed->getPackagePath().native() != disk.path))
            return {"Manage in Geode", {}};
        if (!disk.path.empty()) {
            if (disk.version > p.version) return {"Newer installed", {}};
            if (disk.version == p.version) {
                if (!installed || installed->getVersion() != p.version) return {"Restart game", {}};
                if (!installed->isOrWillBeEnabled()) return {"Disabled in Geode", {}};
                return {loader->isModLoaded(p.id) ? "Installed" : "Check in Geode", {}};
            }
            return {"Update", disk.path};
        }
        auto target = fs::path(dirs::getModsDir().native()) / (std::string(p.id) + ".geode");
        std::error_code ec;
        auto status = fs::symlink_status(target, ec);
        if (status.type() != fs::file_type::not_found || (ec && ec != std::errc::no_such_file_or_directory))
            return {"Filename in use", {}};
        return {"Install", target};
    }

    std::string install(size_t i) {
        auto const& p = packages[i];
        auto before = scan();
        auto planned = actionFor(i, before);
        if (!planned.available()) return planned.text;

        auto bundled = fs::path(Mod::get()->getResourcesDir().native()) / (std::string(p.id) + ".bundle");
        return venadix::installVerified(bundled, planned.destination, p.sha256, [&](fs::path const& staged) -> std::string {
            auto meta = ModMetadata::createFromGeodeFile(asp::fs::Path::fromStdPath(staged));
            if (meta.hasErrors() || meta.getID() != p.id || meta.getVersion() != p.version)
                return "The package manifest does not match the catalog.";
            auto targetCheck = meta.checkTargetVersions();
            if (!targetCheck) return targetCheck.unwrapErr();
            auto now = scan();
            auto action = actionFor(i, now);
            if (!action.available() || action.destination != planned.destination ||
                now.disk[i].version != before.disk[i].version || now.disk[i].path != before.disk[i].path)
                return "The installed files changed. Open the catalog again.";
            return {};
        });
    }

    std::vector<size_t> group(size_t row) {
        if (row == monsters) return {decorator, monsters};
        return {row};
    }

    Action groupAction(size_t row, Inventory const& inventory) {
        if (row == monsters) {
            auto dependency = actionFor(decorator, inventory);
            auto maker = actionFor(monsters, inventory);
            std::string_view makerState = maker.text;
            if (!maker.available() && makerState != "Installed" && makerState != "Restart game" && makerState != "Newer installed")
                return maker;
            if (dependency.available()) {
                return {maker.available() && inventory.disk[monsters].path.empty() ? "Install both" : "Update", dependency.destination};
            }
            std::string_view state = dependency.text;
            auto* provider = Loader::get()->getInstalledMod(packages[decorator].id);
            if (state == "Disabled in Geode" || (state == "Newer installed" && provider && !provider->isOrWillBeEnabled()))
                return {"Enable Decorator", {}};
            if (state != "Installed" && state != "Restart game" && state != "Newer installed") return dependency;
            if (state == "Restart game" && !maker.available() && std::string_view(maker.text) == "Installed") return dependency;
            return maker;
        }
        return actionFor(row, inventory);
    }

    std::string installGroup(size_t row) {
        auto planned=groupAction(row,scan());
        if(!planned.available())return planned.text;
        for(auto i:group(row)) {
            if(!actionFor(i,scan()).available())continue;
            auto error=install(i);
            if(!error.empty())return std::string(packages[i].title)+": "+error;
        }
        return {};
    }

    class CatalogPopup final : public Popup {
        std::array<CCMenuItemSpriteExtra*, rows> buttons{};
        std::array<CCLabelBMFont*, rows> statuses{};
        CCLabelBMFont* footer = nullptr;
        CCMenuItemSpriteExtra* bulkButton = nullptr;
        CCMenuItemSpriteExtra* restartButton = nullptr;
        size_t bulkRow = 0, changedRows = 0;
        bool jukeboxPending = false;
        static constexpr float width = 342.f, height = 304.f;

        CCLabelBMFont* label(char const* text, float x, float y, float scale, ccColor3B color) {
            auto* item = CCLabelBMFont::create(text, "bigFont.fnt");
            item->setAnchorPoint({0, .5f});
            item->setPosition({x, y});
            item->setColor(color);
            item->setScale(scale);
            m_mainLayer->addChild(item, 2);
            return item;
        }

        void refresh() {
            auto inventory = scan();
            bool pending = false;
            for (size_t i = 0; i < rows; ++i) {
                auto state = groupAction(i, inventory);
                bool getJukebox = usesJukebox(i) && state.available() && needsJukebox();
                buttons[i]->setVisible(state.available());
                buttons[i]->setEnabled(state.available());
                if (state.available()) {
                    static_cast<ButtonSprite*>(buttons[i]->getNormalImage())->setString(getJukebox ? "Get Jukebox" : state.text);
                }
                bool const needsRestart = std::string_view(state.text) == "Restart game";
                statuses[i]->setVisible(!state.available());
                statuses[i]->setString(needsRestart ? "Restart needed" : state.text);
                statuses[i]->limitLabelWidth(91.f, .40f, .24f);
                pending |= needsRestart;
            }
            footer->setString(pending ? "Restart to apply your changes." : "Choose a mod to install.");
            footer->limitLabelWidth(112.f, .35f, .23f);
        }

        bool initCatalog() {
            if (!Popup::init(width, height, "GJ_square05.png")) return false;
            setTitle("My Mods", "goldFont.fnt", .75f, 20.f);
            for (size_t i = 0; i < rows; ++i) {
                auto const& p = packages[i];
                float y = height - 41.f - i * 22.f;
                auto* card = CCLayerColor::create({20, 27, 39, 216}, width - 32.f, 22.f);
                card->ignoreAnchorPointForPosition(false);
                card->setAnchorPoint({0,0});
                card->setPosition({16.f, y - 11.f});
                m_mainLayer->addChild(card, 1);
                auto* edge = CCLayerColor::create({p.color.r,p.color.g,p.color.b,255}, 2.f, 22.f);
                card->addChild(edge);
                label(p.title, 26.f, y + 6.f, .43f, {255,255,255})->limitLabelWidth(200.f,.43f,.28f);
                auto detail = fmt::format("{}   |   Geode {}+", p.version.toNonVString(), p.loader.toNonVString());
                label(detail.c_str(), 26.f, y - 2.f, .29f, p.color);
                label(p.description, 26.f, y - 8.f, .28f, {194,204,215})->limitLabelWidth(196.f, .31f, .22f);
                buttons[i] = CCMenuItemSpriteExtra::create(ButtonSprite::create("Install", 76, 0, .55f, true),
                    this, menu_selector(CatalogPopup::onInstall));
                buttons[i]->setTag(static_cast<int>(i));
                buttons[i]->setID(std::string(p.id) + "-action");
                buttons[i]->setScale(.78f);
                buttons[i]->setPosition({277.f, y});
                m_buttonMenu->addChild(buttons[i]);
                statuses[i] = label("", 277.f, y, .40f, {194,204,215});
                statuses[i]->setAnchorPoint({.5f,.5f});
            }
            footer = label("", 113.f, 21.f, .33f, {238,238,238});
            auto* all = CCMenuItemSpriteExtra::create(ButtonSprite::create("Install all", 94, 0, .55f, true),
                this, menu_selector(CatalogPopup::onInstallAll));
            bulkButton=all;
            all->setScale(.82f);
            all->setPosition({62.f, 21.f});
            m_buttonMenu->addChild(all);
            auto* restart = CCMenuItemSpriteExtra::create(ButtonSprite::create("Restart GD", 92, 0, .55f, true),
                this, menu_selector(CatalogPopup::onRestart));
            restart->setID("restart-game-button");
            restart->setScale(.86f);
            restart->setPosition({277.f, 22.f});
            m_buttonMenu->addChild(restart);
            refresh();
            return true;
        }

        void onInstall(CCObject* sender) {
            auto const i = static_cast<size_t>(static_cast<CCNode*>(sender)->getTag());
            if (i >= rows) return;
            if (usesJukebox(i) && needsJukebox()) {
                (void)geode::openInfoPopup(std::string("fleym.nongd"));
                return;
            }
            auto message = installGroup(i);
            refresh();
            if (!message.empty()) FLAlertLayer::create("WinterMod", message, "OK")->show();
        }

        void onInstallAll(CCObject*) {
            bulkRow=0;
            changedRows=0;
            jukeboxPending=false;
            bulkButton->setEnabled(false);
            restartButton->setEnabled(false);
            for (auto* button : buttons) button->setEnabled(false);
            schedule(schedule_selector(CatalogPopup::nextInstall),0.f);
        }

        void nextInstall(float) {
            std::string error;
            if (bulkRow<rows) {
                size_t i=bulkRow++;
                footer->setString(fmt::format("Checking {} / {}",bulkRow,rows).c_str());
                if (!groupAction(i,scan()).available()) return;
                if (usesJukebox(i) && needsJukebox()) { jukeboxPending=true; return; }
                error=installGroup(i);
                if (error.empty()) { ++changedRows; return; }
            }
            unschedule(schedule_selector(CatalogPopup::nextInstall));
            bulkButton->setEnabled(true);
            restartButton->setEnabled(true);
            refresh();
            if (!error.empty()) { FLAlertLayer::create("My Mods",error,"OK")->show(); return; }
            std::string text=changedRows ? "Installed available mods. Restart GD to load them." : "Available mods are already up to date.";
            if (jukeboxPending) text+=" Use Get Jukebox for the music tools.";
            FLAlertLayer::create("My Mods",text,"OK")->show();
        }

        void onRestart(CCObject* sender) {
            static_cast<CCMenuItemSpriteExtra*>(sender)->setEnabled(false);
            for (auto* button : buttons) button->setEnabled(false);
            footer->setString("Restarting Geometry Dash...");
            geode::utils::game::restart(true);
        }
    public:
        static void open() {
            auto* popup = new CatalogPopup;
            if (popup->initCatalog()) { popup->autorelease(); popup->show(); }
            else delete popup;
        }
    };
}

void openVenadixCatalog() { CatalogPopup::open(); }
