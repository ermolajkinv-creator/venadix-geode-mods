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
        Package{"editortools.auto-decorator", "Winter Auto Decorator", "61 styles, including 20 Atlas variants of the first General styles",
                {1,38,0}, {6,0,0}, "bec54ad2485dea62d595bc805698aba39afee276ded16e2687909df6109a5b17", true, {151, 240, 104}},
        Package{"venadix.collab-rooms", "Winter Collab Rooms", "Share objects, backgrounds and colours with eight editors",
                {1,7,1}, {6,0,0}, "194b6e59ec6c08a07f55d5c50587820b5d2900ced1461f737b1ba28ea28b2982",
                true, {96, 207, 244}},
        Package{"venadix.toolkit", "Winter Toolkit", "Move preview, structures and selection tools",
                {1,4,1}, {6,0,0}, "cbd51a1006fa0619f70fb9600bd90575d0d3ac02e10f6918e619ceecf001c6e6",
                true, {245, 185, 100}},
        Package{"venadix.ruler", "Winter Ruler", "Measure gaps, angles and copy the results",
                {1,3,0}, {6,0,0}, "1ab10223aeb70a520560b95b8b53704fd026615279982e27a2fee61eb8677f96",
                true, {124, 230, 207}},
        Package{"venadix.clubstep-monster-maker", "Winter Clubstep Monster Maker", "Monster clusters with Auto Decorator",
                {1,8,1}, {6,0,0}, "61cfcf5326712d3412dc27067d4be6eb016b3f10eea15bfca98ded21efd234bf", false, {187,149,255}},
        Package{"venadix.image-importer", "Winter Image Importer", "Import images and videos with timed Toggles",
                {1,5,1}, {6,0,0}, "edb8ed3e4aa0be6038e9b95ea91a85d5d4fd8c27495da6e841336dbb0c85d3a4", true, {111,205,246}},
        Package{"venadix.nine-circles", "Winter Nine Circles", "Outline and glow with editable edge opacity",
                {1,10,1}, {6,0,0}, "53a1d54016df9cda74e8cdd5502c3b79514af286670fc65cf4b124577273aba9", true, {255,174,66}},
        Package{"venadix.background-maker", "Winter Background Maker", "Photo backgrounds and seven illustrated scenes",
                {1,8,0}, {6,0,0}, "28b28e3a27d716bab7c4e4bf8c38aa60da2365d152d7b2b755ffa44f63b1e442", true, {139,211,225}},
        Package{"venadix.friend-icon", "Winter Friend Icon", "Insert a detailed one-block player icon",
                {1,4,0}, {6,0,0}, "18a6fac68085cb76758d820efb1ce08967b7224d05bdd2c96d63c3910b86ee89", true, {170,216,155}},
        Package{"venadix.jukebox-helper", "Winter Jukebox Helper", "Video audio from Termux into Jukebox",
                {1,2,1}, {6,0,0}, "f5b18aa48fa3fc39495a17234c095e3c23a99fcaaeb35c27e54f15636a084128", true, {247,161,119}},
        Package{"venadix.mashup-maker", "Winter Mashup Maker", "Match pitch and levels, preview and save a mashup",
                {1,3,0}, {6,0,0}, "71637674b8d29272889b236d0e56f456e7fe3e41304dbbdc6dfd5fbd64bf7aaa", true, {191,156,248}},
        Package{"venadix.winter-type", "WinterType", "Google Fonts lettering with editable gradients",
                {1,0,0}, {6,0,0}, "ce4eafedf27e898d34ae79939067898072cf7d5b15a07c03e92df2580af50748", true, {132,211,254}},
        Package{"venadix.winter-beat", "WinterBeat", "Generate BPM layouts, record beat taps and animate selections",
                {1,2,0}, {6,0,0}, "9bccd04a7f64fa4fcfd54bc982f64654a6dc2b4bd38ab0957a9f880a47f0b886", true, {120,220,255}},
        Package{"venadix.winter-rainbow", "WinterRainbow", "Rainbow and custom gradients with native Area Tint triggers",
                {1,0,1}, {6,0,0}, "d45b00ee6b64f1b75227c515609ff04fb2da3961b49480bc43c857a081f3cfdf", true, {104,201,254}},
        Package{"venadix.winter-dash-orb", "WinterDashOrb", "Draw a curved flight path at normal dash orb speed",
                {1,5,0}, {6,0,0}, "4dbb37204f0de82fa72b1d6d15189498b0baea44b1e98edf96584be837579f06", true, {132,223,218}},
        Package{"venadix.winter-move-player", "WinterMovePlayer", "Ride a lift along its path and tap to jump off",
                {1,2,4}, {6,0,0}, "8b77ca6a2d3f8969d50516d75b3d031432b126586f4923cbf8ba3d20755a0e67", true, {132,223,218}},
        Package{"venadix.gmd-export", "Winter GMD Export", "Export created and downloaded levels as .gmd",
                {1,0,1}, {6,0,0}, "3a621be1b34db3c373f61a17ace038d013b9e2218f99d2c4aa47dc21d1ca8aef", true, {100,211,240}},
        Package{"venadix.selection-slots", "Winter Selection Slots", "Save and recall three editor selections",
                {1,0,0}, {6,0,0}, "57000cf361955203de782b3be0f08f907c82a240948c8d3e1f6c2518dd669754", true, {130,225,199}},
        Package{"venadix.guide-lights", "Winter Guide Lights", "Place coloured lights between two anchors",
                {1,0,0}, {6,0,0}, "0ebdd364c1167fc4895b814c03552fe9e88b15272018b4b8322864b33ccee47c", true, {240,192,103}}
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
        std::set<std::u8string> occupied;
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
            result.occupied.insert(venadix::filenameKey(path));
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
        return {"Install", venadix::firstInstallPath(dirs::getModsDir().native(), p.id, inventory.occupied)};
    }

    std::string install(size_t i) {
        auto const& p = packages[i];
        auto before = scan();
        auto planned = actionFor(i, before);
        if (!planned.available()) return planned.text;

        auto bundled = fs::path(Mod::get()->getResourcesDir().native()) / (std::string(p.id) + ".bundle");
        return venadix::installVerified(bundled, planned.destination, p.sha256, before.disk[i].path.empty(), [&](fs::path const& staged) -> std::string {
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
        size_t bulkRow = 0, changedRows = 0, page = 0;
        static constexpr size_t perPage=10;
        std::array<CCNode*,rows> cards{};
        std::array<std::array<CCLabelBMFont*,3>,rows> captions{};
        CCLabelBMFont* pageLabel=nullptr;
        bool jukeboxPending = false, restartPending = false;
        std::string skipped;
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
            pageLabel->setString(fmt::format("{} / {}",page+1,(rows+perPage-1)/perPage).c_str());
            auto inventory = scan();
            bool pending = false;
            for (size_t i = 0; i < rows; ++i) {
                auto state = groupAction(i, inventory);
                bool getJukebox = usesJukebox(i) && state.available() && needsJukebox();
                bool visible=i/perPage==page;
                cards[i]->setVisible(visible);
                for(auto* caption:captions[i]) caption->setVisible(visible);
                buttons[i]->setVisible(visible && state.available());
                buttons[i]->setEnabled(visible && state.available());
                if (state.available()) {
                    static_cast<ButtonSprite*>(buttons[i]->getNormalImage())->setString(getJukebox ? "Get Jukebox" : state.text);
                }
                bool const needsRestart = std::string_view(state.text) == "Restart game";
                statuses[i]->setVisible(visible && !state.available());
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
                float y = height - 41.f - (i%perPage) * 22.f;
                auto* card = CCLayerColor::create({20, 27, 39, 216}, width - 32.f, 22.f);
                cards[i]=card;
                card->ignoreAnchorPointForPosition(false);
                card->setAnchorPoint({0,0});
                card->setPosition({16.f, y - 11.f});
                m_mainLayer->addChild(card, 1);
                auto* edge = CCLayerColor::create({p.color.r,p.color.g,p.color.b,255}, 2.f, 22.f);
                card->addChild(edge);
                auto path=Mod::get()->expandSpriteName(std::string(p.id)+".png");
                if(auto icon=CCSprite::create(path.c_str())) {
                    icon->setScale(18.f/icon->getContentWidth());
                    icon->setPosition({12.f,11.f});card->addChild(icon);
                }
                captions[i][0]=label(p.title, 44.f, y + 6.f, .43f, {255,255,255});
                captions[i][0]->limitLabelWidth(182.f,.43f,.28f);
                auto detail = fmt::format("{}   |   Geode {}+", p.version.toNonVString(), p.loader.toNonVString());
                captions[i][1]=label(detail.c_str(), 44.f, y - 2.f, .29f, p.color);
                captions[i][2]=label(p.description, 44.f, y - 8.f, .28f, {194,204,215});
                captions[i][2]->limitLabelWidth(178.f, .31f, .22f);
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
            pageLabel=label("",width*.5f,43.f,.36f,{213,230,250});
            pageLabel->setAnchorPoint({.5f,.5f});
            for(int sign:{-1,1}) {
                auto arrow=CCMenuItemSpriteExtra::create(ButtonSprite::create(sign<0?"<":">",.36f),this,menu_selector(CatalogPopup::onPage));
                arrow->setTag(sign);arrow->setPosition({width*.5f+sign*43.f,43.f});
                m_buttonMenu->addChild(arrow);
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

        void onPage(CCObject* sender) {
            if(!bulkButton->isEnabled()) return;
            int pages=int((rows+perPage-1)/perPage);
            page=(int(page)+pages+static_cast<CCNode*>(sender)->getTag())%pages;
            refresh();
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
            jukeboxPending=false; restartPending=false; skipped.clear();
            bulkButton->setEnabled(false);
            restartButton->setEnabled(false);
            for (auto* button : buttons) button->setEnabled(false);
            schedule(schedule_selector(CatalogPopup::nextInstall),0.f);
        }

        void nextInstall(float) {
            if (bulkRow<rows) {
                size_t i=bulkRow++;
                footer->setString(fmt::format("Checking {} / {}",bulkRow,rows).c_str());
                auto action = groupAction(i, scan());
                if (!action.available()) {
                    std::string_view reason = action.text;
                    if (reason == "Restart game") restartPending = true;
                    else if (reason != "Installed" && reason != "Newer installed" &&
                             reason != "Android only" && reason != "ARM64 only")
                        skipped += fmt::format("\n{} - {}", packages[i].title, reason);
                    return;
                }
                if (usesJukebox(i) && needsJukebox()) { jukeboxPending=true; return; }
                auto error = installGroup(i);
                if (error.empty()) ++changedRows;
                else skipped += "\n" + error;
                return;
            }
            unschedule(schedule_selector(CatalogPopup::nextInstall));
            bulkButton->setEnabled(true);
            restartButton->setEnabled(true);
            refresh();
            std::string text;
            if (changedRows || restartPending) text = "Restart GD to load the installed mods.";
            if (!skipped.empty()) text += "\nCheck these mods in Geode:" + skipped;
            if (jukeboxPending) text += "\nUse Get Jukebox for the music tools.";
            if (text.empty()) text = "Available mods are already up to date.";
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
