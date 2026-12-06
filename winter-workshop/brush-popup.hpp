#pragma once
#include "menu.hpp"
#include "drawing.hpp"
#include "../editor-layout/insert-paste.hpp"

namespace winter::workshop {
inline constexpr std::array palettes{"Glacier", "Ember", "Mint", "Violet"};
inline constexpr char const* tints[][3] = {{"-148a0.58a-0.18a1a1", "-162a0.27a0a1a1", "-140a0.6a-0.53a1a1"},
                                           {"15a0.82a-0.12a1a1", "42a0.55a0a1a1", "1a0.68a-0.51a1a1"},
                                           {"143a0.65a-0.16a1a1", "99a0.28a0a1a1", "159a0.59a-0.54a1a1"},
                                           {"-81a0.68a-0.14a1a1", "-41a0.41a0a1a1", "-103a0.7a-0.52a1a1"}};
inline constexpr unsigned colors[][3] = {{0x59B9DD, 0xC6FAFF, 0x376983},
                                         {0xE66B37, 0xFFE48A, 0x743B3D},
                                         {0x59D6A0, 0xD6FFB8, 0x367863},
                                         {0xB17ADA, 0xFFBDEC, 0x614577}};
using Paint = Drawing (*)(int);

class BrushPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    Ref<CCArray> anchors;
    Paint paint = nullptr;
    Drawing drawing;
    Axis axis;
    int amount = 1, palette = 0;
    bool flip = false;
    CCDrawNode* sketch = nullptr;
    CCLabelBMFont* status = nullptr;
    ButtonSprite *detailLabel = nullptr, *inkLabel = nullptr;
    void message(std::string const& s) {
        status->setString(s.c_str());
        status->limitLabelWidth(300, .55f, .29f);
    }
    void preview() {
        drawing = paint(std::array{4, 7, 10}[amount]);
        sketch->clear();
        double minX = axis.start.x, maxX = minX, minY = axis.start.y, maxY = minY;
        for (auto const& m : drawing.marks)
            for (auto p : {m.a, m.b}) {
                auto q = axis.project(p, flip);
                minX = std::min(minX, q.x);
                maxX = std::max(maxX, q.x);
                minY = std::min(minY, q.y);
                maxY = std::max(maxY, q.y);
            }
        double scale = std::min(280. / std::max(1., maxX - minX), 75. / std::max(1., maxY - minY));
        auto screen = [&](Point p) {
            auto q = axis.project(p, flip);
            return CCPoint{float(162 + (q.x - (minX + maxX) / 2) * scale),
                           float(132 + (q.y - (minY + maxY) / 2) * scale)};
        };
        for (auto const& m : drawing.marks) {
            unsigned rgb = colors[palette][m.ink];
            ccColor4F color{float(rgb >> 16 & 255) / 255, float(rgb >> 8 & 255) / 255, float(rgb & 255) / 255,
                            1};
            float r = std::max(.45f, float(m.width * axis.span() * scale / 2));
            if (m.round)
                sketch->drawDot(screen(m.a), r, color);
            else
                sketch->drawSegment(screen(m.a), screen(m.b), r, color);
        }
        detailLabel->setString(std::array{"Sparse", "Medium", "Fine"}[amount]);
        inkLabel->setString(palettes[palette]);
        message(fmt::format("{} pieces   /   {:.1f} blocks   /   one undo", drawing.marks.size(),
                            axis.span() / 30));
    }
    void change(CCObject* sender) {
        switch (static_cast<CCNode*>(sender)->getTag()) {
        case 0:
            amount = (amount + 1) % 3;
            break;
        case 1:
            palette = (palette + 1) % int(palettes.size());
            break;
        default:
            flip = !flip;
            break;
        }
        preview();
    }
    void place(CCObject*) {
        auto ed = editor.lock();
        if (!ed || !ed->m_editorUI)
            return;
        if (ed.data() != LevelEditorLayer::get() || ed->m_playbackMode != PlaybackMode::Not) {
            message("Stop playback first.");
            return;
        }
        short layer = std::max<short>(0, ed->m_currentLayer);
        if (ed->isLayerLocked(layer)) {
            message("Unlock the current layer.");
            return;
        }
        CCPoint shift{0, 0};
        if (anchors && anchors->count()) {
            auto live = ed->getAllObjects();
            for (auto obj : CCArrayExt<GameObject*>(anchors.data())) {
                if (!live || !live->containsObject(obj) || ed->isLayerLocked(obj->m_editorLayer) ||
                    (obj->m_editorLayer2 && ed->isLayerLocked(obj->m_editorLayer2))) {
                    message("An anchor is missing or locked.");
                    return;
                }
            }
            auto offset = venadix::selection_edit::fileOffset(
                static_cast<GameObject*>(anchors->firstObject()), ed.data());
            if (!offset) {
                message("Could not locate the anchors.");
                return;
            }
            shift = *offset;
        }
        std::array<CCSize, 2> frames{};
        for (int i = 0; i < 2; ++i) {
            auto name = ObjectToolbox::sharedState()->intKeyToFrame(i ? 1764 : 3638);
            auto f = name ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(name) : nullptr;
            if (!f || (frames[i] = f->getOriginalSize()).width <= 0 || frames[i].height <= 0) {
                message("Decoration sprite unavailable.");
                return;
            }
        }
        std::string records;
        for (auto const& m : drawing.marks) {
            auto a = axis.project(m.a, flip), b = axis.project(m.b, flip);
            double thick = std::max(.3, m.width * axis.span());
            double length = m.round ? thick : std::hypot(b.x - a.x, b.y - a.y);
            double angle = m.round ? 0 : -std::atan2(b.y - a.y, b.x - a.x) * 180 / std::numbers::pi;
            auto frame = frames[m.round ? 1 : 0];
            fmt::format_to(
                std::back_inserter(records),
                "1,{},2,{:.3f},3,{:.3f},6,{:.3f},20,{},24,-1,25,{},128,{:.4f},129,{:.4f},21,1011,41,1,43,{};",
                m.round ? 1764 : 3638, (a.x + b.x) / 2 + shift.x, (a.y + b.y) / 2 + shift.y, angle, layer,
                3 - m.ink, length / frame.width, thick / frame.height, tints[palette][m.ink]);
        }
        auto error = venadix::selection_edit::insertPaste(ed.data(), records, drawing.marks.size());
        if (!error.empty()) {
            message(error);
            return;
        }
        Mod::get()->setSavedValue("detail", amount);
        Mod::get()->setSavedValue("palette", palette);
        Notification::create("Drawing placed", NotificationIcon::Success)->show();
        onClose(nullptr);
    }

