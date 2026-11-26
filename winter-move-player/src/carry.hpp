#pragma once
#include "passenger.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

namespace winterlift {
using namespace geode::prelude;

// Match the generated boarding trigger as well as the cap. Other sticky or invisible
// blocks must retain GD's usual collision behaviour.
class LiftSources : public CCObject {
    std::unordered_map<int, std::vector<CCPoint>> boarding;
    static constexpr char key[] = "venadix.winter-move-player/boarding";

    void build(GJBaseGameLayer* layer) {
        std::vector<EffectGameObject*> touch;
        std::unordered_multimap<int, int> spawnedMoves;
        std::unordered_set<GameObject*> seen;
        auto add = [&](GameObject* o) {
            if (!o || (o->m_objectID != 901 && o->m_objectID != 1268) || !seen.insert(o).second)
                return;
            auto e = typeinfo_cast<EffectGameObject*>(o);
            if (!e)
                return;
            if (e->m_isTouchTriggered && !e->m_isSpawnTriggered)
                touch.push_back(e);
            else if (e->m_isSpawnTriggered && e->m_objectID == 901)
                for (int i = 0; i < e->m_groupCount; ++i)
                    spawnedMoves.emplace(e->getGroupID(i), e->m_targetGroupID);
        };
        auto ed = typeinfo_cast<LevelEditorLayer*>(layer);
        if (auto objects = ed ? ed->getAllObjects() : layer->m_objects)
            for (auto o : CCArrayExt<GameObject*>(objects))
                add(o);
        if (layer->m_spawnObjectsArray)
            for (auto o : CCArrayExt<CCObject*>(layer->m_spawnObjectsArray))
                add(typeinfo_cast<GameObject*>(o));
        for (auto e : touch) {
            if (e->m_objectID == 901)
                boarding[e->m_targetGroupID].push_back(e->m_startPosition);
            else {
                auto [begin, end] = spawnedMoves.equal_range(e->m_targetGroupID);
                for (auto i = begin; i != end; ++i)
                    boarding[i->second].push_back(e->m_startPosition);
            }
        }
    }

  public:
    static void clear(GJBaseGameLayer* layer) { layer->setUserObject(key, nullptr); }
    static bool matches(GJBaseGameLayer* layer, GameObject* cap) {
        if (cap->m_objectID != 1 || !cap->m_isHide || !cap->m_isExtraSticky || !cap->m_isDontBoostY ||
            std::abs(cap->m_scaleY - .1f) > .001f || !cap->m_groupCount || cap->m_isGroupDisabled ||
            cap->m_isNoTouch)
            return false;
        auto index = static_cast<LiftSources*>(layer->getUserObject(key));
        if (!index) {
            index = new LiftSources;
            index->build(layer);
            layer->setUserObject(key, index);
            index->release();
        }
        for (int i = 0; i < cap->m_groupCount; ++i) {
            auto found = index->boarding.find(cap->getGroupID(i));
            if (found == index->boarding.end())
                continue;
            for (auto p : found->second) {
                auto d = p - cap->m_startPosition;
                // 21.5 is the spacing in lifts generated up to 1.2.0.
                if (std::abs(d.x) < .1f && (std::abs(d.y - 3.f) < .1f || std::abs(d.y - 21.5f) < .1f))
                    return true;
            }
        }
        return false;
    }
};
class $modify(LiftEditorSession, LevelEditorLayer) {
    void onPlaytest() {
        LiftSources::clear(this);
        LevelEditorLayer::onPlaytest();
    }
    void onStopPlaytest() {
        LevelEditorLayer::onStopPlaytest();
        LiftSources::clear(this);
    }
};

struct Passenger {
    PlayerObject* player;
    GameObject* cap = nullptr;
    double capY = 0, playerY = 0;
    void board(GameObject* candidate) {
        if (cap || !player || player->m_isDead || player->m_isDashing || player->m_isSideways)
            return;
        bool grounded = player->m_isOnGround || player->m_touchingGround;
        if (!grounded && player->m_isRising)
            return;
        auto body = player->getObjectRect();
        auto surface = candidate->getObjectRect();
        bool inverted = player->m_isUpsideDown;
        if (!onLift(body.getMinX(), body.getMaxX(), inverted ? body.getMaxY() : body.getMinY(),
                    surface.getMinX(), surface.getMaxX(), inverted ? surface.getMinY() : surface.getMaxY(),
                    inverted, grounded))
            return;
        cap = candidate;
        capY = cap->getRealPosition().y;
        playerY = player->getRealPosition().y;
    }
    void carry() const {
        if (!cap || player->m_isDead || player->m_isDashing)
            return;
        auto pos = player->getRealPosition();
        auto dy = remainingTravel(cap->getRealPosition().y - capY, pos.y - playerY);
        if (!std::isfinite(dy) || dy == 0)
            return;
        pos.y += static_cast<float>(dy);
        player->setPosition(pos);
        player->m_position = pos;
    }
};
class $modify(LiftMotion, GJBaseGameLayer) {
    void moveObjects(CCArray* objects, double dx, double dy, bool lockPlayerY) {
        Passenger first{m_player1}, second{m_gameState.m_isDualMode ? m_player2 : nullptr};
        if (dy != 0 && objects && m_player1)
            for (auto o : CCArrayExt<GameObject*>(objects)) {
                if (!LiftSources::matches(this, o))
                    continue;
                first.board(o);
                second.board(o);
            }
        GJBaseGameLayer::moveObjects(objects, dx, dy, lockPlayerY);
        first.carry();
        second.carry();
    }
};
} // namespace winterlift
