#include "area.hpp"
#include "object-colours.hpp"
#include "../../editor-layout/editor-menu.hpp"
#include "../../editor-layout/selection-edit.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/ui/Notification.hpp>
#include <limits>

using namespace geode::prelude;
namespace winterrainbow {
using venadix::selection_edit::EditBatch;

Channels usedChannels(EditBatch const &batch) {
    Channels channels;
    if (auto actions = batch.ed->m_levelSettings->m_effectManager->getAllColorActions()) {
        for (auto a : CCArrayExt<ColorAction *>(actions)) {
            channels.reserve(a->m_colorID);
            channels.reserve(a->m_copyID);
        }
    }
    for (auto o : batch.live) {
        for (auto color : {o->m_baseColor, o->m_detailColor})
            if (color)
                channels.reserve(color->getColorMode());
        channels.reserve(o->m_targetColor);
        if (auto effect = typeinfo_cast<EffectGameObject *>(o)) {
            channels.reserve(effect->m_copyColorID);
            // Gradient, Pulse and shader triggers also use Target/Centre as colour inputs.
            // Reserve both on effects to include channels referenced before their first use.
            if (effect->m_objectID == 2903 || (effect->m_objectID == 1006 && !effect->m_pulseTargetType) ||
                (effect->m_objectID >= 2904 && effect->m_objectID <= 2920)) {
                channels.reserve(effect->m_targetGroupID);
                channels.reserve(effect->m_centerGroupID);
            }
        }
        if (auto area = typeinfo_cast<EnterEffectObject *>(o))
            channels.reserve(area->m_tintChannelID);
    }
    return channels;
}

struct Bounds {
    float left = INFINITY, right = -INFINITY, bottom = INFINITY, top = -INFINITY;
    void include(Point p) {
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        bottom = std::min(bottom, p.y);
        top = std::max(top, p.y);
    }
};

std::string insert(LevelEditorLayer *ed, CCArray *targets, Axis axis, Palette palette, bool sweep) {
    EditBatch batch(ed);
    if (auto error = batch.prepare(targets); !error.empty())
        return error;
    if (!ed->m_levelSettings || !ed->m_levelSettings->m_effectManager)
        return "Colour channels are unavailable.";
    Bounds bounds;
    std::vector<Point> points;
    for (auto obj : CCArrayExt<GameObject *>(targets)) {
        auto pos = obj->getPosition() + batch.fileShift;
        points.push_back({pos.x, pos.y});
        bounds.include(points.back());
    }
    auto bands = split(points, axis);
    if (bands.empty())
        return "Could not read the selection positions.";
    float width = bounds.right - bounds.left, height = bounds.top - bounds.bottom;
    float span = axis == Axis::Across ? width : height;
    if (!std::isfinite(span) || (sweep && double(span) + 420. > std::numeric_limits<int>::max()))
        return "The selection is too wide for one Move trigger.";
    Point center{(bounds.left + bounds.right) * .5f, (bounds.bottom + bounds.top) * .5f};
    float radius = std::clamp(span * .25f, 60.f, 210.f);
    if (sweep) {
        if (axis == Axis::Across)
            center.x = bounds.left - radius;
        else
            center.y = bounds.bottom - radius;
    }
    int length = sweep ? int(std::ceil(radius / 3)) : int(std::clamp(std::ceil(span / 3.f) + 20.f, 20.f, 30000.f));
    int centerGroup = batch.freeGroup();
    if (!centerGroup)
        return "No free group for the area centre.";
    AreaWriter writer(batch.layer);
    writer.anchor(center, centerGroup);
    auto channels = usedChannels(batch);
    std::map<unsigned, int> paletteChannels;
    auto paint = std::make_shared<ColourEdit>();
    paint->sweep = sweep;
    float y = std::max(0.f, bounds.bottom - 75.f);
    // Start the colour/tint bank at level start. Spread rows in Y for editing.
    for (size_t i = 0; i < bands.size(); ++i) {
        auto const &band = bands[i];
        auto row = CCArray::create();
        bool atCapacity = false;
        for (auto ix : band.members) {
            auto o = static_cast<GameObject *>(targets->objectAtIndex(ix));
            row->addObject(o);
            atCapacity |= o->m_groupCount >= 10;
        }
        int group = atCapacity ? batch.groupFor(row) : batch.freeGroup();
        if (!group)
            return "No free target group, or an object already has 10 groups.";
        if (!atCapacity)
            batch.changes->assignments.push_back({group, row});
        auto rgb = palette.at(band.phase);
        unsigned packed = unsigned(rgb.r) * 65536u + unsigned(rgb.g) * 256u + rgb.b;
        auto &channel = paletteChannels[packed];
        float rowY = y + float(i) * 30.f;
        if (!channel) {
            channel = channels.next();
            if (!channel)
                return "Not enough free colour channels for this palette.";
            paint->palette.emplace(channel, rgb);
            writer.colour({0, rowY}, channel, rgb);
        }
        for (auto obj : CCArrayExt<GameObject *>(row)) {
            PaintedObject entry{obj, channel, {}, {}};
            if (obj->m_baseColor) entry.main.emplace(*obj->m_baseColor);
            if (obj->m_detailColor) entry.detail.emplace(*obj->m_detailColor);
            paint->objects.push_back(std::move(entry));
        }
        writer.tint({1, rowY + 12}, group, centerGroup, channel, axis, length, sweep);
    }
    if (sweep)
        writer.move({std::max(2.f, bounds.left - 90.f), y}, centerGroup, axis,
                    int(std::lround(span + 2 * radius)));
    batch.changes->updateProperties = [paint](auto editor, bool apply) { paint->change(editor, apply); };
    auto plan = writer.finish();
    return batch.commit(plan.records, plan.count);
}

ccColor3B cc(RGB color) { return {color.r, color.g, color.b}; }
ccColor4F ink(RGB c) { return {c.r / 255.f, c.g / 255.f, c.b / 255.f, 1}; }

class RainbowPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    Ref<CCArray> targets = CCArray::create();
    std::vector<Point> points;
    Bounds bounds;
    Axis axis = Axis::Across;
    Palette palette;
    bool sweep = false;
    CCDrawNode *preview = nullptr;
    CCLabelBMFont *status = nullptr;
    ButtonSprite *modeButton = nullptr, *axisButton = nullptr, *motionButton = nullptr;
    std::array<CCMenuItemSpriteExtra *, 2> swatches{};

