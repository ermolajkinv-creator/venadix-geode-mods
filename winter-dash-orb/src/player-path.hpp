#pragma once
#include "ride.hpp"
#include <Geode/Geode.hpp>

namespace winterdash {
using namespace geode::prelude;

// Index only the native object types used by an orb path, once per play session.
// Editor objects can change between playtests, so that cache is discarded on stop.
class RouteIndex final : public CCObject {
    using Objects = std::vector<EffectGameObject*>;
    std::unordered_map<int, Objects> groups;
    std::unordered_map<int, std::vector<KeyframeGameObject*>> animations;
    Objects legacy;
    static constexpr char key[] = "venadix.winter-dash-orb/route-index";

    Objects const& group(int id) const {
        static Objects const empty;
        auto it = groups.find(id);
        return it == groups.end() ? empty : it->second;
    }

    std::shared_ptr<Track const> keyframes(KeyframeAnimTriggerObject* root, int target) const {
        if (root->m_targetGroupID != target)
            return {};
        for (auto o : group(root->m_animationID)) {
            auto first = typeinfo_cast<KeyframeGameObject*>(o);
            if (!first || first->m_keyframeIndex != 0)
                continue;
            auto found = animations.find(first->m_keyframeGroup);
            if (found == animations.end() || found->second.size() < 2)
                continue;
            auto const& frames = found->second;
            std::vector<Leg> legs;
            std::vector<wintertools::motion::KeyTiming> timing;
            for (size_t i = 1; i < frames.size(); ++i) {
                auto a = frames[i - 1], b = frames[i];
                auto d = b->getPosition() - a->getPosition();
                Point delta{d.x * root->m_positionXMod, d.y * root->m_positionYMod};
                double seconds = double(a->m_duration) * root->m_timeMod;
                if (!std::isfinite(seconds) || seconds < 0 || !std::isfinite(delta.x) ||
                    !std::isfinite(delta.y))
                    return {};
                legs.push_back({0, seconds, delta, int(a->m_easingType), a->m_easingRate, a->m_curve});
                timing.push_back({std::hypot(d.x, d.y), seconds,
                                  static_cast<wintertools::motion::KeyTime>(a->m_timeMode),
                                  a->m_referenceOnly});
            }
            return Track::fromKeys(legs, timing);
        }
        return {};
    }

    std::shared_ptr<Track const> moves(SpawnTriggerGameObject* root, int target) const {
        auto track = std::make_shared<Track>();
        for (auto o : group(root->m_targetGroupID)) {
            auto timer = typeinfo_cast<SpawnTriggerGameObject*>(o);
            if (!timer || !timer->m_isSpawnTriggered)
                continue;
            for (auto move : group(timer->m_targetGroupID)) {
                if (move->m_objectID != 901 || !move->m_isSpawnTriggered || move->m_targetGroupID != target)
                    continue;
                if (!track->add({root->m_spawnDelay + timer->m_spawnDelay,
                                 move->m_duration,
                                 {move->m_moveOffset.x, move->m_moveOffset.y},
                                 int(move->m_easingType),
                                 move->m_easingRate}))
                    return {};
            }
        }
        return track->legs.empty() ? nullptr : track;
    }
    std::shared_ptr<Track const> read(EffectGameObject* root, int target) const {
        if (auto animation = typeinfo_cast<KeyframeAnimTriggerObject*>(root))
            return keyframes(animation, target);
        if (auto spawn = typeinfo_cast<SpawnTriggerGameObject*>(root))
            return moves(spawn, target);
        return {};
    }
    static bool legacyLaunch(EffectGameObject* root, DashRingObject* orb) {
        // 1.0 placed a touch trigger on top of the orb in platformer, or an
        // ungrouped X trigger three blocks before it (clamped at level start).
        auto delta = root->m_startPosition - orb->m_startPosition;
        if (root->m_isTouchTriggered)
            return std::abs(delta.x) < .1f && std::abs(delta.y) < .1f;
        return delta.x >= -90.1f && delta.x < .1f && std::abs(delta.y + 45.f) < .1f;
    }
    void build(GJBaseGameLayer* layer) {
        std::unordered_set<EffectGameObject*> seen;
        auto add = [&](GameObject* o) {
            if (!o)
                return;
            switch (o->m_objectID) {
            case 901:
            case 1268:
            case 1594:
            case 3032:
            case 3033:
                break;
            default:
                return;
            }
            auto effect = typeinfo_cast<EffectGameObject*>(o);
            if (!effect || !seen.insert(effect).second)
                return;
            for (int i = 0; i < o->m_groupCount; ++i)
                groups[o->getGroupID(i)].push_back(effect);
            if (auto frame = typeinfo_cast<KeyframeGameObject*>(effect))
                animations[frame->m_keyframeGroup].push_back(frame);
            if ((o->m_objectID == 3033 || o->m_objectID == 1268) && !o->m_groupCount &&
                !effect->m_isSpawnTriggered)
                legacy.push_back(effect);
        };
        auto ed = typeinfo_cast<LevelEditorLayer*>(layer);
        if (auto objects = ed ? ed->getAllObjects() : layer->m_objects)
            for (auto o : CCArrayExt<GameObject*>(objects))
                add(o);
        if (layer->m_spawnObjectsArray)
            for (auto o : CCArrayExt<CCObject*>(layer->m_spawnObjectsArray))
                add(typeinfo_cast<GameObject*>(o));
        for (auto& [id, frames] : animations)
            std::sort(frames.begin(), frames.end(),
                      [](auto a, auto b) { return a->m_keyframeIndex < b->m_keyframeIndex; });
    }

  public:
    static void clear(GJBaseGameLayer* layer) { layer->setUserObject(key, nullptr); }
    static RouteIndex* get(GJBaseGameLayer* layer) {
        if (auto cached = layer->getUserObject(key))
            return static_cast<RouteIndex*>(cached);
        auto index = new RouteIndex;
        index->build(layer);
        layer->setUserObject(key, index);
        index->release();
        return index;
    }
    std::shared_ptr<Track const> find(DashRingObject* orb, bool& linked) const {
        linked = false;
        for (int i = orb->m_groupCount - 1; i >= 0; --i) {
            auto target = orb->getGroupID(i);
            for (auto o : group(target)) {
                if (o->m_objectID != 1594 || !o->m_isHide)
                    continue;
                auto link = typeinfo_cast<RingObject*>(o);
                if (!link || !link->m_isSpawnOnly || link->m_claimTouch)
                    continue;
                for (auto root : group(link->m_targetGroupID))
                    if (root->m_isSpawnTriggered)
                        if (auto track = read(root, target)) {
                            linked = true;
                            return track;
                        }
            }
        }
        for (auto root : legacy) {
            if (!legacyLaunch(root, orb))
                continue;
            for (int i = 0; i < orb->m_groupCount; ++i)
                if (auto track = read(root, orb->getGroupID(i)))
                    return track;
        }
        return {};
    }
};
} // namespace winterdash
