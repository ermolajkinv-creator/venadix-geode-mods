#include "../../editor-layout/pause-tools.hpp"
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/utils/general.hpp>
#include <map>
#include <set>
using namespace geode::prelude;
namespace {
class CensusPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    bool selection = false;
    ButtonSprite* scope = nullptr;
    CCLabelBMFont* figures = nullptr;
    std::string report;
    void refresh() {
        auto ed=editor.lock();
        if (!ed || !ed->m_editorUI) return;
        auto objects=selection ? ed->m_editorUI->getSelectedObjects() : ed->getAllObjects();
        std::map<int,unsigned> counts;
        std::set<int> layers, groups;
        unsigned total=0, triggers=0;
        if (objects) for (auto object : CCArrayExt<GameObject*>(objects)) {
            ++total; ++counts[object->m_objectID];
            if (object->isTrigger()) ++triggers;
            layers.insert(object->m_editorLayer);
            for (int i=0;i<object->m_groupCount;++i) groups.insert(object->getGroupID(i));
        }
        using Row=std::pair<int,unsigned>;
        std::vector<Row> top(counts.begin(),counts.end());
        auto displayed=std::min<size_t>(3,top.size());
        std::partial_sort(top.begin(),top.begin()+displayed,top.end(),[](Row a,Row b){
            return a.second!=b.second ? a.second>b.second : a.first<b.first;
        });
        auto body=fmt::format("{} objects   |   {} triggers\n{} primary layers   |   {} groups\n{} different object IDs",total,triggers,layers.size(),groups.size(),counts.size());
        if (displayed) {
            body+="\nMost used";
            for (size_t i=0;i<displayed;++i) body+=fmt::format("{}#{} x{}",i?",  ":"   ",top[i].first,top[i].second);
        } else body+=selection ? "\nSelect objects before pausing." : "\nThe level is empty.";
        auto title=selection ? "Selection" : "Whole level";
        report=fmt::format("{}\n{}",title,body);
        scope->setString(title);figures->setString(body.c_str());figures->limitLabelWidth(299,.57f,.24f);
    }
    void toggle(CCObject*) {selection=!selection;refresh();}
    void copy(CCObject*) {
        bool ok=clipboard::write(report);
        Notification::create(ok?"Report copied":"Clipboard unavailable",ok?NotificationIcon::Success:NotificationIcon::Error)->show();
    }
    bool setup(LevelEditorLayer* ed) {
        if (!Popup::init(322,178)) return false;
        editor=ed;setTitle("Level Census");
        figures=CCLabelBMFont::create("","chatFont.fnt");figures->setPosition({161,99});m_mainLayer->addChild(figures);
        auto entry=winter::pause_tools::button(this,m_buttonMenu,"Whole level",0,103,34,menu_selector(CensusPopup::toggle));
        scope=static_cast<ButtonSprite*>(entry->getNormalImage());
        winter::pause_tools::button(this,m_buttonMenu,"Copy report",0,223,34,menu_selector(CensusPopup::copy));
        refresh();return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto p=new CensusPopup;
        if(!p->setup(ed)){delete p;return;}
        p->autorelease();p->show();
    }
};
}
class $modify(WinterCensusPause,EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if (!EditorPauseLayer::init(ed)) return false;
        winter::pause_tools::add(this,"Census","census"_spr,menu_selector(WinterCensusPause::openCensus));return true;
    }
    void openCensus(CCObject*) { if(m_editorLayer && m_editorLayer->m_editorUI) CensusPopup::open(m_editorLayer); }
};
