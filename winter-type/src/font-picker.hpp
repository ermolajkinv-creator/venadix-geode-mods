#pragma once
#include "catalog.hpp"
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/file.hpp>
#include <sstream>

namespace wintertype {
using namespace geode::prelude;
inline CCLabelTTF* caption(CCNode* parent,std::string const& text,float size,float x,float y) {
    auto label=CCLabelTTF::create(text.c_str(),"Arial",size);
    label->setPosition({x,y}); parent->addChild(label,2);
    return label;
}
class FontPicker final : public Popup {
    std::vector<std::string> names;
    std::vector<size_t> matches;
    std::array<CCMenuItemSpriteExtra*,6> rows{};
    std::array<CCLabelTTF*,6> labels{};
    CCLabelTTF* counter=nullptr;
    size_t page=0;
    std::function<void(std::string)> select;
    std::string lookup;
    void redraw() {
        for(size_t i=0;i<rows.size();++i) {
            size_t n=page*rows.size()+i;
            bool direct=!lookup.empty() && i==0;
            bool active=direct || n<matches.size();
            rows[i]->setVisible(active); rows[i]->setEnabled(active);
            if(direct) labels[i]->setString(("Look up "+lookup).c_str());
            else if(active) labels[i]->setString(names[matches[n]].c_str());
        }
        counter->setString(matches.empty()?(lookup.empty()?"No families found":"Exact family name"):fmt::format("{} / {}",page+1,(matches.size()+5)/6).c_str());
    }
    void filter(std::string const& query) {
        matches.clear(); page=0;
        auto q=lower(query);
        for(size_t i=0;i<names.size();++i) if(lower(names[i]).find(q)!=q.npos) matches.push_back(i);
        lookup.clear();
        if(matches.empty() && !query.empty() && query.size()<=72 && std::all_of(query.begin(),query.end(),[](unsigned char c){
            return (c>='A'&&c<='Z') || (c>='a'&&c<='z') || (c>='0'&&c<='9') || c==' ' || c=='-';
        })) lookup=query;
        redraw();
    }
    void turn(CCObject* sender) {
        int next=int(page)+static_cast<CCNode*>(sender)->getTag();
        if(next<0 || size_t(next)*rows.size()>=matches.size()) return;
        page=size_t(next); redraw();
    }
    void choose(CCObject* sender) {
        auto family=!lookup.empty()?lookup:names[matches[page*rows.size()+static_cast<CCNode*>(sender)->getTag()]];
        auto cb=std::move(select); onClose(nullptr); cb(std::move(family));
    }
public:
    static void open(std::function<void(std::string)> cb) {
        auto p=new FontPicker;
        if(!p->init(302,232)) {delete p;return;}
        p->autorelease(); p->select=std::move(cb);
        p->setTitle("Google Fonts");
        auto source=file::readString(Mod::get()->getResourcesDir()/"families.txt");
        std::istringstream lines(source.unwrapOr("Russo One"));
        for(std::string name;std::getline(lines,name);) if(!name.empty()) p->names.push_back(std::move(name));
        auto field=TextInput::create({260,25},"Search font families","chatFont.fnt");
        field->setFilter("");field->setMaxCharCount(72);field->setPosition({151,176});p->m_mainLayer->addChild(field);
        for(int i=0;i<6;++i) {
            auto bg=CCLayerColor::create({38,44,65,255},248,19);
            bg->ignoreAnchorPointForPosition(false);
            p->labels[i]=caption(bg,"",11,124,9.5f);
            auto row=CCMenuItemSpriteExtra::create(bg,p,menu_selector(FontPicker::choose));
            row->setPosition({151,150.f-21*i});row->setTag(i);p->m_buttonMenu->addChild(row);p->rows[i]=row;
        }
        p->counter=caption(p->m_mainLayer,"",11,151,20);
        for(int sign:{-1,1}) {
            auto item=CCMenuItemSpriteExtra::create(ButtonSprite::create(sign<0?"<":">",.45f),p,menu_selector(FontPicker::turn));
            item->setPosition({151.f+sign*78,20});item->setTag(sign);p->m_buttonMenu->addChild(item);
        }
        field->setCallback([p](auto const& s){p->filter(s);});
        p->filter("");p->show();
    }
};
}
