#include "../../editor-layout/movement-popup.hpp"
#include "path.hpp"
#include "player.hpp"
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;
namespace winterdash {
class RoutePopup final : public wintertools::MovementPopup {
    std::vector<Step> steps{{2, 1, 1}};
    size_t page = 0;
    Mode mode = Mode::Keyframes;
    TextInput *x, *y, *seconds;
    ButtonSprite* modeLabel;
    CCLabelBMFont* stepLabel;
    CCDrawNode* route;
    bool read() {
        auto dx = number(x), dy = number(y), t = number(seconds);
        if (!dx || !dy || std::abs(*dx) > 100 || std::abs(*dy) > 100) {
            message("Use -100 to 100 blocks per axis.");
            return false;
        }
        if (!t || *t < .05 || *t > 60) {
            message("Use 0.05 to 60 seconds.");
            return false;
        }
        steps[page] = {*dx, *dy, *t};
        return true;
    }
    void display() {
        auto s = steps[page];
        x->setString(fmt::format("{:g}", s.dx));
        y->setString(fmt::format("{:g}", s.dy));
        seconds->setString(fmt::format("{:g}", s.seconds));
        stepLabel->setString(fmt::format("Step {} / {}", page + 1, steps.size()).c_str());
        modeLabel->setString(mode == Mode::Keyframes ? "Keyframes" : "Moves");
        message("Distances are relative to the previous point.");
        route->clear();
        std::vector<CCPoint> points{{0, 0}};
        float l = 0, r = 0, b = 0, t = 0;
        for (auto v : steps) {
            auto p = points.back() + CCPoint{float(v.dx), float(v.dy)};
            points.push_back(p);
            l = std::min(l, p.x);
            r = std::max(r, p.x);
            b = std::min(b, p.y);
            t = std::max(t, p.y);
        }
        auto scale = std::min(205.f / std::max(1.f, r - l), 27.f / std::max(1.f, t - b));
        auto at = [&](CCPoint p) {
            return CCPoint{150 + (p.x - (l + r) / 2) * scale, 157 + (p.y - (b + t) / 2) * scale};
        };
        for (size_t i = 1; i < points.size(); ++i)
            route->drawSegment(at(points[i - 1]), at(points[i]), 1, {.3f, .8f, 1, 1});
        for (size_t i = 0; i < points.size(); ++i)
            route->drawDot(at(points[i]), i == page + 1 ? 3.4f : 2.f,
                           i == page + 1 ? ccColor4F{1, .8f, .25f, 1} : ccColor4F{.7f, 1, 1, 1});
    }
    void previous(CCObject*) {
        if (read()) {
            if (page)
                --page;
            display();
        }
    }
    void next(CCObject*) {
        if (read()) {
            if (page + 1 < steps.size())
                ++page;
            display();
        }
    }
    void append(CCObject*) {
        if (!read())
            return;
        if (steps.size() >= 32) {
            message("Maximum 32 steps.");
            return;
        }
        steps.push_back(steps[page]);
        page = steps.size() - 1;
        display();
    }
    void remove(CCObject*) {
        if (steps.size() == 1) {
            message("Keep at least one step.");
            return;
        }
        steps.erase(steps.begin() + page);
        page = std::min(page, steps.size() - 1);
        display();
    }
    void toggle(CCObject*) {
        if (read()) {
            mode = mode == Mode::Moves ? Mode::Keyframes : Mode::Moves;
            display();
        }
    }
    void apply(CCObject*) {
        if (!read())
            return;
        auto ed = editor.lock();
        venadix::selection_edit::EditBatch batch(ed.data());
        if (auto error = batch.prepare(picked.data()); !error.empty()) {
            message(error);
            return;
        }
        auto orb = static_cast<GameObject*>(picked->firstObject());
        auto pos = orb->getPosition() + batch.fileShift;
        bool fresh = orb->m_groupCount < 10;
        int target = fresh ? batch.freeGroup() : batch.groupFor(picked.data());
        int start = batch.freeGroup(), launch = batch.freeGroup();
        if (!target || !start || !launch) {
            message("No free group for this orb.");
            return;
        }
        if (fresh) batch.changes->assignments.push_back({target, picked.data()});
        std::vector<int> timers;
        if (mode == Mode::Moves) {
            for (size_t i = 0; i < steps.size(); ++i) {
                auto id = batch.freeGroup();
                if (!id) {
                    message("No free group for all steps.");
                    return;
                }
                timers.push_back(id);
            }
        }
        int animation = std::max(1, ed->m_keyframeGroup);
        if (mode == Mode::Keyframes && ed->m_keyframeGroups)
            while (ed->m_keyframeGroups->objectForKey(animation))
                ++animation;
        auto path =
            generate({pos.x, pos.y}, steps, mode, batch.layer, target, start, animation, timers, launch);
        auto error = batch.commit(path.records, path.count);
        if (error.empty() && mode == Mode::Keyframes)
            ed->m_keyframeGroup = std::max(ed->m_keyframeGroup, animation + 1);
        complete(error, "Hold the dash orb to ride the path");
    }

  public:
    static void open(LevelEditorLayer* ed, GameObject* orb) {
        auto p = new RoutePopup;
        if (!p->init(300, 204, "GJ_square05.png")) {
            delete p;
            return;
        }
        p->autorelease();
        p->editor = ed;
        p->picked->addObject(orb);
        p->setTitle("WinterDashOrb");
        p->route = CCDrawNode::create();
        p->m_mainLayer->addChild(p->route);
        p->stepLabel = p->label("", 150, 130, .40f);
        p->button("<", 34, 82, 130, menu_selector(RoutePopup::previous));
        p->button(">", 34, 218, 130, menu_selector(RoutePopup::next));
        p->x = p->input("X blocks", "2", 63, 89);
        p->y = p->input("Y blocks", "1", 150, 89);
        p->seconds = p->input("Seconds", "1", 237, 89);
        p->modeLabel = p->button("Keyframes", 95, 62, 57, menu_selector(RoutePopup::toggle));
        p->button("Add step", 83, 151, 57, menu_selector(RoutePopup::append));
        p->button("Remove", 83, 238, 57, menu_selector(RoutePopup::remove));
        p->status = p->label("", 150, 36, .35f);
        p->button("Apply", 89, 150, 15, menu_selector(RoutePopup::apply));
        p->display();
        p->show();
    }
};
} // namespace winterdash
class $modify(WinterDashEditor, EditorUI) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorUI::init(ed))
            return false;
        wintertools::addButton(this, "venadix.winter-dash-orb/dash-menu", "Dash Orb",
                               menu_selector(WinterDashEditor::openPath));
        return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        if (auto n = getChildByID("dash-menu"_spr))
            n->setVisible(show);
    }
    void openPath(CCObject*) {
        auto o = wintertools::single(this);
        if (!o || (o->m_objectType != GameObjectType::DashRing &&
                   o->m_objectType != GameObjectType::GravityDashRing)) {
            Notification::create("Select one green or pink dash orb.", NotificationIcon::Info)->show();
            return;
        }
        winterdash::RoutePopup::open(m_editorLayer, o);
    }
};
