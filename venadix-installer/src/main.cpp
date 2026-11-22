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
        Package{"editortools.auto-decorator", "Auto Decorator", "20 styles for structures, spike strips and portals",
                {1,24,1}, {5,0,0}, "35fec28982d1d5fb14f377b9d79f8a1175fdec81468f84dcb89cf75b32562384",
                false, {151, 240, 104}},
        Package{"offline.editor-collab", "Editor Collab", "Code rooms and offline level snapshots",
                {1,0,0}, {5,9,0}, "793e964c5172ea35cbbc550a5c2ead3dedc640958f86377214be179ab9261932",
                true, {96, 207, 244}},
        Package{"venadix.collab-rooms", "Editor Collab Rooms", "Edit together and follow your partner",
                {1,2,0}, {5,0,0}, "2d211f568867448733344924298a1161f409263439849b732cb33fad93bd2169",
                true, {96, 207, 244}},
        Package{"venadix.toolkit", "Venadix Toolkit", "Structure presets, camera and selection tools",
                {1,1,2}, {5,0,0}, "a410eee5056639565a667c4a673e83ee657c9434e3bcbc90794029d60d74064e",
                true, {245, 185, 100}},
        Package{"venadix.ruler", "Venadix Ruler", "Selection size, center distance and gaps",
                {1,0,2}, {5,0,0}, "5146620330ea19540ea8e4648eadff7cba26017d67aebc7a162563fcb164cc0f",
                true, {124, 230, 207}},
        Package{"venadix.clubstep-monster-maker", "Clubstep Monster Maker", "Monster clusters with Auto Decorator",
                {1,6,3}, {5,0,0}, "db84658d58788ded1d6d7c55fe2e11e27fe6749c0ed8d101abc53773fae8d07f", false, {187,149,255}},
        Package{"venadix.image-importer", "Image Importer", "Turn PNG and JPEG images into objects",
                {1,2,1}, {5,0,0}, "4d4557bcad325f282946fbcc97f4746fb9719431999b2a1089e9fce6c5860bb2", true, {111,205,246}},
        Package{"venadix.nine-circles", "Nine Circles", "Outline and glow with editable edge opacity",
                {1,8,1}, {5,0,0}, "0b4bdde264cc5b3969354ee53c63e748e3fbe778bf794807030ab12ed853c726", true, {255,174,66}},
        Package{"venadix.background-maker", "Background Maker", "Timed player X lock and six backgrounds",
                {1,5,1}, {5,0,0}, "9c3aef13ff5c2a99714a0772f156543f038bf326da30c7f9d86ab7c67bd0aa92", true, {139,211,225}},
        Package{"venadix.friend-icon", "Friend Icon", "Insert a detailed one-block player icon",
                {1,1,1}, {5,0,0}, "d50c51baf91887b044c0816728f606a3839dcacbccd05dd46749c4e1302b6cfb", true, {170,216,155}},
        Package{"venadix.jukebox-helper", "Jukebox Helper", "Video audio from Termux into Jukebox",
                {1,0,0}, {5,10,1}, "83213a3705f5082ff8cda6b4589a9b1d648c270d98ff237331c114e6030f1445", true, {247,161,119}},
        Package{"venadix.mashup-maker", "Mashup Maker", "Mix two tracks and preview the result",
                {1,0,2}, {5,10,1}, "de35f045a84eb18fe6ad68a0154a628c2f02e542e61dcaff5bc791533d361722", true, {191,156,248}}
    };
    constexpr size_t count = packages.size();
    constexpr std::array<size_t, 11> catalogPackages{0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    constexpr size_t rows = catalogPackages.size();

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
        auto const directory = dirs::getModsDir();
        // Geode already indexed other running mods. Only inspect unknown filenames and catalog packages.
        std::set<fs::path> unrelated;
        for (auto* mod : Loader::get()->getAllMods()) {
            if (std::none_of(packages.begin(),packages.end(),[&](auto const& p){return mod->getID()==p.id;}))
                unrelated.insert(mod->getPackagePath());
        }
        for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
            auto const path = it->path();
            if (path.extension() != ".geode" || unrelated.contains(path)) continue;
            auto status = it->symlink_status(ec);
            if (ec) break;
            if (!fs::is_regular_file(status) && !fs::is_symlink(status)) continue;
            auto meta = ModMetadata::createFromGeodeFile(path);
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

    constexpr bool usesJukebox(size_t package) { return package==10 || package==11; }

    bool needsJukebox() {
        auto mod = Loader::get()->getInstalledMod("fleym.nongd");
        return !mod || mod->getVersion() < VersionInfo(3,8,0) || !mod->isOrWillBeEnabled();
    }

    Action actionFor(size_t i, Inventory const& inventory) {
        auto const& p = packages[i];
        auto const& disk = inventory.disk[i];
        auto* loader = Loader::get();
#ifndef GEODE_IS_ANDROID
        if (i == 10) return {"Android only", {}};
#endif
        if (usesJukebox(i) && !loader->isModVersionSupported(p.loader)) return {"Geode 5.10.1+", {}};
#ifdef GEODE_IS_ANDROID32
        if (!p.arm32) return {"ARM64 only", {}};
#endif
#ifdef GEODE_IS_IOS
        if (i == 1) return {"Windows / Android", {}};
#endif
        if (!loader->isModVersionSupported(p.loader))
            return {i == 1 ? "Needs Geode 5.9+" : "Needs Geode 5.x", {}};
        if (!inventory.readable) return {"Folder unavailable", {}};
        if (disk.conflict) return {"Check mod files", {}};
        auto* installed = loader->getInstalledMod(p.id);
        if (installed && installed->getRequestedAction() != ModRequestedAction::None)
            return {"Restart game", {}};
        if (installed && (disk.path.empty() || installed->getPackagePath() != disk.path))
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
        auto target = dirs::getModsDir() / (std::string(p.id) + ".geode");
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

        auto bundled = Mod::get()->getResourcesDir() / (std::string(p.id) + ".bundle");
        return venadix::installVerified(bundled, planned.destination, p.sha256, [&](fs::path const& staged) -> std::string {
            auto meta = ModMetadata::createFromGeodeFile(staged);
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

    // The offline snapshot package ships only on Windows and Android with Geode 5.9+.
    std::vector<size_t> group(size_t row) {
        if (row == 4) return {0,5};
        if (row != 1) return {catalogPackages[row]};
#ifndef GEODE_IS_IOS
        if (Loader::get()->isModVersionSupported(packages[1].loader)) return {2,1};
#endif
        return {2};
    }

    Action groupAction(size_t row, Inventory const& inventory) {
        if (row == 4) {
            auto dependency = actionFor(0, inventory);
            auto maker = actionFor(5, inventory);
            std::string_view makerState = maker.text;
            if (!maker.available() && makerState != "Installed" && makerState != "Restart game" && makerState != "Newer installed")
                return maker;
            if (dependency.available()) {
                return {maker.available() && inventory.disk[5].path.empty() ? "Install both" : "Update", dependency.destination};
            }
            std::string_view state = dependency.text;
            auto* provider = Loader::get()->getInstalledMod(packages[0].id);
            if (state == "Disabled in Geode" || (state == "Newer installed" && provider && !provider->isOrWillBeEnabled()))
                return {"Enable Decorator", {}};
            if (state != "Installed" && state != "Restart game" && state != "Newer installed") return dependency;
            if (state == "Restart game" && !maker.available() && std::string_view(maker.text) == "Installed") return dependency;
            return maker;
        }
        if (row != 1) return actionFor(catalogPackages[row], inventory);
        Action next{"Installed",{}};
        auto const members=group(row);
        char const* inactive="Installed";
        for(auto i:members) {
            auto a=actionFor(i,inventory);
            if(a.available()) {
                if(!next.available()){
                    next=a;
                    if(i==2 && !inventory.disk[1].path.empty() && inventory.disk[2].path.empty())next.text="Add rooms";
                }
            } else {
                auto const& disk=inventory.disk[i];
                if(disk.conflict || !inventory.readable || disk.path.empty() || disk.version<packages[i].version) return a;
                if(std::string_view(a.text)=="Restart game") inactive=a.text;
                else if(std::string_view(inactive)=="Installed" && std::string_view(a.text)!="Installed")inactive=a.text;
            }
        }
        return next.available()?next:Action{inactive,{}};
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
                bool getJukebox = usesJukebox(catalogPackages[i]) && state.available() && needsJukebox();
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
                auto const& p = packages[catalogPackages[i]];
                float y = height - 41.f - i * 22.f;
                auto* card = CCLayerColor::create({20, 27, 39, 216}, width - 32.f, 22.f);
                card->ignoreAnchorPointForPosition(false);
                card->setAnchorPoint({0,0});
                card->setPosition({16.f, y - 11.f});
                m_mainLayer->addChild(card, 1);
                auto* edge = CCLayerColor::create({p.color.r,p.color.g,p.color.b,255}, 2.f, 22.f);
                card->addChild(edge);
                label(p.title, 26.f, y + 6.f, .43f, {255,255,255});
                auto detail = fmt::format("{}   |   Geode {}+", p.version.toNonVString(), p.loader.toNonVString());
                if (i==1) detail = group(i).size()==2 ? "Rooms + Offline   |   Geode 5.9+" : "Rooms   |   Geode 5.0+";
                label(detail.c_str(), 26.f, y - 2.f, .29f, p.color);
                label(i==1 && group(i).size()==1 ? packages[2].description : p.description, 26.f, y - 8.f, .28f, {194,204,215})->limitLabelWidth(196.f, .31f, .22f);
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
            if (usesJukebox(catalogPackages[i]) && needsJukebox()) {
                (void)geode::openInfoPopup(std::string("fleym.nongd"));
                return;
            }
            auto message = installGroup(i);
            refresh();
            if (!message.empty()) FLAlertLayer::create("Venadix Installer", message, "OK")->show();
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
                if (usesJukebox(catalogPackages[i]) && needsJukebox()) { jukeboxPending=true; return; }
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

class $modify(VenadixMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto* letter = CCLabelBMFont::create("V", "bigFont.fnt");
        auto* icon = CircleButtonSprite::create(letter, CircleBaseColor::DarkAqua, CircleBaseSize::MediumAlt);
        if (!icon) return true;
        auto* button = CCMenuItemSpriteExtra::create(icon, this, menu_selector(VenadixMenu::onCatalog));
        button->setID("catalog-button"_spr);
        if (auto* bar = typeinfo_cast<CCMenu*>(getChildByID("bottom-menu"))) {
            bar->addChild(button);
            bar->updateLayout();
        } else {
            auto* menu = CCMenu::create();
            menu->setID("catalog-menu"_spr);
            menu->setPosition({CCDirector::get()->getWinSize().width - 27.f, 56.f});
            button->setScale(.8f);
            menu->addChild(button);
            addChild(menu);
        }
        return true;
    }
    void onCatalog(CCObject*) { openVenadixPanel(); }
};
