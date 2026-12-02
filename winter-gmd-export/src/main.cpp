#include "export.hpp"
#include <asp/fs/std.hpp>
#include <Geode/Geode.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/cocos/robtop/xml/DS_Dictionary.h>
#include <memory>

using namespace geode::prelude;
namespace fs = std::filesystem;

namespace {
fs::path exportsDir() {
    return fs::path(Mod::get()->getSaveDir().native()) / "exports";
}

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

    void write(fs::path path, bool quick) {
        busy = true;
        message("Saving...");
        writer.spawn(async::runtime().spawnBlocking<wintergmd::Output>(
            [path = std::move(path), quick, name = stem, bytes = data] {
                return quick ? wintergmd::quickSave(path, name, *bytes)
                             : wintergmd::saveAs(path, *bytes);
            }), [this, quick](wintergmd::Output result) {
                busy = false;
                if (!result.error.empty()) { message(result.error); return; }
                message((quick ? "Saved to exports: " : "Saved: ") +
                    asp::fs::Path::fromStdPath(result.path.filename()).string());
            });
    }

    void onSaveAs(CCObject*) {
        if (busy) return;
        busy = true;
        message("Choose a destination.");
        file::FilePickOptions options;
        options.defaultPath = asp::fs::Path::fromStdPath(wintergmd::utf8Path(stem + ".gmd"));
        options.filters.push_back({"Geometry Dash level", {"*.gmd"}});
        picker.spawn(file::pick(file::PickMode::SaveFile, std::move(options)),
            [this](file::PickResult result) {
                busy = false;
                if (!result) { message("No file selected. Try again or use Quick save."); return; }
                if (!result.unwrap()) { message("Save cancelled."); return; }
                write(fs::path(result.unwrap()->native()), false);
            });
    }

    void onQuickSave(CCObject*) {
        if (!busy) write(exportsDir(), true);
    }

    void onOpen(CCObject*) {
        if (busy) return;
        auto dir = exportsDir();
        std::error_code ec;
        fs::create_directories(dir, ec);
        if (ec || !file::openFolder(asp::fs::Path::fromStdPath(dir)))
            message("Folder unavailable. Use Save as to choose Downloads.");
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
        addButton("Save as...", 99, 87, menu_selector(ExportPopup::onSaveAs));
        addButton("Quick save", 220, 87, menu_selector(ExportPopup::onQuickSave));
        status = CCLabelBMFont::create("", "bigFont.fnt");
        status->setPosition({161, 57});
        m_mainLayer->addChild(status);
        message("Choose where to save your level.");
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
        if (popup->setup(wintergmd::fileStem(level->m_levelName, level->m_levelID.value()), std::move(bytes))) {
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