  public:
    static void open(LevelEditorLayer* ed, char const* title, Paint fn) {
        if (!ed || !ed->m_editorUI)
            return;
        auto picked = ed->m_editorUI->getSelectedObjects();
        unsigned count = picked ? picked->count() : 0;
        if (count > 2) {
            Notification::create("Select up to two anchors.", NotificationIcon::Info)->show();
            return;
        }
        Axis axis{{15, 15}, {375, 15}};
        if (count) {
            auto a = static_cast<GameObject*>(picked->firstObject())->getPosition();
            axis = {{a.x, a.y}, {a.x + 360, a.y}};
            if (count == 2) {
                auto b = static_cast<GameObject*>(picked->lastObject())->getPosition();
                axis.end = {b.x, b.y};
                if (std::tie(axis.end.x, axis.end.y) < std::tie(axis.start.x, axis.start.y))
                    std::swap(axis.start, axis.end);
            }
        }
        if (!axis.valid()) {
            Notification::create("Place anchors 1 to 64 blocks apart.", NotificationIcon::Info)->show();
            return;
        }
        auto p = new BrushPopup;
        if (!p->init(324, 210)) {
            delete p;
            return;
        }
        p->autorelease();
        p->editor = ed;
        p->axis = axis;
        p->paint = fn;
        if (count)
            p->anchors = CCArray::createWithArray(picked);
        p->amount = std::clamp(Mod::get()->getSavedValue<int>("detail", 1), 0, 2);
        p->palette = std::clamp(Mod::get()->getSavedValue<int>("palette", 0), 0, 3);
        p->setTitle(title);
        p->sketch = CCDrawNode::create();
        p->m_mainLayer->addChild(p->sketch);
        auto opt = [&](char const* t, int tag, int x) {
            auto button =
                pause_tools::button(p, p->m_buttonMenu, t, tag, x, 78, menu_selector(BrushPopup::change));
            return static_cast<ButtonSprite*>(button->getNormalImage());
        };
        p->detailLabel = opt("Medium", 0, 67);
        p->inkLabel = opt("Glacier", 1, 161);
        opt("Flip", 2, 254);
        p->status = CCLabelBMFont::create("", "chatFont.fnt");
        p->status->setPosition({162, 50});
        p->m_mainLayer->addChild(p->status);
        pause_tools::button(p, p->m_buttonMenu, "Place", 0, 162, 23, menu_selector(BrushPopup::place));
        p->preview();
        p->show();
    }
};
} // namespace winter::workshop
