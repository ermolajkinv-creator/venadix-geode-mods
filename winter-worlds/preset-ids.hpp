#pragma once
#include "medieval.hpp"

namespace winter::world {
inline constexpr int firstMedieval=100;
inline constexpr int firstShowcase=firstMedieval+int(medieval::locations.size());
inline constexpr int externalMaterial=firstShowcase+3;
inline constexpr int routePaletteCount=externalMaterial+1;
constexpr bool medievalPalette(int id){return id>=firstMedieval && id<firstShowcase;}
}
