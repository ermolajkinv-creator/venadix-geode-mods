#include "export.hpp"
#include <asp/fs/std.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/cocos/robtop/xml/DS_Dictionary.h>
#include <cstdlib>
#include <memory>

using namespace geode::prelude;
namespace fs = std::filesystem;

namespace {
fs::path exportsDir() {
    return fs::path(Mod::get()->getSaveDir().native()) / "exports";
}

#ifdef GEODE_IS_ANDROID
fs::path downloadsDir() {
    auto root = std::getenv("EXTERNAL_STORAGE");
    return fs::path(root && *root ? root : "/sdcard") / "Download";
}
#endif

enum class Destination { file, folder, exports };

class ExportPopup : public Popup {
    std::shared_ptr<std::string const> data;
    std::string stem;
    CCLabelBMFont* status = nullptr;
    async::TaskHolder<file::PickResult> picker;
    async::TaskHolder<wintergmd::Output> writer;
    bool busy = false;

    void message(std::string const& text) {
        status->setString(text.c_str());
        status->limitLabelWidth(300.f, .42f, .20f);
    }

    void write(fs::path path, Destination destination) {
        busy = true;
        message("Saving...");
        writer.spawn(async::runtime().spawnBlocking<wintergmd::Output>(
            [path = std::move(path), destination, name = stem, bytes = data] {
                if (destination == Destination::file) return wintergmd::saveAs(path, *bytes);
                if (destination == Destination::exports) return wintergmd::quickSave(path, name, *bytes);
                // The user selected an existing folder. Do not silently create a path
                // if the Android picker returned an unavailable storage location.
                std::error_code ec;
                if (!path.is_absolute() || !fs::is_directory(path, ec))
                    return wintergmd::Output{{}, "Folder unavailable. Try Quick save."};
                return wintergmd::saveNew(path / wintergmd::utf8Path(name + ".gmd"), *bytes, true);
            }), [this](wintergmd::Output result) {
                busy = false;
                if (!result.error.empty()) { message(result.error); return; }
                message("Saved " + std::to_string(data->size()) + " bytes: " +
                    asp::fs::Path::fromStdPath(result.path.filename()).string());
            });
    }

    void onSaveAs(CCObject*) {
        if (busy) return;
        busy = true;
        message("Choose a destination.");
        file::FilePickOptions options;
#ifdef GEODE_IS_ANDROID
        options.defaultPath = asp::fs::Path::fromStdPath(downloadsDir());
        constexpr auto mode = file::PickMode::OpenFolder;
        constexpr auto destination = Destination::folder;
#else
        options.defaultPath = asp::fs::Path::fromStdPath(wintergmd::utf8Path(stem + ".gmd"));
        options.filters.push_back({"Geometry Dash level", {"*.gmd"}});
        constexpr auto mode = file::PickMode::SaveFile;
        constexpr auto destination = Destination::file;
#endif
        picker.spawn(file::pick(mode, std::move(options)),
            [this](file::PickResult result) {
                busy = false;
                if (!result) { message("Picker unavailable. Try Quick save."); return; }
                if (!result.unwrap()) { message("Save cancelled."); return; }
                write(fs::path(result.unwrap()->native()), destination);
            });
    }

    void onQuickSave(CCObject*) {
        if (!busy) write(exportsDir(), Destination::exports);
    }

#ifdef GEODE_IS_ANDROID
    void onDownloads(CCObject*) {
        if (!busy) write(downloadsDir(), Destination::folder);
    }
#endif

    void onOpen(CCObject*) {
        if (busy) return;
        auto dir = exportsDir();
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec || !file::openFolder(asp::fs::Path::fromStdPath(dir)))
            message("Could not open exports. Choose another destination.");
    }

