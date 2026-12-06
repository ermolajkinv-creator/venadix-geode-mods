#pragma once
#include "menu.hpp"
#include "report.hpp"
#include <Geode/utils/general.hpp>
#include <unordered_set>

namespace winter::workshop {
class ReportPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    Ref<CCArray> matches;
    Analyzer const* analyzer = nullptr;
    int mode = 0;
    bool selection = false;
    std::string report;
    CCLabelBMFont* result = nullptr;
    ButtonSprite *scopeButton = nullptr, *modeButton = nullptr;
    CCMenuItemSpriteExtra* selectButton = nullptr;

    void refresh() {
        auto ed = editor.lock();
        if (!ed || !ed->m_editorUI)
            return;
        auto objects = selection ? ed->m_editorUI->getSelectedObjects() : ed->getAllObjects();
        std::vector<Record> rows;
        std::vector<GameObject*> corresponding;
        if (objects) {
            rows.reserve(objects->count());
            corresponding.reserve(objects->count());
            for (auto obj : CCArrayExt<GameObject*>(objects)) {
                auto p = obj->getPosition();
                // Ignore unusable coordinates before binning or quantising malformed level data.
                auto bounded = [](double v) { return std::isfinite(v) && std::abs(v) < 1.e9; };
                if (!bounded(p.x) || !bounded(p.y) || !bounded(obj->getRotation()) ||
                    !bounded(obj->m_scaleX) || !bounded(obj->m_scaleY))
                    continue;
                Record r;
                r.x = p.x;
                r.y = p.y;
                r.angle = obj->getRotation();
                r.sx = obj->m_scaleX;
                r.sy = obj->m_scaleY;
                r.id = obj->m_objectID;
                r.layer = obj->m_editorLayer;
                r.secondary = obj->m_editorLayer2;
                r.zLayer = int(obj->getObjectZLayer());
                r.zOrder = obj->getObjectZOrder();
                r.flipX = obj->m_isFlipX;
                r.flipY = obj->m_isFlipY;
                r.trigger = obj->isTrigger();
                if (analyzer->groups)
                    for (int i = 0; i < obj->m_groupCount; ++i) {
                        int g = obj->getGroupID(i);
                        if (g > 0 && std::find(r.groups.begin(), r.groups.end(), g) == r.groups.end())
                            r.groups.push_back(g);
                    }
                rows.push_back(std::move(r));
                corresponding.push_back(obj);
            }
        }
        auto finding =
            rows.empty() ? Finding{"No objects in this scope.", {}} : analyzer->inspect(rows, mode);
        matches = CCArray::create();
        for (size_t index : finding.matches)
            matches->addObject(corresponding.at(index));
        auto scope = selection ? "Selection" : "Whole level";
        report = fmt::format("{} / {} / {}\n{}\n{} examined  |  {} matches", analyzer->title, scope,
                             analyzer->modes[mode], finding.summary, rows.size(), matches->count());
        result->setString(
            (finding.summary + fmt::format("\n{} examined  |  {} matches", rows.size(), matches->count()))
                .c_str());
        result->limitLabelWidth(300, .60f, .31f);
        scopeButton->setString(scope);
        modeButton->setString(analyzer->modes[mode]);
        selectButton->setEnabled(matches->count() > 0);
        selectButton->setOpacity(matches->count() ? 255 : 110);
    }
    void change(CCObject* sender) {
        if (static_cast<CCNode*>(sender)->getTag() == 0)
            selection = !selection;
        else
            mode = (mode + 1) % 3;
        refresh();
    }
    void copy(CCObject*) {
        bool ok = clipboard::write(report);
        Notification::create(ok ? "Report copied" : "Clipboard unavailable",
                             ok ? NotificationIcon::Success : NotificationIcon::Error)
            ->show();
    }
    void select(CCObject*) {
        auto ed = editor.lock();
        if (!ed || !ed->m_editorUI || !ed->getAllObjects())
            return;
        std::unordered_set<GameObject*> live;
        for (auto obj : CCArrayExt<GameObject*>(ed->getAllObjects()))
            live.insert(obj);
        auto picked = CCArray::create();
        for (auto obj : CCArrayExt<GameObject*>(matches.data())) {
            if (live.contains(obj) && !ed->isLayerLocked(obj->m_editorLayer) &&
                (!obj->m_editorLayer2 || !ed->isLayerLocked(obj->m_editorLayer2)))
                picked->addObject(obj);
        }
        if (!picked->count()) {
            Notification::create("Matches are locked or no longer present.", NotificationIcon::Info)->show();
            return;
        }
        auto ui = ed->m_editorUI;
        ui->deselectAll();
        ui->selectObjects(picked, true);
        ui->updateButtons();
        ui->updateObjectInfoLabel();
        auto msg = fmt::format("{} objects selected", picked->count());
        Notification::create(msg, NotificationIcon::Success)->show();
        onClose(nullptr);
    }

  public:
    static void open(LevelEditorLayer* ed, Analyzer const& tool) {
        if (!ed || !ed->m_editorUI)
            return;
        auto p = new ReportPopup;
        if (!p->init(326, 189)) {
            delete p;
            return;
        }
        p->autorelease();
        p->editor = ed;
        p->analyzer = &tool;
        p->setTitle(tool.title);
        auto picked = ed->m_editorUI->getSelectedObjects();
        p->selection = picked && picked->count() > 0;
        auto button = [&](char const* text, int tag, int x, int y, SEL_MenuHandler callback) {
            return pause_tools::button(p, p->m_buttonMenu, text, tag, x, y, callback);
        };
        p->scopeButton = static_cast<ButtonSprite*>(
            button("Whole level", 0, 89, 133, menu_selector(ReportPopup::change))->getNormalImage());
        p->modeButton = static_cast<ButtonSprite*>(
            button("Mode", 1, 234, 133, menu_selector(ReportPopup::change))->getNormalImage());
        p->result = CCLabelBMFont::create("", "chatFont.fnt");
        p->result->setPosition({163, 86});
        p->m_mainLayer->addChild(p->result);
        p->selectButton = button("Select matches", 0, 91, 31, menu_selector(ReportPopup::select));
        button("Copy report", 0, 236, 31, menu_selector(ReportPopup::copy));
        p->refresh();
        p->show();
    }
};
} // namespace winter::workshop
