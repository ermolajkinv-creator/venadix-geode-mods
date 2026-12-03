#include "arc.hpp"
#include "../../editor-layout/pause-tools.hpp"
#include "../../editor-layout/selection-edit.hpp"
#include <Geode/modify/EditorPauseLayer.hpp>
#include <numbers>
using namespace geode::prelude;

namespace {
class ArcPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    Ref<CCArray> anchors;
    ribbon::Arc arc{};
    int heightIndex = 1;
    bool flipped = false;
    static constexpr std::array heights{.5, 1., 2., 4., 8.};
    CCDrawNode* sketch = nullptr;
    ButtonSprite* heightLabel = nullptr;
    CCLabelBMFont* status = nullptr;

    void refresh() {
        arc.rise = (flipped ? -30. : 30.) * heights[heightIndex];
        auto mid = arc.point(.5);
        // Fit the curve's control hull, including vertical and diagonal chords.
        auto control = ribbon::Point{2.*mid.x - (arc.start.x+arc.end.x)*.5,
                                    2.*mid.y - (arc.start.y+arc.end.y)*.5};
        double x0 = std::min({arc.start.x,arc.end.x,control.x}), x1 = std::max({arc.start.x,arc.end.x,control.x});
        double y0 = std::min({arc.start.y,arc.end.y,control.y}), y1 = std::max({arc.start.y,arc.end.y,control.y});
        auto scale = std::min(254./std::max(1.,x1-x0), 65./std::max(1.,y1-y0));
        auto screen = [&](ribbon::Point p) {
            return CCPoint{float(158. + (p.x-(x0+x1)*.5)*scale),float(113. + (p.y-(y0+y1)*.5)*scale)};
        };
        sketch->clear();
        sketch->drawSegment(screen(arc.start),screen(arc.end),.45f,{.4f,.47f,.54f,.8f});
        int count = arc.segments();
        for (int i=0;i<count;++i)
            sketch->drawSegment(screen(arc.point(double(i)/count)),screen(arc.point(double(i+1)/count)),1.3f,{.46f,.92f,.88f,1});
        heightLabel->setString(fmt::format("{:g} blocks",heights[heightIndex]).c_str());
        status->setString(fmt::format("{} editable segments",count).c_str());
    }
    void height(CCObject*) { heightIndex=(heightIndex+1)%heights.size(); refresh(); }
    void flip(CCObject*) { flipped=!flipped; refresh(); }
    void place(CCObject*) {
        auto ed=editor.lock(); if (!ed) return;
        venadix::selection_edit::EditBatch batch(ed.data());
        auto error=batch.prepare(anchors.data());
        if (error.empty()) {
            auto* frameName=ObjectToolbox::sharedState()->intKeyToFrame(3638);
            auto* frame=frameName ? CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frameName) : nullptr;
            auto size=frame ? frame->getOriginalSize() : CCSize{0,0};
            if (size.width<=0 || size.height<=0) { status->setString("Missing tile sprite."); return; }
            std::string records;
            int count=arc.segments();
            for (int i=0;i<count;++i) {
                auto p=arc.point(double(i)/count), q=arc.point(double(i+1)/count);
                auto dx=q.x-p.x, dy=q.y-p.y;
                auto angle=-std::atan2(dy,dx)*180./std::numbers::pi;
                fmt::format_to(std::back_inserter(records),
                    "1,3638,2,{:.3f},3,{:.3f},6,{:.3f},20,{},24,9,25,1,128,{:.4f},129,{:.4f},21,1011,41,1,43,165a0.52a0a1a1;",
                    (p.x+q.x)*.5+batch.fileShift.x,(p.y+q.y)*.5+batch.fileShift.y,angle,batch.layer,
                    (std::hypot(dx,dy)+.3)/size.width,1.8/size.height);
            }
            error=batch.commit(records,count);
        }
        if (!error.empty()) { status->setString(error.c_str());status->limitLabelWidth(286,.55f,.28f);return; }
        Notification::create("Arc placed",NotificationIcon::Success)->show();
        onClose(nullptr);
    }
    bool setup(LevelEditorLayer* ed, CCArray* picked) {
        if (!Popup::init(316,185)) return false;
        editor=ed; anchors=CCArray::createWithArray(picked);
        auto a=static_cast<GameObject*>(picked->objectAtIndex(0))->getPosition(), b=static_cast<GameObject*>(picked->objectAtIndex(1))->getPosition();
        if (a.x>b.x || (a.x==b.x && a.y>b.y)) std::swap(a,b);
        arc={{a.x,a.y},{b.x,b.y},0};
        if (!std::isfinite(arc.length()) || arc.length()<.1) return false;
        setTitle("Arc Ribbons");
        sketch=CCDrawNode::create();m_mainLayer->addChild(sketch);
        auto h=winter::pause_tools::button(this,m_buttonMenu,"Height",0,74,63,menu_selector(ArcPopup::height));
        heightLabel=static_cast<ButtonSprite*>(h->getNormalImage());
        winter::pause_tools::button(this,m_buttonMenu,"Flip",0,161,63,menu_selector(ArcPopup::flip));
        winter::pause_tools::button(this,m_buttonMenu,"Place",0,246,63,menu_selector(ArcPopup::place));
        status=CCLabelBMFont::create("","chatFont.fnt");status->setScale(.56f);status->setPosition({158,29});m_mainLayer->addChild(status);
        refresh();return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto picked=ed->m_editorUI->getSelectedObjects();
        if (picked && picked->count()==2) {
            auto p=new ArcPopup;
            if (p->setup(ed,picked)) {p->autorelease();p->show();return;}
            delete p;
        }
        Notification::create("Select two anchors at different positions.",NotificationIcon::Info)->show();
    }
};
}
class $modify(WinterArcPause,EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed)) return false;
        winter::pause_tools::add(this,"Arcs","arcs"_spr,menu_selector(WinterArcPause::openArcs));return true;
    }
    void openArcs(CCObject*) { if(m_editorLayer && m_editorLayer->m_editorUI) ArcPopup::open(m_editorLayer); }
};