    void addButton(char const* title, float x, float y, SEL_MenuHandler action) {
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create(title, .55f), this, action);
        item->setPosition({x, y});
        m_buttonMenu->addChild(item);
    }

    bool setup(std::string name, std::string bytes) {
        if (!Popup::init(322.f, 173.f, "GJ_square05.png")) return false;
        stem = std::move(name);
        data = std::make_shared<std::string const>(std::move(bytes));
        setTitle("Export level", "goldFont.fnt", .8f);
        auto filename = CCLabelBMFont::create((stem + ".gmd").c_str(), "bigFont.fnt");
        filename->setPosition({161, 122});
        filename->limitLabelWidth(290.f, .60f, .22f);
        m_mainLayer->addChild(filename);
#ifdef GEODE_IS_ANDROID
        addButton("Downloads", 65, 87, menu_selector(ExportPopup::onDownloads));
        addButton("Folder...", 163, 87, menu_selector(ExportPopup::onSaveAs));
        addButton("Quick save", 257, 87, menu_selector(ExportPopup::onQuickSave));
#else
        addButton("Save as...", 99, 87, menu_selector(ExportPopup::onSaveAs));
        addButton("Quick save", 220, 87, menu_selector(ExportPopup::onQuickSave));
#endif
        status = CCLabelBMFont::create("", "bigFont.fnt");
        status->setPosition({161, 57});
        m_mainLayer->addChild(status);
        message(fmt::format("{} bytes ready to export", data->size()));
        addButton("Open exports", 161, 28, menu_selector(ExportPopup::onOpen));
        return true;
    }

    void onExit() override {
        picker.cancel();
        writer.cancel();
        Popup::onExit();
    }

public:
    static void open(GJGameLevel* level, bool online) {
        if (!level) return;
        if (online && level->m_levelString.empty() && level->m_levelID.value() > 0) {
            auto cached = GameLevelManager::sharedState()->getSavedLevel(level);
            if (cached && cached->m_levelID.value() == level->m_levelID.value() &&
                cached->m_levelVersion >= level->m_levelVersion && !cached->m_levelString.empty())
                level = cached;
        }
        DS_Dictionary dictionary;
        auto bytes = wintergmd::serialize(*level, dictionary);
        if (bytes.empty()) {
            FLAlertLayer::create("Export level",
                online ? "Download the level in Geometry Dash first, then tap GMD again."
                       : "Save the level in the editor first, then tap GMD again.", "OK")->show();
            return;
        }
        auto popup = new ExportPopup;
        auto stem = wintergmd::fileStem(level->m_levelName, level->m_levelID.value());
        if (Mod::get()->getSettingValue<bool>("versioned-names") && level->m_levelVersion > 0)
            stem += fmt::format(" - v{}", static_cast<int>(level->m_levelVersion));
        if (popup->setup(std::move(stem), std::move(bytes))) {
            popup->autorelease();
            popup->show();
        } else delete popup;
    }
};

void addExportButton(CCLayer* layer, char const* menuID, SEL_MenuHandler action) {
    auto menu = typeinfo_cast<CCMenu*>(layer->getChildByID(menuID));
    if (!menu || !menu->getLayout()) {
        auto size = CCDirector::get()->getWinSize();
        menu = CCMenu::create();
        menu->setID("export-menu"_spr);
        menu->setPosition({47.f, size.height - 70.f});
        layer->addChild(menu, 10);
    }
    auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create("GMD", .50f), layer, action);
    item->setID("export"_spr);
    menu->addChild(item);
    if (menu->getLayout()) menu->updateLayout();
}
}

class $modify(WinterGmdCreated, EditLevelLayer) {
    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;
        addExportButton(this, "description-menu", menu_selector(WinterGmdCreated::onExport));
        return true;
    }
    void onExport(CCObject*) { ExportPopup::open(m_level, false); }
};

class $modify(WinterGmdDownloaded, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        addExportButton(this, "left-side-menu", menu_selector(WinterGmdDownloaded::onExport));
        return true;
    }
    void onExport(CCObject*) { ExportPopup::open(m_level, true); }
};
