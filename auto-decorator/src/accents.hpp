#pragma once

#include "styles.hpp"
#include "../../winter-worlds/engraving.hpp"
#include <cmath>
#include <numbers>

namespace accents {
    // Inset and widths are fractions of the shorter side. A zero width leaves the
    // flat styles open for small edge reflections in their own palettes.
    struct EdgeFinish {
        float inset, rail, secondRail;
        std::string_view metal, reflection;
    };

    inline EdgeFinish edgeFinish(styles::Theme const& t) {
        using enum styles::Style;
        switch (t.pattern) {
            case ZodiacCobalt: case ZodiacNeon: case ZodiacRuins: case ZodiacEmber: case Depressed: case Harbor: case Canyon: case Foundry: case Dusk: case Noir: return {.10f,.02f,0,t.frame,t.glow};
            case Dark:      return {.135f,.041f,.024f,"0a0a-0.48a1a1",t.glow};
            case Classic:   return {.160f,.028f,0,t.secondary,t.accent};
            case Winter: case Glacier:   return {.104f,.022f,0,t.secondary,t.accent};
            case Magma:     return {.133f,.035f,.019f,"8a0.73a-0.59a1a1",t.glow};
            case Copper:    return {.124f,.022f,0,t.frame,t.secondary};
            case Neon:      return {.134f,.025f,0,t.secondary,t.accent};
            case Stars:     return {.112f,.014f,0,t.frame,t.glow};
            case Synthwave: return {.113f,.021f,0,t.frame,t.secondary};
            case Inferno:   return {.110f,.025f,0,"3a0.69a-0.58a1a1",t.secondary};
            case Solar:     return {.082f,0,0,t.frame,t.accent};
            case Bloom:     return {.093f,0,0,t.glow,t.accent};
            case Prism:     return {.105f,0,0,t.secondary,t.accent};
            case Mint:      return {.098f,0,0,t.secondary,t.accent};
            case Lime:      return {.095f,0,0,t.glow,t.accent};
        }
        return {};
    }

