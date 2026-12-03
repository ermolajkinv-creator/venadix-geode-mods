#include "../../editor-layout/pause-tools.hpp"
#include "../../editor-layout/selection-edit.hpp"
#include <Geode/modify/EditorPauseLayer.hpp>

using namespace geode::prelude;
namespace {
struct Ink {char const* name; char const* hsv; ccColor4F preview;};
constexpr Ink inks[]={{"Ice","-164a0.52a0a1a1",{.48f,.86f,1,1}},{"Amber","35a0.80a0a1a1",{1,.69f,.2f,1}},
                      {"Rose","-27a0.69a0a1a1",{1,.31f,.62f,1}},{"Lime","91a0.68a0a1a1",{.65f,1,.32f,1}}};
constexpr std::array amounts{3,5,9,17,25,33};
class LightsPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    Ref<CCArray> anchors;
    int amount=1,ink=0;
    ButtonSprite *countLabel=nullptr,*inkLabel=nullptr;
    CCLabelBMFont* status=nullptr;
    CCDrawNode* sketch=nullptr;
    void update() {
        auto a=static_cast<GameObject*>(anchors->objectAtIndex(0))->getPosition();
        auto b=static_cast<GameObject*>(anchors->objectAtIndex(1))->getPosition();
        auto d=b-a;
        float scale=std::min(205.f/std::max(1.f,std::abs(d.x)),53.f/std::max(1.f,std::abs(d.y)));
        d=d*scale;
        auto start=CCPoint{151,113}-d*.5f;
        sketch->clear();
        sketch->drawSegment(start,start+d,.6f,{.4f,.42f,.48f,1});
        for(int i=1;i<=amounts[amount];++i)
            sketch->drawDot(start+d*(float(i)/(amounts[amount]+1)),2.3f,inks[ink].preview);
        sketch->drawDot(start,2.5f,{1,1,1,1});sketch->drawDot(start+d,2.5f,{1,1,1,1});
        countLabel->setString(fmt::format("{} lights",amounts[amount]).c_str());
        inkLabel->setString(inks[ink].name);
    }
    void cycle(CCObject* sender) {
        if(static_cast<CCNode*>(sender)->getTag()==0)amount=(amount+1)%amounts.size();else ink=(ink+1)%std::size(inks);
        update();
    }
    void place(CCObject*) {
        auto ed=editor.lock();
        if(!ed)return;
        venadix::selection_edit::EditBatch batch(ed.data());
        auto error=batch.prepare(anchors.data());
        if(error.empty()) {
            auto a=static_cast<GameObject*>(anchors->objectAtIndex(0))->getPosition()+batch.fileShift;
            auto b=static_cast<GameObject*>(anchors->objectAtIndex(1))->getPosition()+batch.fileShift;
            if(ccpDistance(a,b)<.1f){status->setString("The anchors share a position.");return;}
            std::string records;
            for(int i=1;i<=amounts[amount];++i) {
                auto p=a+(b-a)*(float(i)/(amounts[amount]+1));
                for(bool core:{false,true})
                    fmt::format_to(std::back_inserter(records),"1,{},2,{:.3f},3,{:.3f},20,{},24,9,25,{},32,{},21,1011,22,1011,41,1,42,1,43,{},44,{};",
                        core?3637:3828,p.x,p.y,batch.layer,core?2:1,core?.13f:.38f,
                        core?"0a0a0a1a1":inks[ink].hsv,core?"0a0a0a1a1":inks[ink].hsv);
            }
            error=batch.commit(records,2*amounts[amount]);
        }
        if(!error.empty()){status->setString(error.c_str());status->limitLabelWidth(270,.55f,.29f);return;}
        Mod::get()->setSavedValue("count",amount);
        Mod::get()->setSavedValue("ink",ink);
        Notification::create("Guide lights placed",NotificationIcon::Success)->show();onClose(nullptr);
    }
    bool setup(LevelEditorLayer* ed,CCArray* picked) {
        if(!Popup::init(302,185))return false;
        amount=std::clamp(Mod::get()->getSavedValue<int>("count",1),0,int(amounts.size()-1));
        ink=std::clamp(Mod::get()->getSavedValue<int>("ink",0),0,int(std::size(inks)-1));
        editor=ed; anchors=CCArray::createWithArray(picked);
        setTitle("Guide Lights");
        sketch=CCDrawNode::create();m_mainLayer->addChild(sketch);
        auto opt=[&](int tag,float x){
            auto item=winter::pause_tools::button(this,m_buttonMenu,"Lights",tag,x,66,menu_selector(LightsPopup::cycle));
            return static_cast<ButtonSprite*>(item->getNormalImage());
        };
        countLabel=opt(0,68);inkLabel=opt(1,151);
        winter::pause_tools::button(this,m_buttonMenu,"Place",0,234,66,menu_selector(LightsPopup::place));
        status=CCLabelBMFont::create("Tap the count or colour to change it.","chatFont.fnt");
        status->setScale(.55f);status->setPosition({151,27});m_mainLayer->addChild(status);
        update();return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto picked=ed->m_editorUI->getSelectedObjects();
        if(!picked || picked->count()!=2){Notification::create("Select two anchors before pausing.",NotificationIcon::Info)->show();return;}
        auto p=new LightsPopup;if(!p->setup(ed,picked)){delete p;return;}p->autorelease();p->show();
    }
};
}
class $modify(WinterLightsPause,EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if(!EditorPauseLayer::init(ed))return false;
        winter::pause_tools::add(this,"Lights","lights"_spr,menu_selector(WinterLightsPause::openLights));return true;
    }
    void openLights(CCObject*) {if(m_editorLayer && m_editorLayer->m_editorUI)LightsPopup::open(m_editorLayer);}
};
