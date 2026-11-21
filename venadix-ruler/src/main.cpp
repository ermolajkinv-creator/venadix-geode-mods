#include "measurement.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/Notification.hpp>
#include <Geode/ui/Popup.hpp>

using namespace geode::prelude;

namespace {
    void drawBounds(CCDrawNode* ink, CCPoint low, CCPoint high, ccColor4F fill, ccColor4F edge) {
        if (high.x - low.x < .2f && high.y - low.y < .2f) {
            ink->drawDot(low, 1.2f, edge);
        } else if (high.x - low.x < .2f || high.y - low.y < .2f) {
            ink->drawSegment(low, high, .7f, edge);
        } else {
            CCPoint vertices[] = {low, {high.x, low.y}, high, {low.x, high.y}};
            ink->drawPolygon(vertices, 4, fill, .65f, edge);
        }
    }

    class RulerPopup final : public Popup {
        ruler::Selection selection;
        std::array<CCLabelBMFont*, 5> values{};
        ButtonSprite* unitButton = nullptr;
        bool blocks = true;

        CCLabelBMFont* label(std::string const& value, float x, float y, float scale, ccColor3B color) {
            auto* node = CCLabelBMFont::create(value.c_str(), "bigFont.fnt");
            node->setAnchorPoint({0, .5f});
            node->setPosition({x, y});
            node->setScale(scale);
            node->setColor(color);
            m_mainLayer->addChild(node, 2);
            return node;
        }

        void drawDiagram() {
            auto* ink = CCDrawNode::create();
            m_mainLayer->addChild(ink, 1);
            drawBounds(ink, {19, 54}, {166, 182}, {.07f,.10f,.15f,1}, {.21f,.29f,.35f,1});

            // Uniform scale keeps the distance line and the shape's proportions meaningful.
            auto bounds = selection.extent;
            double scale = std::min(114. / std::max(1., bounds.width()), 95. / std::max(1., bounds.height()));
            auto project = [&](ruler::Point p) -> CCPoint {
                auto center = bounds.center();
                return {static_cast<float>(95. + (p.x-center.x)*scale),
                        static_cast<float>(120. + (p.y-center.y)*scale)};
            };
            auto box = [&](ruler::Bounds b, ccColor4F fill, ccColor4F edge) {
                drawBounds(ink, project({b.left,b.bottom}), project({b.right,b.top}), fill, edge);
            };
            constexpr ccColor4F mint{.42f,.91f,.80f,1};
            if (selection.count <= selection.preview.size()) {
                for (size_t i = 0; i < selection.count; ++i)
                    box(selection.preview[i], {.15f,.37f,.38f,.85f}, mint);
            } else {
                box(bounds, {.15f,.37f,.38f,.85f}, mint);
            }
            if (selection.count == 2) {
                auto a = project(selection.preview[0].center()), b = project(selection.preview[1].center());
                constexpr ccColor4F amber{1,.76f,.30f,1};
                if (ccpDistance(a, b) > .1f) ink->drawSegment(a, b, .65f, amber);
                ink->drawDot(a, 2.1f, amber);
                ink->drawDot(b, 2.1f, amber);
            }
            label("X", 154, 63, .28f, {153,186,199});
            label("Y", 23, 173, .28f, {153,186,199});
        }

        void updateValues() {
            std::array<double, 5> data{selection.extent.width(), selection.extent.height()};
            if (selection.count == 2) {
                auto pair = ruler::measurePair(selection.preview[0], selection.preview[1]);
                data[2] = pair.centers;
                data[3] = pair.gapX;
                data[4] = pair.gapY;
            }
            for (size_t i = 0; i < values.size() && values[i]; ++i) {
                auto value = fmt::format("{:.2f}", ruler::displayLength(data[i], blocks));
                value.erase(value.find_last_not_of('0') + 1);
                if (value.back() == '.') value.pop_back();
                values[i]->setString(value.c_str());
                values[i]->limitLabelWidth(63.f, .47f, .16f);
            }
            unitButton->setString(blocks ? "Blocks" : "Units");
        }