    // A plate has a larger emblem and a smaller companion mark. The caller orients
    // and scales both within the actual face, including the incircle of a ramp.
    template<class Stroke,class Disc>
    void emblem(styles::Theme const& t,bool focal,bool reverse,Stroke line,Disc disc) {
        using enum styles::Style;
        auto a=t.accent, b=t.secondary, g=t.glow, f=t.frame;
        if (t.medieval()) {
            winter::medieval::engrave(t.medievalIndex(),focal,reverse,
                [&](float x,float y,float u,float v,float width,int ink){ line(x,y,u,v,width,ink?b:a); },
                [&](float x,float y,float size,int ink){ disc(x,y,size,ink?b:a); });
            return;
        }
        if (t.world()) {
            winter::world::engrave(t.worldIndex(), focal, reverse,
                [&](float x,float y,float u,float v,float width,int ink) { line(x,y,u,v,width,ink ? b : a); },
                [&](float x,float y,float size,int ink) { disc(x,y,size,ink ? b : a); });
            return;
        }
        auto kite = [&](float x,float y,float w,float h,std::string_view tint) {
            line(x-w,y,x,y+h,.043f,tint); line(x,y+h,x+w,y,.043f,tint);
            line(x+w,y,x,y-h,.043f,tint); line(x,y-h,x-w,y,.043f,tint);
        };
        switch (t.emblem) {
            case Tabby:
                line(-.20f,-.15f,-.20f,.15f,.08f,t.frame);
                line(-.20f,.15f,.07f,.15f,.05f,t.glow);
                if (focal) disc(.18f,-.12f,.09f,t.accent);
                return;
            case BlackBlizzard:
                line(-.22f,-.12f,.20f,.09f,.035f,t.secondary);
                line(-.18f,-.07f,-.04f,.00f,.020f,t.accent);
                if (focal) disc(.18f,.09f,.06f,t.glow);
                return;
            case Winter: {
                if (!focal) { kite(0,0,.08f,.14f,g); return; }
                for (int i=0;i<6;++i) {
                    float angle=(i+.5f)*std::numbers::pi_v<float>/3.f;
                    float x=std::cos(angle), y=std::sin(angle);
                    line(.045f*x,.045f*y,.30f*x,.30f*y,.027f,g);
                    for (float side : {-1.f,1.f})
                        line(.175f*x,.175f*y,.22f*x-side*.069f*y,.22f*y+side*.069f*x,.021f,a);
                }
                disc(0,0,.076f,a);
                return;
            }
            case ZodiacCobalt:
                line(-.13f,-.23f,-.13f,.23f,.055f,g);
                if (focal) line(-.04f,-.16f,-.04f,.12f,.027f,a);
                return;
            case ZodiacNeon:
                line(-.20f,0,.13f,0,.035f,b);
                disc(.15f,0,.095f,g);
                if (focal) disc(.26f,0,.043f,a);
                return;
            case ZodiacRuins:
                line(-.26f,-.095f,-.015f,-.095f,.08f,b);
                line(-.13f,.035f,.17f,.035f,.085f,f);
                return;
            case ZodiacEmber:
                kite(0,0,.24f,.24f,a);
                if (focal) kite(0,0,.16f,.16f,b);
                return;
            case Foundry:
                line(-.25f,-.11f,.25f,-.11f,.047f,t.secondary);
                for(int i=-1;i<=1;++i)line(i*.13f-.048f,-.07f,i*.13f+.035f,.15f,.035f,t.glow);
                if(focal)disc(.25f,.15f,.065f,t.accent);
                break;
            case Dusk:
                line(-.24f,0,0,.20f,.046f,t.glow);
                line(0,.20f,.24f,0,.046f,t.secondary);
                line(.24f,0,0,-.20f,.040f,t.accent);
                line(0,-.20f,-.24f,0,.042f,t.secondary);
                break;
            case Noir:
                line(-.23f,.18f,-.23f,-.14f,.038f,t.accent);
                line(-.23f,-.14f,.17f,-.14f,.036f,t.glow);
                if(focal)line(.14f,.16f,.25f,.16f,.032f,t.secondary);
                break;
            case Depressed:
                line(-.30f,-.19f,-.30f,.20f,.045f,b);
                line(-.30f,.20f,.18f,.20f,.038f,g);
                for (int i=0;i<(focal?3:2);++i) {
                    float x=-.21f+.14f*i;
                    line(x,-.09f,x,.055f,.072f,i==1?a:b);
                }
                break;
            case Harbor:
                line(-.30f,-.16f,-.17f,.19f,.045f,b);
                line(-.20f,.17f,.29f,.25f,.041f,g);
                line(.20f,.21f,.20f,-.12f,.022f,b);
                if (focal) line(.20f,-.12f,.13f,-.155f,.04f,a);
                break;
            case Canyon:
                for(int i=0;i<(focal?3:2);++i) {
                    float y=-.19f+.137f*i;
                    line(-.28f,y,-.045f,y+.085f,.045f,b);
                    line(-.045f,y+.085f,.24f,y+.05f,.036f,i==2?a:g);
                }
                break;
            case Dark:
                if (focal) {
                    auto steel="0a0a-0.61a1a1";
                    for (int i=0;i<3;++i) {
                        float angle=(i*60.f+(reverse?15.f:0.f))*std::numbers::pi_v<float>/180.f;
                        float x=.35f*std::cos(angle),y=.35f*std::sin(angle);
                        line(-x,-y,x,y,.142f,steel);
                    }
                    disc(0,0,.58f,steel); disc(0,0,.325f,t.face,1);
                    disc(-.024f,.025f,.115f,b,2);
                } else {
                    line(-.28f,.13f,.14f,.13f,.043f,b);
                    line(-.14f,.01f,.28f,.01f,.064f,"0a0a-0.56a1a1");
                    line(.20f,.13f,.30f,.13f,.040f,a);
                }
                break;
            case Classic:
                if (focal) {
                    kite(0,0,.28f,.29f,b); kite(0,0,.16f,.16f,f);
                    disc(0,0,.10f,a,1);
                } else {
                    line(-.29f,-.09f,-.12f,.08f,.052f,b);
                    line(-.12f,.08f,.23f,.08f,.052f,b);
                    disc(.24f,.08f,.094f,a,1);
                }
                break;
            case Glacier:
                line(-.27f,-.19f,.04f,.28f,.055f,b);
                line(.04f,.28f,.17f,-.055f,.044f,g);
                line(.17f,-.055f,-.27f,-.19f,.040f,f);
                if (focal) {
                    line(-.27f,-.19f,.026f,.081f,.041f,a);
                    line(.18f,.14f,.30f,.23f,.037f,a);
                }
                break;
            case Magma:
                for (int i=0;i<(focal?4:2);++i) {
                    float x=-.26f+.14f*i;
                    line(x,-.18f,x+.15f,.16f,.088f,"5a0.7a-0.60a1a1");
                    line(x+.018f,-.14f,x+.095f,.065f,.048f,i%2?b:g,1);
                }
                break;
            case Copper:
                line(-.32f,-.14f,-.13f,-.14f,.048f,b);
                line(-.13f,-.14f,.07f,.08f,.048f,b);
                line(.07f,.08f,.28f,.08f,.048f,b);disc(.28f,.08f,.125f,a,1);
                if (focal) {
                    line(-.22f,.19f,-.068f,.19f,.037f,g);
                    line(-.068f,.19f,.036f,.30f,.037f,g);disc(.036f,.30f,.068f,g,1);
                }
                break;
            case Neon:
                for (int i=0;i<(focal?2:1);++i) {
                    float x=-.21f+i*.23f;
                    line(x,-.18f,x+.16f,0,.067f,i?b:g);
                    line(x+.16f,0,x,.18f,.067f,i?b:g);
                }
                line(-.30f,-.25f,-.05f,-.25f,.032f,a);
                break;
            case Stars:
                line(-.29f,-.14f,.015f,.12f,.028f,b);
                line(.015f,.12f,.28f,.045f,.028f,b);
                disc(-.29f,-.14f,.105f,g,1);disc(.015f,.12f,.13f,a,1);
                disc(.28f,.045f,.077f,g,1);
                if (focal) {
                    line(.015f,.12f,-.115f,.28f,.023f,b);
                    disc(-.115f,.28f,.069f,b,1);disc(.21f,-.21f,.048f,a,1);
                }
                break;
            case Synthwave:
                if (focal) {
                    disc(-.08f,.045f,.46f,b);
                    for(int i=0;i<3;++i) {
                        float y=.01f-i*.06f;
                        line(-.275f+i*.027f,y,.115f-i*.027f,y,.030f,t.face,1);
                    }
                }
                line(-.31f,-.22f,-.04f,-.035f,.043f,g,2);
                line(-.04f,-.035f,.16f,-.17f,.043f,g,2);
                line(.16f,-.17f,.30f,-.08f,.036f,a,2);
                break;
            case Inferno:
                line(-.32f,-.22f,-.11f,.02f,.066f,g);
                line(-.11f,.02f,.074f,-.036f,.063f,b);
                line(.074f,-.036f,.26f,.27f,.043f,b);
                if (focal) {
                    line(.04f,-.025f,-.04f,.19f,.034f,a,1);
                    line(-.04f,.19f,.035f,.30f,.026f,g);disc(.29f,.14f,.056f,a);
                }
                break;
            case Solar:
                if (focal) {
                    disc(-.045f,.025f,.46f,a);
                    disc(.023f,.065f,.33f,t.face,1);
                }
                for (int i=0;i<2;++i)line(.11f+i*.092f,-.19f,.19f+i*.092f,-.09f,.043f,b,2);
                break;
            case Bloom:
                if (focal) {
                    disc(-.09f,.04f,.35f,b);disc(.085f,.12f,.24f,g);
                    disc(.22f,.22f,.075f,a,1);
                } else {
                    line(-.24f,-.09f,-.085f,.11f,.082f,b);
                    disc(.07f,.17f,.10f,a);
                }
                break;
            case Prism:
                kite(-.075f,.015f,focal?.24f:.15f,focal?.28f:.18f,a);
                line(.07f,-.22f,.27f,.055f,.064f,b);
                if (focal)line(-.27f,.22f,-.18f,.30f,.042f,g);
                break;
            case Mint:
                disc(-.07f,.035f,focal?.45f:.29f,b);
                disc(-.07f,.035f,focal?.295f:.16f,t.face,1);
                line(.14f,-.22f,.29f,-.06f,.054f,a,2);
                if (focal)disc(.22f,.18f,.085f,a,2);
                break;
            case Lime:
                for (int i=0;i<(focal?3:2);++i) {
                    float x=-.21f+.16f*i, y=.22f-.078f*i;
                    line(x,-.16f,x+.085f,y,.074f,i==0?a:g);
                }
                if (focal)disc(.23f,-.17f,.075f,a);
                break;
        }
        if (!focal || t.realistic()) return;
        // Small material marks occupy the quiet corner of a focal emblem.
        float x=reverse?.22f:-.22f;
        switch (t.pattern) {
            case Dark: case Classic: case Copper: case Magma:
                disc(x,-.29f,.105f,f,1);
                disc(x-.012f,-.276f,.038f,a,2);
                line(x+.071f,-.286f,x+.139f,-.286f,.022f,b,1);
                break;
            case Neon: case Stars: case Synthwave: case Solar:
                line(x-.081f,-.259f,x+.081f,-.259f,.023f,g,1);
                line(x,-.327f,x,-.191f,.028f,a,2);
                disc(x+.109f,-.299f,.040f,b,1);
                break;
            case Winter: case Glacier: case Inferno: case Prism:
                line(x-.09f,-.305f,x-.012f,-.237f,.027f,b,1);
                line(x-.012f,-.237f,x+.080f,-.254f,.022f,g,1);
                line(x-.012f,-.237f,x+.008f,-.182f,.018f,a,2);
                break;
            case Bloom: case Mint: case Lime:
                line(x-.071f,-.282f,x+.039f,-.239f,.038f,b,1);
                disc(x+.078f,-.226f,.041f,a,2);
                break;
            default: break;
        }
    }

