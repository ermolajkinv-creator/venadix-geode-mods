#pragma once

#include <Geode/Geode.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>

namespace editor_tools {
    using namespace geode::prelude;

    inline bool frameSelection(LevelEditorLayer* editor, CCArray* selection) {
        if (!selection || !selection->count()) return false;
        float left = std::numeric_limits<float>::infinity(), right = -left;
        float bottom = left, top = -left;
        for (auto* object : CCArrayExt<GameObject*>(selection)) {
            auto bounds = object->getObjectRect();
            auto pos = object->getPosition();
            if (!(bounds.size.width > 0 && bounds.size.height > 0)) bounds = {pos.x, pos.y, 0, 0};
            if (!(std::isfinite(bounds.getMinX()) && std::isfinite(bounds.getMaxX()) &&
                  std::isfinite(bounds.getMinY()) && std::isfinite(bounds.getMaxY()))) continue;
            left = std::min(left, bounds.getMinX());
            right = std::max(right, bounds.getMaxX());
            bottom = std::min(bottom, bounds.getMinY());
            top = std::max(top, bounds.getMaxY());
        }
        if (right < left) return false;
        auto* ui = editor->m_editorUI;
        auto win = CCDirector::get()->getWinSize();
        // Keep the selection above the build toolbar, leaving the top and side controls visible.
        float zoom = std::min(win.width * .76f / std::max(1.f, right - left),
                              win.height * .55f / std::max(1.f, top - bottom));
        ui->updateZoom(std::clamp(zoom, .1f, 2.f));
        CCPoint target{win.width * .5f, win.height * .58f};
        CCPoint center{(left + right) * .5f, (bottom + top) * .5f};
        editor->m_objectLayer->setPosition(target - center * editor->m_objectLayer->getScale());
        ui->constrainGameLayerPosition();
        ui->updateSlider();
        return true;
    }

    inline auto positionOrder(GameObject* object) {
        auto p = object->getPosition();
        return std::tuple{p.x, p.y, object->m_uniqueID};
    }

    // In one pass, find the next matching object in reading order, wrapping at the end.
    // The bulk action uses the same layer, lock and selection filters as navigation.
    inline CCArray* matchingObjects(LevelEditorLayer* editor, GameObject* source, bool selectAll) {
        auto* result = CCArray::create();
        GameObject* first = nullptr;
        GameObject* next = nullptr;
        auto sourceKey = positionOrder(source);
        for (auto* candidate : CCArrayExt<GameObject*>(editor->getAllObjects())) {
            if (candidate->m_objectID != source->m_objectID ||
                !editor->validGroup(candidate, editor->m_layerLockingEnabled)) continue;
            if (candidate != source && !editor->m_editorUI->canSelectObject(candidate)) continue;
            if (selectAll) {
                result->addObject(candidate);
            } else if (candidate != source) {
                auto key = positionOrder(candidate);
                if (!first || key < positionOrder(first)) first = candidate;
                if (key > sourceKey && (!next || key < positionOrder(next))) next = candidate;
            }
        }
        if (!selectAll && first) result->addObject(next ? next : first);
        return result;
    }
}