        void onUnits(CCObject*) {
            blocks = !blocks;
            Mod::get()->setSavedValue("measure-in-blocks", blocks);
            updateValues();
        }

        bool setup(ruler::Selection const& measured) {
            if (!Popup::init(340, 235, "GJ_square05.png")) return false;
            selection = measured;
            blocks = Mod::get()->getSavedValue<bool>("measure-in-blocks", true);
            setTitle("Venadix Ruler", "goldFont.fnt", .72f, 17.f);
            label(fmt::format("{} selected", selection.count), 19, 196, .44f, {124,230,207});
            drawDiagram();
            constexpr std::array names{"Width", "Height", "Centers", "X gap", "Y gap"};
            size_t rows = selection.count == 2 ? names.size() : 2;
            for (size_t i = 0; i < rows; ++i) {
                float y = 166.f - i * 24.f;
                label(names[i], 181, y, .40f, {193,207,216});
                values[i] = label("", 319, y, .47f, i == 2 ? ccc3(255,201,95) : ccWHITE);
                values[i]->setAnchorPoint({1, .5f});
            }

            auto* hint = label(selection.count == 2 ? "Gaps are measured edge to edge."
                : "Select two objects to measure a gap.", 19, 28, .36f, {193,207,216});
            hint->limitLabelWidth(214.f, .36f, .24f);
            unitButton = ButtonSprite::create("Blocks", 73, 0, .52f, true);
            auto* toggle = CCMenuItemSpriteExtra::create(unitButton, this, menu_selector(RulerPopup::onUnits));
            toggle->setID("switch-units"_spr);
            toggle->setScale(.86f);
            toggle->setPosition({282, 28});
            m_buttonMenu->addChild(toggle);
            updateValues();
            return true;
        }

    public:
        static void open(ruler::Selection const& measured) {
            auto* popup = new RulerPopup;
            if (popup->setup(measured)) { popup->autorelease(); popup->show(); }
            else delete popup;
        }
    };
}

class $modify(VenadixRulerEditor, EditorUI) {
    struct Fields { bool uiVisible = true; };

    bool init(LevelEditorLayer* editor) {
        if (!EditorUI::init(editor)) return false;
        auto win = CCDirector::get()->getWinSize();
        auto* menu = CCMenu::create();
        menu->setID("ruler-menu"_spr);
        menu->setPosition({win.width - 111.f, win.height - 79.f});
        auto* item = CCMenuItemSpriteExtra::create(ButtonSprite::create("Ruler", .5f),
                                                   this, menu_selector(VenadixRulerEditor::onRuler));
        item->setID("open-ruler"_spr);
        item->setScale(.82f);
        menu->addChild(item);
        menu->setVisible(m_fields->uiVisible);
        addChild(menu, 2);
        return true;
    }

    void showUI(bool show) {
        EditorUI::showUI(show);
        m_fields->uiVisible = show;
        if (auto* menu = getChildByID("ruler-menu"_spr)) menu->setVisible(show);
    }

    void onRuler(CCObject*) {
        if (!m_editorLayer || m_isPaused || m_editorLayer->m_playbackMode != PlaybackMode::Not) return;
        auto* selected = getSelectedObjects();
        if (!selected || !selected->count()) {
            Notification::create("Select objects to measure", NotificationIcon::Info)->show();
            return;
        }
        ruler::Selection measured;
        for (auto* object : CCArrayExt<GameObject*>(selected)) {
            auto box = m_editorLayer->getObjectRect(object, false, false);
            if (!measured.include({box.getMinX(), box.getMinY(), box.getMaxX(), box.getMaxY()})) {
                Notification::create("Could not read the selection bounds", NotificationIcon::Warning)->show();
                return;
            }
        }
        RulerPopup::open(measured);
    }
};