    // Coordinates are fractions of the spike width and height, measured from its base.
    template<class Stroke,class Disc>
    void spike(styles::Theme const& t,bool flipped,Stroke line,Disc dot) {
        using enum styles::Style;
        float s=flipped?-1.f:1.f;
        auto vee = [&](float span,float base,float tip,float weight,std::string_view l,std::string_view r) {
            line(-span,base,0,tip,weight,l);line(0,tip,span,base,weight,r);
        };
        switch (t.emblem) {
            case ZodiacCobalt:
                line(-s*.22f,.14f,0,.64f,.035f,t.glow);
                break;
            case ZodiacNeon:
                dot(0,.26f,.085f,t.glow);
                break;
            case ZodiacRuins: case ZodiacEmber:
                vee(.23f,.17f,.65f,.026f,t.accent,t.accent);
                break;
            case Foundry:
                line(-.21f,.18f,.21f,.18f,.048f,t.secondary);
                line(-.11f,.23f,0,.49f,.046f,t.accent);
                break;
            case Dusk:
                line(-.18f,.20f,0,.60f,.043f,t.glow);
                line(0,.60f,.09f,.39f,.033f,t.accent);
                break;
            case Noir:
                line(-s*.20f,.17f,0,.66f,.033f,t.accent);
                line(s*.09f,.17f,s*.16f,.17f,.029f,t.glow);
                break;
            case Depressed:
                line(-s*.25f,.14f,0,.82f,.029f,t.glow);
                line(-s*.12f,.40f,-s*.09f,.20f,.022f,t.accent);
                break;
            case Harbor:
                line(-s*.21f,.16f,0,.66f,.061f,t.secondary);
                for(int j=0;j<2;++j) line(-.12f+j*.03f,.15f+j*.13f,.13f-j*.035f,.23f+j*.13f,.037f,t.accent);
                break;
            case Canyon:
                for(int j=0;j<3;++j) {
                    float edge=.26f-j*.059f,y=.16f+.145f*j;
                    line(-edge,y,.015f,y+.052f,.034f,t.secondary);
                    line(.015f,y+.052f,edge,y+.031f,.025f,t.glow);
                }
                break;
            case Dark:
                vee(.235f,.135f,.64f,.036f,t.glow,t.accent);
                vee(.143f,.135f,.448f,.020f,t.secondary,t.glow);
                line(-.24f,.125f,.24f,.125f,.025f,t.secondary);break;
            case Classic: case Neon:
                vee(.21f,.16f,.56f,.035f,t.secondary,t.glow);
                line(-.12f,.13f,.12f,.13f,.027f,t.accent);break;
            case Winter: case Glacier: case Prism:
                line(-s*.24f,.15f,0,.67f,.032f,t.accent);
                line(0,.67f,s*.10f,.32f,.026f,t.secondary);
                line(s*.10f,.32f,-s*.24f,.15f,.025f,t.frame);break;
            case Stars: case Copper:
                line(-s*.20f,.18f,0,.38f,.021f,t.secondary);
                line(0,.38f,s*.093f,.45f,.022f,t.secondary);
                dot(-s*.20f,.18f,.061f,t.glow);dot(s*.093f,.45f,.054f,t.accent);break;
            case Inferno: case Magma:
                line(s*.24f,.12f,s*.083f,.29f,.045f,t.glow);
                line(s*.083f,.29f,s*.125f,.36f,.035f,t.secondary);
                line(s*.125f,.36f,s*.025f,.57f,.024f,t.accent);break;
            case Synthwave: case Solar:
                for (int i=0;i<3;++i) {
                    float half=.18f-i*.045f,y=.15f+i*.067f;
                    line(-half,y,half,y,.028f,i==2?t.accent:t.secondary);
                }
                break;
            case Bloom: case Mint: case Lime:
                line(-s*.24f,.13f,-s*.075f,.45f,.038f,t.accent);
                dot(s*.09f,.23f,.073f,t.glow);break;
        }
    }
}
