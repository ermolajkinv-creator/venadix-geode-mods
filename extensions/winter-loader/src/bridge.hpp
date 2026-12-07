#pragma once
#include "manifest.hpp"
#include <Geode/Geode.hpp>

namespace wmod {
inline constexpr char loaderID[]="venadix.winter-loader";
inline constexpr char styleName[]="WMOD Material";
// Read once per style selection or generation pass. The palette and pixels are
// copied into the theme so changing packs cannot affect an in-flight edit.
inline Grid activeGrid(){
    auto* loader=geode::Loader::get()->getLoadedMod(loaderID);
    if(!loader)return defaultGrid();
    int revision=loader->getSavedValue<int>("material-revision",0);
    static int previous=-1;
    static Grid grid=defaultGrid();
    if(revision!=previous){
        auto p=parse(loader->getSavedValue<std::string>("material-data",""));
        grid=p && p->kind==Kind::Material?p->grid:defaultGrid();previous=revision;
    }
    return grid;
}
template<class Theme> Theme bind(Theme theme){
    if(theme.grid.valid()){
        theme.grid=activeGrid();
        theme.faceRGB=theme.grid.colors[0];
        theme.accentRGB=theme.grid.colors[theme.grid.colorCount-1];
        theme.secondaryRGB=theme.grid.colors[theme.grid.colorCount/2];
    }
    return theme;
}
}

