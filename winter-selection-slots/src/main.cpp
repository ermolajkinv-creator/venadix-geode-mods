#include "../../editor-layout/pause-tools.hpp"
#include <Geode/modify/EditorPauseLayer.hpp>
#include <array>
#include <unordered_set>

using namespace geode::prelude;
namespace {
class Slots : public CCObject {
public:
    std::array<std::vector<WeakRef<GameObject>>,3> objects;
    static Slots* forLevel(LevelEditorLayer* editor) {
        constexpr char key[]="venadix.selection-slots/selections";
        auto slots=static_cast<Slots*>(editor->getUserObject(key));
        if (!slots) {
            slots=new Slots;
            editor->setUserObject(key,slots);
            slots->release();
        }
        return slots;
    }
};
class SlotsPopup final : public Popup {
    WeakRef<LevelEditorLayer> editor;
    CCLabelBMFont* status=nullptr;
    std::array<CCLabelBMFont*,3> counts{};
    void refresh(Slots* slots) {
        for(size_t i=0;i<counts.size();++i)
            counts[i]->setString(fmt::format("{}   ({})",i+1,slots->objects[i].size()).c_str());
    }
    void action(CCObject* sender) {
        auto ed=editor.lock();
        if(!ed || !ed->m_editorUI) return;
        auto tag=static_cast<CCNode*>(sender)->getTag();
        auto slots=Slots::forLevel(ed.data());
        auto& slot=slots->objects.at(tag%3);
        if (tag>=6) {
            slot.clear();refresh(slots);
            status->setString("Slot cleared.");return;
        }
        auto ui=ed->m_editorUI;
        if(tag<3) {
            auto picked=ui->getSelectedObjects();
            if(!picked || !picked->count()) {status->setString("Select objects before saving.");return;}
            std::vector<WeakRef<GameObject>> saved;
            saved.reserve(picked->count());
            for(auto obj:CCArrayExt<GameObject*>(picked)) saved.emplace_back(obj);
            slot.swap(saved);
            status->setString("Selection saved for this editor session.");
        } else {
            auto all=ed->getAllObjects();
            if(!all || slot.empty()) {status->setString("This slot is empty.");return;}
            std::unordered_set<GameObject*> live;
            for(auto obj:CCArrayExt<GameObject*>(all)) live.insert(obj);
            auto picked=CCArray::create();
            std::erase_if(slot,[&](auto& ref){
                auto obj=ref.lock();
                if(!obj || !live.contains(obj.data())) return true;
                int layer=ed->m_currentLayer;
                if((layer<0 || obj->m_editorLayer==layer || (obj->m_editorLayer2 && obj->m_editorLayer2==layer)) &&
                   !ed->isLayerLocked(obj->m_editorLayer) && !(obj->m_editorLayer2 && ed->isLayerLocked(obj->m_editorLayer2)))
                    picked->addObject(obj.data());
                return false;
            });
            if(picked->count()) {
                ui->deselectAll();
                ui->selectObjects(picked,true);
                ui->updateButtons();
                ui->updateObjectInfoLabel();
                status->setString(fmt::format("Restored {} objects.",picked->count()).c_str());
            } else status->setString("No objects available on this layer.");
        }
        refresh(slots);
    }
    bool setup(LevelEditorLayer* ed) {
        if(!Popup::init(332,174))return false;
        editor=ed;
        setTitle("Selection Slots");
        for(int i=0;i<3;++i) {
            float y=121-i*33;
            counts[i]=CCLabelBMFont::create("","bigFont.fnt");counts[i]->setScale(.42f);
            counts[i]->setPosition({55,y});m_mainLayer->addChild(counts[i]);
            winter::pause_tools::button(this,m_buttonMenu,"Save",i,120,y,menu_selector(SlotsPopup::action));
            winter::pause_tools::button(this,m_buttonMenu,"Recall",i+3,199,y,menu_selector(SlotsPopup::action));
            winter::pause_tools::button(this,m_buttonMenu,"Clear",i+6,279,y,menu_selector(SlotsPopup::action));
        }
        status=CCLabelBMFont::create("Slots last until you leave the editor.","chatFont.fnt");
        status->setScale(.58f);status->setPosition({166,22});m_mainLayer->addChild(status);
        refresh(Slots::forLevel(ed));
        return true;
    }
public:
    static void open(LevelEditorLayer* ed) {
        auto p=new SlotsPopup;
        if(!p->setup(ed)){delete p;return;}
        p->autorelease();p->show();
    }
};
}
class $modify(WinterSlotsPause,EditorPauseLayer) {
    bool init(LevelEditorLayer* ed) {
        if(!EditorPauseLayer::init(ed))return false;
        winter::pause_tools::add(this,"Slots","slots"_spr,menu_selector(WinterSlotsPause::openSlots));return true;
    }
    void openSlots(CCObject*) {if(m_editorLayer)SlotsPopup::open(m_editorLayer);}
};
