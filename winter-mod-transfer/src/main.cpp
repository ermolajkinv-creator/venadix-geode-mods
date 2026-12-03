#include "transfer.hpp"
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/file.hpp>

using namespace geode::prelude;
namespace {
class TransferPopup : public Popup {
    static constexpr size_t pageSize = 4;
    std::shared_ptr<transfer::Plan> plan;
    size_t page = 0;
    bool busy = false;
    CCLabelBMFont *titleLine, *hint, *pageLabel;
    CCLabelBMFont* names[pageSize];
    CCLabelBMFont* states[pageSize];
    CCMenuItemSpriteExtra *installButton, *prevButton, *nextButton;
    async::TaskHolder<file::PickResult> picker;
    async::TaskHolder<transfer::Message> exporter;
    async::TaskHolder<std::shared_ptr<transfer::Plan>> inspector;
    async::TaskHolder<transfer::Installed> installer;

    CCLabelBMFont* label(float x, float y, bool left = false) {
        auto item = CCLabelBMFont::create("", "bigFont.fnt");
        if (left) item->setAnchorPoint({0, .5f});
        item->setPosition({x,y});
        m_mainLayer->addChild(item);
        return item;
    }
    void text(CCLabelBMFont* line, std::string const& msg, float width, float scale) {
        line->setString(msg.c_str());
        line->limitLabelWidth(width, scale, .12f);
    }
    CCMenuItemSpriteExtra* button(char const* name, float x, float y, SEL_MenuHandler action) {
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create(name, .53f), this, action);
        item->setPosition({x,y});
        m_buttonMenu->addChild(item);
        return item;
    }
    void message(std::string const& one, std::string const& two = {}) {
        text(titleLine, one, 338, .55f);
        text(hint, two, 340, .39f);
    }
    void render() {
        auto count = plan ? plan->rows.size() : 0;
        auto pages = (count + pageSize - 1) / pageSize;
        page = pages ? std::min(page, pages - 1) : 0;
        for (size_t i = 0; i < pageSize; ++i) {
            auto pos = page*pageSize + i;
            auto row = pos < count ? &plan->rows[pos] : nullptr;
            text(names[i], row ? row->label : "", 172, .39f);
            text(states[i], row ? row->ready() ? (row->off ? "Ready (disabled)" : "Ready") : row->reason : "", 150, .37f);
            states[i]->setColor(row && row->ready() ? ccColor3B{155,244,171} : ccColor3B{208,204,194});
        }
        text(pageLabel, pages ? fmt::format("{} / {}", page+1, pages) : "", 42, .39f);
        prevButton->setVisible(page > 0);
        nextButton->setVisible(page+1 < pages);
        installButton->setVisible(plan && plan->readyCount() && !busy);
    }
    void prev(CCObject*) { if (!busy && page) { --page; render(); } }
    void next(CCObject*) { if (!busy) { ++page; render(); } }
    void choose(bool exporting) {
        if (busy) return;
        busy = true;
        render();
        message(exporting ? "Choose an export folder" : "Choose the backup ZIP");
        file::FilePickOptions options;
        if (!exporting) options.filters.push_back({"Winter Mods ZIP", {"*.zip"}});
        picker.spawn(file::pick(exporting ? file::PickMode::OpenFolder : file::PickMode::OpenFile, std::move(options)),
            [this, exporting](file::PickResult result) {
                if (!result || !result.unwrap()) {
                    busy = false;
                    message(result ? "Cancelled" : "Could not open picker", result ? "" : result.unwrapErr());
                    render();
                    return;
                }
                std::filesystem::path path(result.unwrap()->native());
                auto device = transfer::snapshot();
                plan.reset();
                page = 0;
                render();
                if (exporting) {
                    message("Packing your mods...", "Large backups can take a moment.");
                    exporter.spawn(async::runtime().spawnBlocking<transfer::Message>(
                        [device = std::move(device), path] { return transfer::exportTo(device, path); }),
                        [this](transfer::Message r) { busy = false; message(r.text, r.detail); render(); });
                } else {
                    message("Checking packages...", "Checking this device, versions and dependencies.");
                    inspector.spawn(async::runtime().spawnBlocking<std::shared_ptr<transfer::Plan>>(
                        [device = std::move(device), path] { return transfer::preview(device, path); }),
                        [this](std::shared_ptr<transfer::Plan> checked) {
                            busy = false;
                            plan = std::move(checked);
                            if (plan->error.empty()) {
                                message(fmt::format("{} of {} ready to install", plan->readyCount(), plan->rows.size()),
                                        "Only install backups from a source you trust.");
                            } else message("Cannot import ZIP", plan->error);
                            render();
                        });
                }
            });
    }
    void onExport(CCObject*) { choose(true); }
    void onImport(CCObject*) { choose(false); }
    void onInstall(CCObject*) {
        if (busy || !plan || !plan->readyCount()) return;
        busy = true;
        render();
        message("Installing mods...");
        installer.spawn(async::runtime().spawnBlocking<transfer::Installed>(
            [device = transfer::snapshot(), checked = plan] { return transfer::install(device, *checked); }),
            [this](transfer::Installed r) {
                auto loader = Loader::get()->getInstalledMod("geode.loader");
                if (loader && !r.state.empty()) {
                    // An absent Geode flag means enabled. Write false explicitly for
                    // newly imported disabled mods, even when the key is absent.
                    auto& flags = loader->getSaveContainer();
                    for (auto const& [id, off] : r.state) flags["should-load-" + id] = !off;
                    if (loader->saveData().isErr()) r.msg.detail = "Check enabled mods after restarting.";
                }
                busy = false;
                message(r.msg.text, r.msg.detail);
                render();
            });
    }
    void onClose(CCObject* sender) override {
        if (!busy) Popup::onClose(sender);
    }
    bool setup() {
        if (!Popup::init(360, 221, "GJ_square05.png")) return false;
        setTitle("Winter Mod Transfer", "goldFont.fnt", .78f);
        button("Export ZIP", 112, 166, menu_selector(TransferPopup::onExport));
        button("Import ZIP", 248, 166, menu_selector(TransferPopup::onImport));
        titleLine = label(180, 139);
        hint = label(180, 123);
        for (size_t i = 0; i < pageSize; ++i) {
            names[i] = label(17, 103-i*16, true);
            states[i] = label(195, 103-i*16, true);
        }
        prevButton = button("<", 44, 26, menu_selector(TransferPopup::prev));
        pageLabel = label(88, 26);
        nextButton = button(">", 132, 26, menu_selector(TransferPopup::next));
        installButton = button("Install", 273, 26, menu_selector(TransferPopup::onInstall));
        message("Move mods between devices", "Export here, send the ZIP, then import it on your other device.");
        render();
        return true;
    }
public:
    static void open() {
        auto popup = new TransferPopup;
        if (!popup->setup()) { delete popup; return; }
        popup->autorelease();
        popup->show();
    }
};
}
$on_mod(Loaded) {
    ButtonSettingPressedEventV3(Mod::get(), "transfer").listen([](auto) { TransferPopup::open(); }).leak();
}
