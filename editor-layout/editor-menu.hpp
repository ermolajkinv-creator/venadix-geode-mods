#pragma once
#include "placement.hpp"
#include <Geode/Geode.hpp>
#include <Geode/utils/general.hpp>
#include <array>

namespace venadix::editor_menu {
using namespace geode::prelude;
using layout::Rect;
using layout::Shift;

// Stable IDs also let one updated mod arrange older installed siblings.
struct Slot { char const* id; float right, top; bool left = false; };
inline constexpr std::array slots{
    Slot{"editortools.auto-decorator/menu",42,55},
    Slot{"venadix.toolkit/editor-toolkit-menu",111,55},
    Slot{"venadix.nine-circles/circles-menu",179,55},
    Slot{"venadix.ruler/ruler-menu",111,79},
    Slot{"venadix.background-maker/background-menu",179,79},
    Slot{"venadix.clubstep-monster-maker/maker-menu",43,99},
    Slot{"venadix.image-importer/image-menu",111,101},
    Slot{"venadix.friend-icon/friend-icon-menu",179,101},
    Slot{"venadix.winter-type/type-menu",111,124},
    Slot{"venadix.winter-beat/beat-menu",179,124},
    Slot{"venadix.winter-beat/studio-menu",42,111,true},
    Slot{"venadix.winter-beat/bpm-layout-menu",47,136,true},
    Slot{"venadix.winter-rainbow/rainbow-menu",111,147},
    Slot{"venadix.winter-dash-orb/dash-menu",43,124},
    Slot{"venadix.winter-move-player/lift-menu",179,147}
};

inline Rect bounds(CCNode* node,CCNode* editor) {
    auto box=node->boundingBox();
    auto point=[&](float x,float y) {
        return editor->convertToNodeSpace(node->getParent()->convertToWorldSpace({x,y}));
    };
    auto a=point(box.getMinX(),box.getMinY()), b=point(box.getMaxX(),box.getMaxY());
    return {std::min(a.x,b.x),std::min(a.y,b.y),std::max(a.x,b.x),std::max(a.y,b.y)};
}

class LayoutWatcher final : public CCNode {
    std::vector<Rect> oldMenus, oldObstacles;
    std::vector<Shift> shifts;
    Rect oldArea{};

    void collect(CCNode* node,EditorUI* ui,Rect area,std::vector<Rect>& obstacles) {
        if (!node->isVisible()) return;
        if (typeinfo_cast<CCMenuItem*>(node) || node==ui->m_positionSlider) {
            auto box=bounds(node,ui).padded(3);
            if (box.intersects(area)) obstacles.push_back(box);
            return;
        }
        if (!node->getChildrenCount()) return;
        for (auto child:CCArrayExt<CCNode*>(node->getChildren()))
            collect(child,ui,area,obstacles);
    }

public:
    void firstFrame(float) { refresh(0); }
    void refresh(float) {
        auto ui=static_cast<EditorUI*>(getParent());
        if (!ui || !ui->isVisible() || !ui->m_editorLayer ||
            ui->m_editorLayer->m_playbackMode!=PlaybackMode::Not) return;
        auto win=CCDirector::get()->getWinSize();
        auto safe=geode::utils::getSafeAreaRect();
        if (safe.size.width<=0 || safe.size.height<=0) safe={0,0,win.width,win.height};
        auto lower=ui->convertToNodeSpace(safe.origin);
        auto upper=ui->convertToNodeSpace({safe.getMaxX(),safe.getMaxY()});
        Rect area{lower.x+3,lower.y+3,upper.x-3,upper.y-3};

        std::vector<CCNode*> menus;
        std::vector<CCPoint> anchors;
        std::vector<Rect> wanted;
        for (auto slot:slots) {
            auto menu=ui->getChildByID(slot.id);
            if (!menu || !menu->isVisible() || !menu->getChildrenCount()) continue;
            std::optional<Rect> box;
            for (auto item:CCArrayExt<CCNode*>(menu->getChildren())) {
                if (!item->isVisible()) continue;
                if (auto button=typeinfo_cast<CCMenuItem*>(item); button && button->isSelected()) return;
                auto r=bounds(item,ui);
                box=box ? box->merged(r) : r;
            }
            if (!box) continue;
            auto anchor=ui->convertToNodeSpace({slot.left ? slot.right : win.width-slot.right,win.height-slot.top});
            auto delta=anchor-menu->getPosition();
            menus.push_back(menu);
            anchors.push_back(anchor);
            wanted.push_back(box->moved({delta.x,delta.y}));
        }
        if (menus.empty()) return;
        std::vector<Rect> obstacles;
        for (auto child:CCArrayExt<CCNode*>(ui->getChildren())) {
            if (child!=this && std::find(menus.begin(),menus.end(),child)==menus.end())
                collect(child,ui,area,obstacles);
        }
        if (area!=oldArea || wanted!=oldMenus || obstacles!=oldObstacles) {
            shifts=layout::arrange(wanted,area,obstacles);
            oldArea=area; oldMenus=std::move(wanted); oldObstacles=std::move(obstacles);
        }
        for (size_t i=0;i<menus.size();++i) {
            CCPoint next{anchors[i].x+shifts[i].x,anchors[i].y+shifts[i].y};
            if (menus[i]->getPosition()!=next) menus[i]->setPosition(next);
        }
    }
};

inline void add(EditorUI* ui,CCMenu* menu) {
    auto win=CCDirector::get()->getWinSize();
    for (auto slot:slots) if (menu->getID()==slot.id) {
        menu->setPosition({slot.left ? slot.right : win.width-slot.right,win.height-slot.top});
        break;
    }
    ui->addChild(menu,2);
    constexpr char id[]="venadix/editor-shortcut-layout";
    constexpr char schema[]="venadix/layout-has-type-slot";
    if (auto previous=ui->getChildByID(id)) {
        if(previous->getUserObject("venadix/layout-has-bpm-layout")) return;
        previous->removeFromParentAndCleanup(true);
    }
    auto watcher=new LayoutWatcher;
    if (!watcher->init()) { delete watcher; return; }
    watcher->autorelease();
    watcher->setID(id);
    watcher->setUserObject("venadix/layout-has-bpm-layout",CCBool::create(true));
    watcher->setUserObject("venadix/layout-has-motion-slots",CCBool::create(true));
    watcher->setUserObject("venadix/layout-has-studio-slot",CCBool::create(true));
    watcher->setUserObject("venadix/layout-has-rainbow-slot",CCBool::create(true));
    watcher->setUserObject(schema,CCBool::create(true));
    watcher->setUserObject("venadix/layout-has-beat-slot",CCBool::create(true));
    ui->addChild(watcher);
    watcher->schedule(schedule_selector(LayoutWatcher::refresh),.35f);
    // Place all registered menus on the first frame, after the editor init hooks.
    watcher->scheduleOnce(schedule_selector(LayoutWatcher::firstFrame),0);
}
}