    CCMenuItemSpriteExtra *button(char const *text, int width, float x, float y, SEL_MenuHandler action,
                                  ButtonSprite **label = nullptr) {
        auto sprite = ButtonSprite::create(text, width, 0, .46f, true);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, action);
        item->setScale(.83f);
        item->setPosition({x, y});
        m_buttonMenu->addChild(item);
        if (label)
            *label = sprite;
        return item;
    }
    void message(std::string const &text) {
        status->setString(text.c_str());
        status->limitLabelWidth(285, .40f, .24f);
    }
    void redraw() {
        preview->clear();
        modeButton->setString(palette.rainbow ? "Rainbow" : "Custom");
        axisButton->setString(axis == Axis::Across ? "Left to right" : "Bottom to top");
        motionButton->setString(sweep ? "Sweep" : "Fixed");
        for (int i = 0; i < 2; ++i) {
            swatches[i]->setVisible(!palette.rainbow);
            auto chip = swatches[i]->getChildByID("colour");
            static_cast<CCLayerColor *>(chip)->setColor(cc(i ? palette.end : palette.start));
        }
        float w = bounds.right - bounds.left, h = bounds.top - bounds.bottom;
        float zoom = std::min(252.f / std::max(1.f, w), 42.f / std::max(1.f, h));
        auto bands = split(points, axis);
        for (auto const &band : bands) {
            size_t stride = 1 + band.members.size() / 80;
            for (size_t i = 0; i < band.members.size(); i += stride) {
                auto p = points[band.members[i]];
                preview->drawDot(
                    {160 + (p.x - bounds.left - w * .5f) * zoom, 146 + (p.y - bounds.bottom - h * .5f) * zoom},
                    2.6f, ink(palette.at(band.phase)));
            }
        }
        for (int i = 0; i <= 96; ++i) {
            float x = 34 + i * (252.f / 96);
            preview->drawSegment({x, 112}, {x + 2.5f, 112}, 2.6f, ink(palette.at(i / 96.f)));
        }
        message(fmt::format("{} objects  /  {} tint groups", points.size(), bands.size()));
    }
    void changeMode(CCObject *) {
        palette.rainbow = !palette.rainbow;
        redraw();
    }
    void changeAxis(CCObject *) {
        axis = axis == Axis::Across ? Axis::Up : Axis::Across;
        redraw();
    }
    void changeMotion(CCObject *) {
        sweep = !sweep;
        redraw();
    }
    void pick(CCObject *sender) {
        bool last = sender == swatches[1];
        auto picker = ColorPickPopup::create(cc(last ? palette.end : palette.start));
        picker->setCallback([self = Ref<RainbowPopup>(this), last](ccColor4B const &c) {
            (last ? self->palette.end : self->palette.start) = {c.r, c.g, c.b};
            self->redraw();
        });
        picker->show();
    }
    void apply(CCObject *) {
        auto ed = editor.lock();
        if (!ed || ed.data() != LevelEditorLayer::get()) {
            message("Reopen the editor.");
            return;
        }
        auto error = insert(ed.data(), targets.data(), axis, palette, sweep);
        if (!error.empty()) {
            message(error);
            return;
        }
        ed->m_editorUI->deselectAll();
        ed->updateObjectColors(targets.data());
        Notification::create("WinterRainbow applied", NotificationIcon::Success)->show();
        onClose(nullptr);
    }

