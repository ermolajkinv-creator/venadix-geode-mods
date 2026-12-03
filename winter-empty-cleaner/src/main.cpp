#include "empty.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/LevelBrowserLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/base64.hpp>
#include <chrono>

using namespace geode::prelude;

namespace {
bool isEmptyDraft(GJGameLevel* level, int folder) {
    if (level->m_levelType != GJLevelType::Editor || level->m_isUploaded ||
        level->m_levelID.value() > 0 || level->m_levelFavorited || level->m_levelNotDownloaded ||
        level->m_objectCount.value() != 0 || (folder > 0 && level->m_levelFolder != folder))
        return false;
    auto const& data = level->m_levelString;
    if (data.empty()) {
        // Missing data in a copy or previously built level is ambiguous.
        auto const& stats = level->m_buildStats;
        return level->m_originalLevel.value() == 0 && !level->m_workingTime &&
            !level->m_workingTime2 && !stats.m_objectsCreated && !stats.m_objectsPasted &&
            !stats.m_objectsDeleted && level->m_autoBackupID.empty();
    }
    if (data.size() > 2 * cleaner::maxHeader) return false;
    if (data.front() == 'k' || data.front() == ';') return cleaner::emptyLayout(data);
    if (!cleaner::validBase64(data)) return false;
    auto variant = data.find_first_of("+/") == data.npos ?
        base64::Base64Variant::Url : base64::Base64Variant::Normal;
    auto bytes = base64::decode(data, variant);
    return bytes && cleaner::emptyCompressed(bytes.unwrap());
}

class CleanerPopup : public Popup {
    struct Row {
        Ref<GJGameLevel> level;
        size_t ordinal;
        bool selected = false;
    };
    static constexpr size_t perPage = 4;
    WeakRef<LevelBrowserLayer> browser;
    std::vector<Ref<GJGameLevel>> snapshot;
    std::vector<Row> rows;
    size_t cursor = 0, page = 0, selected = 0;
    int folder = 0;
    CCMenu* controls = nullptr;
    CCNode* captions = nullptr;

    void label(std::string const& text, float x, float y, float scale) {
        auto node = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        node->limitLabelWidth(300, scale, .22f);
        node->setPosition({x, y});
        captions->addChild(node);
    }

    void button(std::string const& text, float x, float y, int width, SEL_MenuHandler action,
                char const* bg = "GJ_button_01.png", int tag = 0) {
        auto sprite = ButtonSprite::create(text.c_str(), width, true, "bigFont.fnt", bg, 23.f, .45f);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, action);
        item->setPosition({x, y});
        controls->addChild(item, 1, tag);
    }

    void drawRows() {
        controls->removeAllChildrenWithCleanup(true);
        captions->removeAllChildrenWithCleanup(true);
        if (cursor < snapshot.size()) {
            label(fmt::format("Scanning {}/{}", cursor, snapshot.size()), 165, 115, .50f);
            return;
        }
        if (rows.empty()) {
            label("No empty drafts found", 165, 118, .60f);
            label(folder ? fmt::format("Folder {}", folder) : "All local folders", 165, 90, .43f);
            return;
        }
        auto pages = (rows.size() + perPage - 1) / perPage;
        label(fmt::format("{} selected / {} empty  -  page {}/{}", selected, rows.size(), page + 1, pages), 165, 186, .45f);
        for (size_t i = page * perPage; i < std::min(rows.size(), (page + 1) * perPage); ++i) {
            auto const& row = rows[i];
            auto const& name = row.level->m_levelName;
            auto title = fmt::format("{} #{}  {}  [F{}]", row.selected ? "[x]" : "[ ]",
                row.ordinal, name.empty() ? "Untitled" : name, row.level->m_levelFolder);
            button(title, 165, 157.f - 27.f * (i % perPage), 269, menu_selector(CleanerPopup::toggle),
                row.selected ? "GJ_button_01.png" : "GJ_button_04.png", static_cast<int>(i));
        }
        if (page) button("<", 31, 31, 28, menu_selector(CleanerPopup::previous));
        button(selected == rows.size() ? "Clear" : "Select all", 98, 31, 74, menu_selector(CleanerPopup::toggleAll));
        if (selected) button("Delete", 208, 31, 80, menu_selector(CleanerPopup::confirm), "GJ_button_06.png");
        if (page + 1 < pages) button(">", 299, 31, 28, menu_selector(CleanerPopup::next));
    }

