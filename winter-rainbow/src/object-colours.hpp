#pragma once
#include "gradient.hpp"
#include <Geode/Geode.hpp>

namespace winterrainbow {
using namespace geode::prelude;

struct OriginalInk {
    int channel;
    ccHSVValue hsv;
    bool enabled;
    explicit OriginalInk(GJSpriteColor const& c) : channel(c.m_colorID), hsv(c.m_hsv), enabled(c.m_usesHSV) {}
};
struct PaintedObject {
    Ref<GameObject> object;
    int channel;
    std::optional<OriginalInk> main, detail;
};

// These are the level's starting colours. Area Tint then operates on them during playback.
struct ColourEdit {
    std::map<int, RGB> palette;
    std::vector<PaintedObject> objects;
    bool sweep;
    void change(LevelEditorLayer* ed, bool apply) const {
        auto mgr = ed->m_levelSettings->m_effectManager;
        if (apply) {
            for (auto [id, rgb] : palette) {
                auto a = mgr->getColorAction(id);
                a->m_fromColor = a->m_toColor = a->m_color = {rgb.r, rgb.g, rgb.b};
                a->m_fromOpacity = a->m_currentOpacity = a->m_toOpacity = 1.f;
                a->m_playerColor = 0;
                mgr->colorActionChanged(a);
                if (a->m_colorSprite)
                    mgr->updateColorAction(a);
            }
        }
        auto changed = CCArray::create();
        for (auto const& entry : objects) {
            auto o = entry.object.data();
            auto assign = [&](GJSpriteColor* part, auto const& original, bool main) {
                if (!part || !original)
                    return;
                part->m_colorID = apply ? entry.channel : original->channel;
                part->m_hsv = apply ? ccHSVValue{0, 1, sweep ? .45f : 1.f, false, false} : original->hsv;
                part->m_usesHSV = apply ? sweep : original->enabled;
                if (o->m_goEffectManager)
                    o->setupColorSprite(part->getColorMode(), main);
            };
            assign(o->m_baseColor, entry.main, true);
            assign(o->m_detailColor, entry.detail, false);
            o->saveActiveColors();
            changed->addObject(o);
        }
        if (!apply) {
            for (auto [id, rgb] : palette)
                if (mgr->colorExists(id))
                    mgr->removeColorAction(id);
        }
        ed->levelSettingsUpdated();
        ed->updateObjectColors(changed);
    }
};
} // namespace winterrainbow