public:
    static void open(LevelEditorLayer *ed, CCArray *picked) {
        auto p = new RainbowPopup;
        if (!p->init(320, 208, "GJ_square05.png")) {
            delete p;
            return;
        }
        p->autorelease();
        p->editor = ed;
        p->palette.reverse = Mod::get()->getSettingValue<bool>("reverse-gradient");
        std::unordered_set<GameObject *> seen;
        if (picked)
            for (auto o : CCArrayExt<GameObject *>(picked)) {
                if (!o || o->isTrigger() || (!o->m_baseColor && !o->m_detailColor) || !seen.insert(o).second)
                    continue;
                auto pos = o->getPosition();
                if (!std::isfinite(pos.x) || !std::isfinite(pos.y))
                    continue;
                p->targets->addObject(o);
                p->points.push_back({pos.x, pos.y});
                p->bounds.include(p->points.back());
            }
        if (p->points.empty()) {
            Notification::create("Select blocks or decorations first.", NotificationIcon::Info)->show();
            return;
        }
        p->axis = (p->bounds.top - p->bounds.bottom > p->bounds.right - p->bounds.left) ? Axis::Up : Axis::Across;
        p->setTitle("WinterRainbow");
        p->preview = CCDrawNode::create();
        p->m_mainLayer->addChild(p->preview, 2);
        p->button("Rainbow", 92, 59, 89, menu_selector(RainbowPopup::changeMode), &p->modeButton);
        p->button("Left to right", 110, 160, 89, menu_selector(RainbowPopup::changeAxis), &p->axisButton);
        p->button("Fixed", 79, 261, 89, menu_selector(RainbowPopup::changeMotion), &p->motionButton);
        for (int i = 0; i < 2; ++i) {
            auto b = p->button(i ? "End" : "Start", 70, 103 + 114 * i, 60, menu_selector(RainbowPopup::pick));
            auto chip = CCLayerColor::create({255, 255, 255, 255}, 7, 13);
            chip->setID("colour");
            chip->setPosition({5, b->getContentHeight() / 2 - 6.5f});
            b->addChild(chip);
            p->swatches[i] = b;
        }
        p->status = CCLabelBMFont::create("", "bigFont.fnt");
        p->status->setPosition({160, 39});
        p->m_mainLayer->addChild(p->status);
        p->button("Apply", 96, 160, 18, menu_selector(RainbowPopup::apply));
        p->redraw();
        p->show();
    }
};
} // namespace winterrainbow

class $modify(WinterRainbowEditor, EditorUI) {
    bool init(LevelEditorLayer *ed) {
        if (!EditorUI::init(ed))
            return false;
        auto menu = CCMenu::create();
        menu->setID("rainbow-menu"_spr);
        auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create("Rainbow", .46f), this,
                                                  menu_selector(WinterRainbowEditor::openRainbow));
        item->setScale(.82f);
        menu->addChild(item);
        venadix::editor_menu::add(this, menu);
        return true;
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        if (auto menu = getChildByID("rainbow-menu"_spr))
            menu->setVisible(show);
    }
    void openRainbow(CCObject *) {
        auto ed = m_editorLayer;
        if (!ed || !ed->m_drawGridLayer || !ed->m_levelSettings || m_isPlayingMusic || m_isPaused ||
            ed->m_playbackMode != PlaybackMode::Not) {
            Notification::create("Stop editor playback first.", NotificationIcon::Info)->show();
            return;
        }
        winterrainbow::RainbowPopup::open(ed, getSelectedObjects());
    }
};
