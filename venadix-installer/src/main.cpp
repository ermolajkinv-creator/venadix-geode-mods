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
        Package{"editortools.auto-decorator", "Winter Auto Decorator", "Decorate platforms and slopes with built-in styles or materials from Winter Loader.",
                {1,45,0}, {6,0,0}, "07cad329830b7971720a6b2d86189e0858331748d65abf8e4f7d418a1bafc608", true, {151, 240, 104}},
        Package{"venadix.collab-rooms", "Winter Collab Rooms", "Share objects, backgrounds and colours with eight editors",
                {1,8,0}, {6,0,0}, "a351b7961b70b017faf276d9452a7e118bba990051d049f9eab86c52eeb1a91b",
                true, {96, 207, 244}},
        Package{"venadix.toolkit", "Winter Toolkit", "Move preview, structures and selection tools",
                {1,5,0}, {6,0,0}, "11c1209d658a0bd1f553770dded0bad92c8d19c33aa10cc4cc3aa146de8de170",
                true, {245, 185, 100}},
        Package{"venadix.ruler", "Winter Ruler", "Measure gaps, angles and copy the selection centre",
                {1,4,0}, {6,0,0}, "87288342f3a463e27cba3eb93005030b46ea72ffd057dea65475ce1b5e4a4137",
                true, {124, 230, 207}},
        Package{"venadix.clubstep-monster-maker", "Winter Clubstep Monster Maker", "Monster clusters with Auto Decorator",
                {1,9,0}, {6,0,0}, "8cebc04f06a8547525160ec2c86a98f3bef5051e63eee637ded9f4fd4a69edff", false, {187,149,255}},
        Package{"venadix.image-importer", "Winter Image Importer", "Import 128 px images or video with timed Toggles",
                {1,6,0}, {6,0,0}, "5a2abc727308284c5ee9c5ad58a9fed759eb9a96c892328eb6b719268898497a", true, {111,205,246}},
        Package{"venadix.nine-circles", "Winter Nine Circles", "Outline and glow with editable edge opacity",
                {1,11,0}, {6,0,0}, "d042c43bea40a293a76a5af66b05e86ecb7db55e2f17e4ebfe1deb02dd811f65", true, {255,174,66}},
        Package{"venadix.background-maker", "Winter Background Maker", "Photo backgrounds and seven illustrated scenes",
                {1,9,0}, {6,0,0}, "674d07b8cb5fcb95fcb7f3d561eb01124484fd66c8580abd80344ced027aef30", true, {139,211,225}},
        Package{"venadix.friend-icon", "Winter Friend Icon", "Insert a detailed one-block player icon",
                {1,5,0}, {6,0,0}, "60a3bc3cee8e93d75abe6c1753155f0654c7a3b16fde7e9286fbe0e39e6dd212", true, {170,216,155}},
        Package{"venadix.jukebox-helper", "Winter Jukebox Helper", "Video audio for Jukebox on Linux (Proton) and Android",
                {1,4,0}, {6,0,0}, "aafcefd59a19dbd36cd626e822f7f487b7caba517412c48c0cadfae0348b9720", true, {247,161,119}},
        Package{"venadix.mashup-maker", "Winter Mashup Maker", "Match pitch and levels with adjustable mix previews",
                {1,4,0}, {6,0,0}, "7c30d080602216543ec22e4a6c5c387c86790ce3ed2f1a20ddb16814b3c16484", true, {191,156,248}},
        Package{"venadix.winter-type", "WinterType", "Google Fonts lettering with editable gradients",
                {1,1,0}, {6,0,0}, "b0e1d834ce0286cce72a2ee31805e057eb5afead31ce243baff4565eaf164d89", true, {132,211,254}},
        Package{"venadix.winter-beat", "WinterBeat", "Generate BPM layouts, record beat taps and animate selections",
                {1,3,0}, {6,0,0}, "35d2d3bf0250d4f2751615da4404c3b4d1a3580a34056afe8bdec57e92834e90", true, {120,220,255}},
        Package{"venadix.winter-rainbow", "WinterRainbow", "Rainbow and custom gradients with native Area Tint triggers",
                {1,1,0}, {6,0,0}, "249172d233bc53357fab1304568fd87ad427c11beddb8a3901923e3d589c2330", true, {104,201,254}},
        Package{"venadix.winter-dash-orb", "WinterDashOrb", "Draw a curved flight path at normal dash orb speed",
                {1,6,0}, {6,0,0}, "be3d971d8a2b219e26391caab0760dd28dfc51b8b31ecf6547ad5d9999008ed7", true, {132,223,218}},
        Package{"venadix.winter-move-player", "WinterMovePlayer", "Ride a lift along its path and tap to jump off",
                {1,3,0}, {6,0,0}, "c5da801cac6ed18631b5fd4890b9863b79e4fb25ff8d9ec4d100815b08ef0f6a", true, {132,223,218}},
        Package{"venadix.gmd-export", "Winter GMD Export", "Export .gmd files with optional revision names",
                {1,1,0}, {6,0,0}, "b32505c433c3edfd8a99c89bbc482a051acc11fee9915f623a65f7f773594922", true, {100,211,240}},
        Package{"venadix.selection-slots", "Winter Selection Slots", "Save, recall and clear three editor selections",
                {1,1,0}, {6,0,0}, "a9591d8017ec4cf5ba4e2b7aeafb140eb57cef5cef996c393f883ffcd6f2bdf9", true, {130,225,199}},
        Package{"venadix.guide-lights", "Winter Guide Lights", "Place 3 to 33 coloured lights between two anchors",
                {1,1,0}, {6,0,0}, "c6c3f9e22b7798768e5d9d5ddc1ed92c85fcbf0e74761d2da0a51426eaad76ad", true, {240,192,103}},
        Package{"venadix.arc-ribbons", "Winter Arc Ribbons", "Draw editable curves between two selected anchors.",
                {1,0,0}, {6,0,0}, "46336b6c8f330155e2bed8e02262e751aab637eda27a8180df23ee6e82e21798", true, {115,225,209}},
        Package{"venadix.level-census", "Winter Level Census", "Count objects, triggers, layers and groups in a level or selection.",
                {1,0,0}, {6,0,0}, "db53472f404a4d0486b45de4a3bc68a33316510182613776666fa041c218e668", true, {224,191,111}},
        Package{"venadix.empty-cleaner", "Winter Empty Level Cleaner", "Review empty local drafts before deleting them.",
                {1,0,1}, {6,0,0}, "09ff707e05902dd23e0ac1ba96ee7c825540348d20aa610e40ab2b764a03b09c", true, {112,220,203}},
        Package{"venadix.mod-transfer", "Winter Mod Transfer", "Export installed mods to ZIP and restore on another device.",
                {1,0,2}, {6,0,0}, "0bfde277e5016ace3e9e52a98d9dc0592a9d6d8156b0b3c9bbf47b9f9d732881", true, {115,222,219}},
        Package{"venadix.level-maker", "Winter Level Maker", "Build rhythm routes from playtest jumps and apply your chosen WMOD material.",
                {1,9,0}, {6,0,0}, "adf81b455b5a8c853675de7b532301ae229334c958fdb73554079a42776c5404", true, {124,198,217}},
        Package{"venadix.cave-painter", "Winter Cave Painter", "Paint stratified cave walls and crystal pockets below a seeded route.",
                {1,0,0}, {6,0,0}, "2a2404e0f47b842c8a0ee6e07014a48228a0204cba49bc94e51b3706d1366dda", true, {124,198,217}},
        Package{"venadix.skyline", "Winter Skyline", "Build two continuous layers of distant mountains and a scattered night sky.",
                {1,0,0}, {6,0,0}, "e0849a19ce021739dbc3a117d27490ea31a9bb33a95652a6278cad347695b2ea", true, {124,198,217}},
        Package{"venadix.relic-builder", "Winter Relic Builder", "Place seeded stone arches and roof spans behind the playfield.",
                {1,0,0}, {6,0,0}, "28823832c6549a3bd2887d6d8ed9502fa3ab4d1d720a5d040e7c0cea41ef51d7", true, {124,198,217}},
        Package{"venadix.world-weather", "Winter World Weather", "Scatter decorative rain, snow crystals and drifting embers by biome.",
                {1,0,0}, {6,0,0}, "465be924233825e4c3d0edd32de4507cac6095e4efb71e901d3f4f6d7b488f6f", true, {124,198,217}},
        Package{"venadix.waymarks", "Winter Waymarks", "Add half-chunk trail markers and numbered binary beacons along a route.",
                {1,0,0}, {6,0,0}, "ab0eb7bafa6419c0ce12acd42e0320c7972b9f3333eeb01eaa04ea9440e60b2d", true, {124,198,217}},
        Package{"venadix.cable-bridge", "Winter Cable Bridge", "Suspend a curved cable and hanging braces over two anchors.",
                {1,0,0}, {6,0,0}, "d7a2b98ab1d64114d063e598bc01da431778a9cf87f0ef5873011173fa64dad0", true, {124,198,217}},
        Package{"venadix.pine-grove", "Winter Pine Grove", "Draw a layered stand of pines along a ridge.",
                {1,0,0}, {6,0,0}, "6b467d9c35b9ddcc41199780ca33a540b6687d12ef200620d9731504742cca20", true, {124,198,217}},
        Package{"venadix.circuit-weaver", "Winter Circuit Weaver", "Route stepped parallel traces with solder pads.",
                {1,0,0}, {6,0,0}, "b1f80bbc04e140f257a03c8e38a9234f48e9812323ef9e634bd8fe0444a55cf2", true, {124,198,217}},
        Package{"venadix.star-chart", "Winter Star Chart", "Connect scattered stars into a nearest-neighbour constellation.",
                {1,0,0}, {6,0,0}, "5bb0cc545489f89e55d0d6787ad4879b57dc6dc4e44a5436932e77a6593c22a2", true, {124,198,217}},
        Package{"venadix.waterfall", "Winter Waterfall", "Draw a cascade with staggered streams and foam.",
                {1,0,0}, {6,0,0}, "4a2592867451fe9c03e332a5575cdab7f8b2d69d23a47874fa6b72b5f7a5530a", true, {124,198,217}},
        Package{"venadix.rail-track", "Winter Rail Track", "Lay parallel rails, sleepers and tie plates.",
                {1,0,0}, {6,0,0}, "2938061d00957dd88c1f90775612ab7c25934b2bbb75bb29bfeff01b688d7e05", true, {124,198,217}},
        Package{"venadix.city-facades", "Winter City Facades", "Build a skyline of varied rooftops and lit windows.",
                {1,0,0}, {6,0,0}, "395b1f58ff769d22ebb6b3064cc699d4872a84399e6b412588f04bb539da0110", true, {124,198,217}},
        Package{"venadix.gear-forge", "Winter Gear Forge", "Draw a toothed gear with spokes and a central bearing.",
                {1,0,0}, {6,0,0}, "15a5998d124792b9e1c4e4a447fa8c42490c26701e16c6d443751e41c80032c4", true, {124,198,217}},
        Package{"venadix.aurora-loom", "Winter Aurora Loom", "Weave light curtains between flowing aurora ribbons.",
                {1,0,0}, {6,0,0}, "22f48b40c752c0d9c17e9ddf6261c6470f1404b2706ed85387088155d17ee0a0", true, {124,198,217}},
        Package{"venadix.mosaic-tiles", "Winter Mosaic Tiles", "Tessellate a panel with alternating triangular glass tiles.",
                {1,0,0}, {6,0,0}, "1b4e87aed8a7e8346512ed3902418aa39a3b683df85f5e7f8fb6974acc8d0852", true, {124,198,217}},
        Package{"venadix.density-map", "Winter Density Map", "Locate the most crowded region at three grid sizes.",
                {1,0,0}, {6,0,0}, "d730ddfd65555a99eb6900c5bdda4002109f318bbdb3a2d63d50b1b2d124fed5", true, {124,198,217}},
        Package{"venadix.gap-finder", "Winter Gap Finder", "Measure the widest horizontal gap between object centres.",
                {1,0,0}, {6,0,0}, "e67a2ad16e07ec92274e69bfa6b3ecffd0f6bcc88e4e4c04a5b9db821acdbe63", true, {124,198,217}},
        Package{"venadix.group-inspector", "Winter Group Inspector", "Rank groups by membership and select their objects.",
                {1,0,0}, {6,0,0}, "083889406f93edafda6283a17c3f8ede98e9239640afac20868d8db11893ffc2", true, {124,198,217}},
        Package{"venadix.layer-ledger", "Winter Layer Ledger", "Rank editor layers by load including secondary assignments.",
                {1,0,0}, {6,0,0}, "9bb0212dd28db9a05c2f8c2aa3155db4ec4c1d73e95643d4e5fd09781b43167a", true, {124,198,217}},
        Package{"venadix.grid-check", "Winter Grid Check", "Find centres off the selected grid relative to your first anchor.",
                {1,0,0}, {6,0,0}, "fe30f145525dcabc64104fbb2fb0772c04b5ac1e5c5650c7f0589d824267fd7a", true, {124,198,217}},
        Package{"venadix.overlap-finder", "Winter Overlap Finder", "Find stacked objects sharing type, pose, scale and editor layers.",
                {1,0,0}, {6,0,0}, "55f0304cd3c1ef1eff6e9a26641e8e9e04fc9ba2c05dc41650c18f21ea34d032", true, {124,198,217}},
        Package{"venadix.rotation-meter", "Winter Rotation Meter", "Find rotations outside the chosen angular increments.",
                {1,0,0}, {6,0,0}, "a982da4eb74eaf08bea21011b4eec3b0c85b3c1acbb2b8c9c9bdb168e3de263a", true, {124,198,217}},
        Package{"venadix.winter-loader", "Winter Loader", "Find community mods in the Geode Index, import files and use 54 bundled WMOD packs.",
                {1,0,0}, {6,0,0}, "aeb0047fc93d873c33b6999eb688e0650444c3d1d6c062cdc30fce8f9e8498b9", true, {130,210,239}}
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
#ifdef GEODE_IS_WINDOWS
        static const bool underWine = utils::platform::isWine();
        if (i == jukebox && !underWine) return {"Proton / Android", {}};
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

    std::string install(size_t i, bool updatesOnly) {
        auto const& p = packages[i];
        auto before = scan();
        if (updatesOnly && before.disk[i].path.empty()) return "Package is no longer installed.";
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

    std::string installGroup(size_t row, bool updatesOnly = false) {
        auto planned=groupAction(row,scan());
        if(!planned.available())return planned.text;
        for(auto i:group(row)) {
            if(!actionFor(i,scan()).available())continue;
            auto error=install(i, updatesOnly);
            if(!error.empty())return std::string(packages[i].title)+": "+error;
        }
        return {};
    }

    class CatalogPopup final : public Popup {
        std::array<CCMenuItemSpriteExtra*, rows> buttons{};
        std::array<CCLabelBMFont*, rows> statuses{};
        CCLabelBMFont* footer = nullptr;
        CCMenuItemSpriteExtra* bulkButton = nullptr;
        CCMenuItemSpriteExtra* updatesButton = nullptr;
        bool updatesOnly = false;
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
            updatesButton = CCMenuItemSpriteExtra::create(ButtonSprite::create("Update installed", .44f),
                this, menu_selector(CatalogPopup::onUpdateInstalled));
            updatesButton->setPosition({62.f, 44.f});
            m_buttonMenu->addChild(updatesButton);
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

        void onInstallAll(CCObject*) { startBulk(false); }
        void onUpdateInstalled(CCObject*) { startBulk(true); }

        void startBulk(bool onlyInstalled) {
            if (!bulkButton->isEnabled()) return;
            updatesOnly = onlyInstalled;
            updatesButton->setEnabled(false);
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
                auto inventory = scan();
                if (updatesOnly && inventory.readable && inventory.disk[i].path.empty()) return;
                if (updatesOnly && i == monsters && inventory.disk[decorator].path.empty()) {
                    skipped += "\nMonster Maker - install Auto Decorator first";
                    return;
                }
                auto action = groupAction(i, inventory);
                if (!action.available()) {
                    std::string_view reason = action.text;
                    if (reason == "Restart game") restartPending = true;
                    else if (reason != "Installed" && reason != "Newer installed" &&
                             reason != "Proton / Android" && reason != "ARM64 only")
                        skipped += fmt::format("\n{} - {}", packages[i].title, reason);
                    return;
                }
                if (usesJukebox(i) && needsJukebox()) { jukeboxPending=true; return; }
                auto error = installGroup(i, updatesOnly);
                if (error.empty()) ++changedRows;
                else skipped += "\n" + error;
                return;
            }
            unschedule(schedule_selector(CatalogPopup::nextInstall));
            bulkButton->setEnabled(true);
            updatesButton->setEnabled(true);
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
            updatesButton->setEnabled(false);
            bulkButton->setEnabled(false);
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