    void scan(float) {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(4);
        while (cursor < snapshot.size()) {
            auto const& level = snapshot[cursor++];
            if (isEmptyDraft(level, folder)) rows.push_back({level, cursor});
            if (std::chrono::steady_clock::now() >= deadline) break;
        }
        if (cursor == snapshot.size()) unschedule(schedule_selector(CleanerPopup::scan));
        drawRows();
    }

    void toggle(CCObject* sender) {
        auto& row = rows.at(static_cast<CCNode*>(sender)->getTag());
        row.selected = !row.selected;
        if (row.selected) ++selected;
        else --selected;
        drawRows();
    }
    void toggleAll(CCObject*) {
        bool select = selected != rows.size();
        for (auto& row : rows) row.selected = select;
        selected = select ? rows.size() : 0;
        drawRows();
    }
    void previous(CCObject*) { if (page) --page; drawRows(); }
    void next(CCObject*) { if ((page + 1) * perPage < rows.size()) ++page; drawRows(); }

    void removeSelected() {
        auto layer = browser.lock();
        auto manager = LocalLevelManager::get();
        if (!layer || !isRunning() || !layer->isRunning()) return;
        if (manager->m_isSaving.load()) {
            FLAlertLayer::create("Empty drafts", "The game is saving. Try again in a moment.", "OK")->show();
            return;
        }
        auto levels = manager->m_localLevels;
        size_t deleted = 0;
        for (auto const& row : rows) {
            auto* level = row.level.data();
            if (row.selected && levels->containsObject(level) && isEmptyDraft(level, folder)) {
                GameLevelManager::sharedState()->deleteLevel(level);
                if (!levels->containsObject(level)) ++deleted;
            }
        }
        auto message = fmt::format("Removed {} of {} selected drafts.", deleted, selected);
        if (deleted) {
            if (!manager->save(false)) message += " The game could not confirm the save.";
            layer->m_searchObject->m_page = 0;
            layer->loadPage(layer->m_searchObject);
        }
        onClose(nullptr);
        FLAlertLayer::create("Empty drafts", message, "OK")->show();
    }
    void confirm(CCObject*) {
        if (!selected) return;
        createQuickPopup("Delete empty drafts?", fmt::format("Delete {} selected local draft(s)?", selected),
            "Cancel", "Delete", [self = WeakRef<CleanerPopup>(this)](auto*, bool accepted) {
                if (auto popup = self.lock(); accepted && popup) popup->removeSelected();
            });
    }
    bool setup(LevelBrowserLayer* owner) {
        if (!Popup::init(330, 228)) return false;
        browser = owner;
        folder = owner->m_searchObject->m_folder;
        setTitle("Empty drafts");
        captions = CCNode::create();
        m_mainLayer->addChild(captions, 4);
        controls = CCMenu::create();
        controls->setPosition({0, 0});
        m_mainLayer->addChild(controls, 5);
        auto all = LocalLevelManager::get()->m_localLevels;
        if (all) for (auto* level : CCArrayExt<GJGameLevel*>(all)) snapshot.emplace_back(level);
        drawRows();
        if (!snapshot.empty()) schedule(schedule_selector(CleanerPopup::scan));
        return true;
    }
public:
    static void open(LevelBrowserLayer* owner) {
        auto popup = new CleanerPopup;
        if (!popup->setup(owner)) { delete popup; return; }
        popup->autorelease();
        popup->show();
    }
};
}

class $modify(WinterEmptyBrowser, LevelBrowserLayer) {
    bool init(GJSearchObject* search) {
        if (!LevelBrowserLayer::init(search)) return false;
        if (!search || search->m_searchType != SearchType::MyLevels) return true;
        auto menu = CCMenu::create();
        auto size = CCDirector::get()->getWinSize();
        menu->setPosition({79, size.height - 20});
        menu->setID("cleaner-menu"_spr);
        auto sprite = ButtonSprite::create("Clean", .55f);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(WinterEmptyBrowser::onClean));
        item->setID("clean-empty-levels"_spr);
        menu->addChild(item);
        addChild(menu, 10);
        return true;
    }
    void onClean(CCObject*) { CleanerPopup::open(this); }
};
