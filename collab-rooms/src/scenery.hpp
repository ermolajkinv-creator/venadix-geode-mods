#pragma once
#include "room.hpp"
#include <Geode/Geode.hpp>

namespace scenery {
using Values=std::map<uint16_t,room::Bytes>;

// Read only starting colours from the saved level settings. The runtime effect
// manager also contains colour triggers and transient editor playback state.
inline Values read(LevelEditorLayer* ed) {
    Values out;
    auto* s=ed->m_levelSettings;
    if(!s || !s->m_effectManager)return out;
    auto art=[&](room::Art key,int id){
        if(id>=0 && id<=255)out[key]={uint8_t(id)};
    };
    art(room::Background,s->m_backgroundIndex);art(room::Ground,s->m_groundIndex);
    art(room::Middleground,s->m_middleGroundIndex);art(room::GroundLine,s->m_groundLineIndex);
    auto const& actions=s->m_effectManager->m_colorActionVector;
    for(unsigned id=1;id<=1014;++id){
        if(!room::paletteKey(id))continue;
        auto* a=id<actions.size()?actions[id]:nullptr;
        if(!a){
            if(id>=1000)out[id]={};
            continue;
        }
        auto c=a->m_fromColor;
        auto hsv=a->m_copyHSV;
        uint8_t flags=a->m_blending | (a->m_copyOpacity<<1) | (a->m_legacyHSV<<2) |
            (hsv.absoluteSaturation<<3) | (hsv.absoluteBrightness<<4);
        room::Bytes bytes{c.r,c.g,c.b,uint8_t(a->m_playerColor+1),flags};
        room::put(bytes,a->m_copyID,2);
        for(float f:{a->m_fromOpacity,hsv.h,hsv.s,hsv.v})room::put(bytes,std::bit_cast<uint32_t>(f),4);
        if(room::validSetting(id,bytes))out[id]=std::move(bytes);
    }
    return out;
}

inline void write(LevelSettingsObject* s,room::Setting const& field) {
    auto const& v=field.value;
    switch(field.key){
        case room::Background:s->m_backgroundIndex=v[0];return;
        case room::Ground:s->m_groundIndex=v[0];return;
        case room::Middleground:s->m_middleGroundIndex=v[0];return;
        case room::GroundLine:s->m_groundLineIndex=v[0];return;
    }
    auto* manager=s->m_effectManager;
    if(v.empty()){
        if(manager->colorExists(field.key))manager->removeColorAction(field.key);
        return;
    }
    auto* a=manager->getColorAction(field.key);
    room::Reader r{v,5};
    a->m_copyID=int(r.take(2));
    a->m_fromOpacity=a->m_toOpacity=a->m_currentOpacity=std::bit_cast<float>(uint32_t(r.take(4)));
    auto& hsv=a->m_copyHSV;
    for(auto* f:{&hsv.h,&hsv.s,&hsv.v})*f=std::bit_cast<float>(uint32_t(r.take(4)));
    a->m_fromColor=a->m_toColor=a->m_color={v[0],v[1],v[2]};
    a->m_playerColor=int(v[3])-1;a->m_blending=v[4]&1;a->m_copyOpacity=v[4]&2;
    a->m_legacyHSV=v[4]&4;hsv.absoluteSaturation=v[4]&8;hsv.absoluteBrightness=v[4]&16;
    a->m_copyColorCalculated=false;
    manager->colorActionChanged(a);
}
}
