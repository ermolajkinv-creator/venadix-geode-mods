#pragma once

#include "styles.hpp"
#include "polygon.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

// Art is drawn on a unit tile. Clip it to the inset silhouette before decomposing it
// into Geometry Dash's native right-triangle decorations.
namespace relief {
    using geometry::Point;
    using geometry::Polygon;
    using geometry::cross;
    using geometry::clip;

    struct Stone {
        std::string_view body, plane, cut;
        float lift;
    };

    inline Stone material(styles::Style style) {
        using enum styles::Style;
        auto const& preset=styles::themes[int(style)];
        if (preset.layered()) {
            auto const& colors=preset.reliefColors;
            return {colors[0],colors[1],colors[2],material(preset.pattern).lift};
        }
        if (styles::themes[int(style)].platformScene()) {
            auto const& theme=styles::themes[int(style)];
            return {theme.face,theme.secondary,theme.glow,.55f};
        }
        switch (style) {
            case NightDesk: case AuroraRibbon: case AmberGlass: case PolarGradient: case ZodiacCobalt: case ZodiacNeon: case ZodiacRuins: case ZodiacEmber: case Foundry: case Dusk: case Noir: return {styles::themes[int(style)].face,styles::themes[int(style)].secondary,styles::themes[int(style)].glow,.55f};
            case Depressed: return {"-145a0.38a-0.78a1a1","-147a0.28a-0.56a1a1","-152a0.14a-0.36a1a1",.55f};
            case Harbor:   return {"-163a0.49a-0.78a1a1","-180a0.35a-0.49a1a1","34a0.53a-0.31a1a1",.60f};
            case Canyon:   return {"13a0.61a-0.64a1a1","19a0.59a-0.29a1a1","32a0.48a-0.17a1a1",.72f};
            case Bloom:    return {"-38a0.72a-0.35a1a1","-46a0.65a-0.16a1a1","-80a0.55a-0.12a1a1",.7f};
            case Prism:    return {"-77a0.70a-0.36a1a1","-83a0.68a-0.14a1a1","-76a0.43a-0.11a1a1",.8f};
            case Mint:     return {"173a0.58a-0.01a1a1","-28a0.77a0a1a1","-32a0.57a-0.12a1a1",.6f};
            case Lime:     return {"103a0.75a-0.66a1a1","89a0.76a-0.10a1a1","64a0.68a0a1a1",.8f};
            case Neon:     return {"-76a0.70a-0.74a1a1","-67a0.74a-0.59a1a1","-82a0.70a-0.68a1a1",.62f};
            case Dark:     return {"0a0a-0.82a1a1","0a0a-0.70a1a1","0a0a-0.77a1a1",.78f};
            case Winter: case Glacier:  return {"-152a0.82a-0.55a1a1","-166a0.69a-0.25a1a1","-143a0.75a-0.39a1a1",.89f};
            case Magma:    return {"10a0.66a-0.73a1a1","18a0.72a-0.58a1a1","5a0.62a-0.67a1a1",.62f};
            case Stars:    return {"-106a0.65a-0.79a1a1","-91a0.56a-0.68a1a1","-122a0.71a-0.73a1a1",.48f};
            case Synthwave:return {"-98a0.80a-0.53a1a1","-79a0.77a-0.32a1a1","-110a0.80a-0.40a1a1",.64f};
            case Copper:   return {"171a0.68a-0.76a1a1","174a0.61a-0.60a1a1","-170a0.62a-0.68a1a1",.57f};
            case Classic:  return {"-135a0.63a-0.64a1a1","-138a0.59a-0.47a1a1","-130a0.61a-0.56a1a1",.77f};
            case Inferno:  return {"-10a0.61a-0.79a1a1","-4a0.70a-0.62a1a1","-14a0.62a-0.73a1a1",.91f};
            case Solar:    return {"-126a0.96a-0.30a1a1","-134a0.88a-0.04a1a1","-123a0.89a-0.16a1a1",.97f};
        }
        return {};
    }
    inline Stone material(styles::Theme const& theme) {
        auto result=material(theme.style);
        if(theme.medieval()) {
            auto const& c=theme.reliefColors;
            return {c[0],c[1],c[2],result.lift};
        }
        return result;
    }


    // Independent samples in the level grid keep partial selections reproducible.
    inline std::uint32_t sample(std::int64_t x, std::int64_t y, unsigned salt) {
        auto n = (static_cast<std::uint64_t>(x) * 0x9e3779b97f4a7c15ULL) ^
                 (static_cast<std::uint64_t>(y) * 0xd1b54a32d192ed03ULL) ^ salt;
        n = (n ^ (n >> 30)) * 0xbf58476d1ce4e5b9ULL;
        n = (n ^ (n >> 27)) * 0x94d049bb133111ebULL;
        return static_cast<std::uint32_t>(n ^ (n >> 31));
    }

    inline float noise(std::int64_t x, std::int64_t y, unsigned salt) {
        return (sample(x,y,salt) & 0xffffu) / 65535.f;
    }

    namespace zodiac {
        // One focal diamond in each five-by-three cell region. Keep the chosen
        // cell away from the sides so diamonds on neighbouring tiles never touch.
        inline bool emberDiamond(std::int64_t col, std::int64_t row) {
            auto x=(col%5+5)%5, y=(row%3+3)%3;
            auto region=sample((col-x)/5,(row-y)/3,820);
            return x==1+region%3 && y==((region>>9)&1u);
        }
    }

    namespace inferno {
        enum class Terrain { Basalt, Fault, Pool };

        inline Terrain terrain(std::int64_t x, std::int64_t y) {
            // Every nine tiles contain all three materials. Vary their order, widths
            // and horizontal origin so rows of a structure do not line up like bricks.
            x += sample(0,y,41) % 9;
            int local = static_cast<int>((x % 9 + 9) % 9);
            auto band = sample((x-local)/9,y,17);
            int firstEnd = 2 + band % 3;
            int lastStart = 6 + (band >> 8) % 2;
            int slot = local < firstEnd ? 0 : local < lastStart ? 1 : 2;
            unsigned step = 1 + (band >> 13) % 2;
            return static_cast<Terrain>(((band >> 17) % 3 + slot * step) % 3);
        }

        inline unsigned spikeMotif(std::int64_t col, std::int64_t row) {
            constexpr unsigned orders[][4] = {
                {0,2,3,1}, {3,0,1,2}, {1,3,2,0}, {2,1,0,3},
                {1,0,2,3}, {0,3,1,2}, {2,0,3,1}, {3,2,1,0}
            };
            int local = static_cast<int>((col % 4 + 4) % 4);
            auto group = (col-local)/4;
            auto const& current = orders[sample(group,row,103)%8];
            // Swapping the first two leaves the last intact, so neighboring groups
            // can resolve their shared boundary without consulting the selection.
            if (local < 2 && current[0] == orders[sample(group-1,row,103)%8][3]) local = 1-local;
            return current[local];
        }

        inline float width(Terrain kind) {
            switch (kind) {
                case Terrain::Basalt: return 0.f;
                case Terrain::Fault: return .044f;
                case Terrain::Pool: return .34f;
            }
            return 0.f;
        }

        struct Section { float x, top, depth; };
        inline Section boundary(std::int64_t x, std::int64_t y) {
            float depth = (width(terrain(x-1,y)) + width(terrain(x,y))) * .5f;
            float height = .42f + .32f * noise(x,y,47);
            return {0.f,height,depth * (.80f + .34f * noise(x,y,49))};
        }

        template<class Paint>
        void landscape(std::int64_t x, std::int64_t y, styles::Theme const& theme, Stone stone, Paint& paint) {
            auto kind = terrain(x,y);
            auto left = boundary(x,y), right = boundary(x+1,y);
            right.x = 1.f;
            float bend = .28f + .43f * noise(x,y,53);
            float top = std::clamp((left.top+right.top)*.5f + .42f*(noise(x,y,59)-.5f),.30f,.85f);
            float depth = width(kind)*(.7f + .53f*noise(x,y,61));
            if (kind == Terrain::Pool) top = std::max(top,depth+.21f);
            Section middle{bend,top,depth};
            if (kind == Terrain::Basalt) {
                // Long cooled slabs lean away from the short, angular banks around lava.
                paint({{0,0},{1,0},{1,right.top},{0,left.top}},stone.body);
                paint({{bend-.23f,0},{bend+.05f,0},{bend+.19f,.77f}},stone.cut);
            } else {
                paint({{0,0},{bend,0},{0,left.top}},stone.body);
                paint({{0,left.top},{bend,0},{bend,top}},stone.plane);
                paint({{bend,0},{1,right.top},{bend,top}},stone.cut);
                paint({{bend,0},{1,0},{1,right.top}},stone.body);
            }

            // The ends use the same cross-section and colors on both sides of a seam.
            auto ribbon = [&](Section a, Section b) {
                if (a.depth+b.depth == 0.f) return;
                auto strip = [&](float low, float high, std::string_view tint) {
                    paint({{a.x,a.top-low*a.depth},{b.x,b.top-low*b.depth},
                           {b.x,b.top-high*b.depth},{a.x,a.top-high*a.depth}},tint);
                };
                strip(0,1,theme.glow);
                strip(.16f,.58f,theme.secondary);
            };
            ribbon(left,middle);
            ribbon(middle,right);

            float direction = sample(x,y,67)%2 ? 1.f : -1.f;
            if (kind == Terrain::Pool) {
                // Cooled rafts interrupt broad orange flows; only their upstream lip is lit.
                float cx=bend, cy=top-depth*.44f;
                if (sample(x,y,69)%3 == 0) {
                    paint({{cx-.16f,cy},{cx-.035f,cy+depth*.28f},{cx+.18f,cy},{cx+.055f,cy-depth*.21f}},stone.body);
                    paint({{cx-.16f,cy},{cx-.035f,cy+depth*.28f},{cx+.06f,cy+depth*.07f}},theme.accent);
                } else {
                    paint({{cx-.21f,cy},{cx,cy+depth*.15f},{cx+.22f,cy+depth*.07f},{cx+.02f,cy-depth*.07f}},theme.accent);
                }
            } else if (kind == Terrain::Fault) {
                float dx = direction*(.11f+.12f*noise(x,y,71));
                Point fork{bend+dx,std::min(.84f,top+.16f)}, tip{bend+dx*.55f,std::min(.97f,top+.43f)};
                paint({{bend-.045f,top-.016f},{bend+.046f,top},fork},theme.secondary);
                paint({{fork.x-.024f,fork.y},{fork.x+.024f,fork.y},tip},theme.glow);
                if (sample(x,y,73)%2) {
                    Point twig{std::clamp(fork.x+dx*.64f,.035f,.965f),fork.y+.073f};
                    paint({{fork.x,fork.y-.016f},{fork.x,fork.y+.024f},twig},theme.accent);
                }
            } else {
                // A large dark glass face and an occasional glowing inclusion leave quiet space.
                float crown = .71f + .16f * noise(x,y,79);
                paint({{bend-.19f,.19f},{bend+.025f,crown},{bend+.11f,.35f}},stone.plane);
                if (sample(x,y,83)%3 == 0)
                    paint({{bend+.028f,.36f},{bend+.068f,.58f},{bend+.084f,.44f}},theme.secondary);
            }
        }
    }

    // A column is a slice of a continuous design in level coordinates. The start and end
    // of each panel belong to both adjacent spans, including rows below the level origin.
    template<class Paint>
    void columnSurface(styles::Theme const& theme, std::int64_t col, std::int64_t row, Paint& paint) {
        using enum styles::Style;
        auto stone = material(theme);
        if (theme.style == Inferno) {
            auto vertical = [&](Polygon points, std::string_view tint) {
                for (auto& p : points) p = {1.f-p.y,p.x};
                paint(std::move(points),tint);
            };
            inferno::landscape(row,col,theme,stone,vertical);
            return;
        }
        unsigned salt = 131 + 19*static_cast<unsigned>(theme.style);
        auto phase = static_cast<int>(sample(col,0,salt)%4);
        auto shifted = row + phase;
        auto group = (shifted - ((shifted%4+4)%4))/4;
        auto start = [&](std::int64_t g) { return 4*g + static_cast<int>(sample(col,g,salt+1)%3) - phase; };
        if (row < start(group)) --group;
        auto bottom = start(group);
        float height = static_cast<float>(start(group+1)-bottom);
        float index = static_cast<float>(row-bottom);
        auto draw = [&](Polygon points, std::string_view tint) {
            for (auto& p : points) p.y = p.y*height-index;
            paint(std::move(points),tint);
        };
        auto axis = [&](std::int64_t g) { return .27f + .46f*noise(col,g,salt+2); };
        float foot = axis(group), head = axis(group+1);
        float shoulder = .27f+.42f*noise(col,group,salt+3);
        float bend = .32f+.32f*noise(col,group,salt+4);
        bool right = sample(col,group,salt+5)%2;
        float reach = right ? .80f : .20f;

        // End widths and centers match at y=0/1. Extra pieces stay inside their panel.
        auto ribbon = [&](float lo, float hi, std::string_view tint) {
            draw({{foot+lo,0},{foot+hi,0},{shoulder+hi,bend},{shoulder+lo,bend}},tint);
            draw({{shoulder+lo,bend},{shoulder+hi,bend},{head+hi,1},{head+lo,1}},tint);
        };
        auto lens = [&](float x,float y,float rx,float ry,std::string_view tint) {
            draw({{x-rx,y},{x,y-ry},{x+rx,y},{x,y+ry}},tint);
        };
        switch (theme.pattern) {
            case styles::Style::ZodiacCobalt: case styles::Style::ZodiacNeon: case styles::Style::ZodiacRuins: case styles::Style::ZodiacEmber: case styles::Style::Depressed: case styles::Style::Harbor: case styles::Style::Canyon: case styles::Style::Foundry: case styles::Style::Dusk: case styles::Style::Noir: return;
            case Dark:
                ribbon(-.13f,.11f,stone.body);
                ribbon(-.13f,-.104f,stone.plane);
                lens(shoulder,bend,.17f,.20f,theme.secondary);
                lens(shoulder,bend,.135f,.17f,stone.cut);
                lens(shoulder,bend,.045f,.061f,theme.glow);
                break;
            case Classic: {
                float spring = bend-.14f;
                draw({{.14f,.09f},{.22f,.13f},{.22f,spring},{.14f,bend}},stone.plane);
                draw({{.14f,bend},{.22f,spring},{shoulder,.85f},{shoulder,.94f}},theme.secondary);
                draw({{shoulder,.94f},{shoulder,.85f},{.78f,spring},{.86f,bend}},stone.plane);
                draw({{.78f,spring},{.86f,bend},{.86f,.09f},{.78f,.13f}},stone.cut);
                lens(shoulder,.86f,.035f,.045f,theme.accent);
                break;
            }
            case Copper: {
                float tap = .13f+.12f*noise(col,group,salt+6);
                draw({{foot-.034f,0},{foot+.034f,0},{foot+.034f,bend},{foot-.034f,bend}},theme.secondary);
                draw({{foot-.034f,bend},{foot+.034f,bend},{head+.034f,bend+tap},{head-.034f,bend+tap}},theme.secondary);
                draw({{head-.034f,bend+tap},{head+.034f,bend+tap},{head+.034f,1},{head-.034f,1}},theme.secondary);
                lens(head,bend+tap,.092f,.042f,theme.accent);
                break;
            }
            case Magma:
                ribbon(-.16f,.15f,stone.plane);
                for (int i=0,n=right?2:4;i<n;++i) {
                    float y=bend-.15f+i*.072f;
                    draw({{.22f,y},{.68f,y+.065f},{.72f,y+.10f},{.26f,y+.04f}},i%2 ? theme.secondary : theme.glow);
                }
                break;
            case Neon:
                ribbon(-.12f,.09f,stone.plane);
                ribbon(-.12f,-.085f,theme.glow);
                lens(shoulder,bend,.11f,.13f,theme.secondary);
                lens(shoulder,bend,.065f,.078f,theme.frame);
                break;
            case Winter: case Glacier:
                draw({{.10f,.16f},{shoulder,.91f},{reach,bend}},stone.plane);
                draw({{reach,bend},{shoulder,.91f},{.91f,.14f}},stone.cut);
                draw({{.10f,.16f},{shoulder,.91f},{shoulder-.042f,.72f}},theme.glow);
                lens(.52f,.22f,.086f,.16f,theme.secondary);
                break;
            case Stars:
                ribbon(-.012f,.012f,theme.secondary);
                lens(shoulder,bend,.10f,.037f,theme.glow);
                draw({{shoulder,bend-.008f},{reach,.79f},{shoulder,bend+.008f}},theme.secondary);
                lens(reach,.79f,.05f,.021f,theme.accent);
                break;
            case Synthwave:
                draw({{.04f,.08f},{shoulder,bend+.25f},{.87f,.08f}},stone.plane);
                draw({{shoulder,bend+.25f},{.87f,.08f},{shoulder+.10f,.13f}},theme.frame);
                for (int i=0;i<3;++i) {
                    float y=.16f+i*.080f, inset=i*.068f;
                    draw({{.18f+inset,y},{.82f-inset,y},{.79f-inset,y+.014f},{.21f+inset,y+.014f}},theme.secondary);
                }
                break;
            case Bloom:
                ribbon(-.18f,.09f,stone.cut);
                draw({{0,.06f},{shoulder,bend+.28f},{1,.06f}},stone.body);
                draw({{shoulder,bend+.28f},{1,.06f},{shoulder+.18f,.17f}},stone.plane);
                draw({{.03f,.01f},{reach,bend},{.91f,.01f}},theme.accent);
                break;
            case Prism:
                ribbon(-.20f,.12f,theme.accent);
                ribbon(.01f,.12f,theme.secondary);
                draw({{.02f,bend+.12f},{.23f,bend+.23f},{.02f,.91f}},stone.plane);
                break;
            case Mint:
                ribbon(-.20f,.17f,theme.secondary);
                ribbon(-.105f,-.035f,theme.accent);
                break;
            case Lime:
                ribbon(-.17f,.18f,stone.body);
                draw({{shoulder-.16f,.86f},{shoulder+.16f,.86f},{shoulder+.16f,bend},{shoulder,bend-.14f},{shoulder-.16f,bend}},theme.glow);
                draw({{shoulder-.16f,.86f},{shoulder-.085f,.86f},{shoulder-.085f,bend-.052f},{shoulder-.16f,bend}},theme.accent);
                break;
            case Solar:
                ribbon(-.23f,.22f,theme.accent);
                ribbon(.07f,.22f,theme.secondary);
                draw({{shoulder-.23f,bend},{shoulder+.07f,bend},{head+.07f,1}}, "45a0.95a-0.04a1a1");
                break;
            case Inferno: break;
        }
    }

    template<class Paint>
    void surface(styles::Theme const& theme, std::int64_t col, std::int64_t row, bool spike, Paint emit, bool legacy = false, bool upright = false) {
        using enum styles::Style;
        auto stone = material(theme);
        auto phase = [](std::int64_t v, int n) { return static_cast<int>((v % n + n) % n); };
        auto salt = 421u + 17u*static_cast<unsigned>(theme.style);
        if (spike) {
            float split = legacy ? (phase(col+3*row,2) ? .31f : .62f) : .19f+.62f*noise(col,row,salt);
            bool glint = sample(col,row,salt+1)%3 == 0;
            if (theme.flatSilhouette()) {
                auto bright = theme.style == Mint ? theme.secondary : theme.accent;
                if (theme.style == Bloom || (theme.style == Lime && (legacy ? phase(col,3)!=1 : !glint))) bright = stone.body;
                if (legacy) split = .66f;
                emit({{0,0},{.5f,1},{split,0}},bright);
                if (theme.style == Prism || (!legacy && glint))
                    emit({{split,0},{.5f,1},{1,0}},!legacy && glint ? stone.plane : theme.secondary);
            } else {
                bool warm = theme.style == Solar;
                emit({{.04f,0},{.5f,1},{split,0}},warm ? theme.accent : stone.plane);
                emit({{split,0},{.5f,1},{.97f,0}},warm ? theme.secondary : stone.cut);
            }
            return;
        }
        if (theme.style == Inferno) {
            inferno::landscape(col,row,theme,stone,emit);
            return;
        }
        if (!legacy && (theme.pattern == Dark || theme.style == Classic || theme.pattern == Copper || theme.pattern == Magma)) {
            // A separate shelf carries its own run of inlays, keyed by its height.
            auto alongShelf = [&](Polygon poly,std::string_view tint) {
                for (auto& p : poly) p = {p.y,1.f-p.x};
                emit(std::move(poly),tint);
            };
            columnSurface(theme,row,col,alongShelf);
            return;
        }
        // The lane's phase and silhouette vary with height. Every tile across a single
        // horizontal platform uses the same transform, keeping adjoining endpoints aligned.
        if (!legacy) col += sample(0,row,salt+2)%107;
        float scale = .69f+.35f*noise(0,row,salt+3);
        bool ceiling = (sample(0,row,salt+4)&1) != 0;
        auto paint = [&](Polygon poly,std::string_view tint) {
            if (!legacy) for (auto& p : poly) p.y = ceiling ? 1.f-p.y*scale : p.y*scale;
            emit(std::move(poly),tint);
        };
        auto seed = col + 3*row;
        // Each shared grid edge samples exactly the same height from either side.
        constexpr float profile[]{.24f,.49f,.90f,.60f,.33f,.58f,.75f,.32f,.19f,.68f,.47f};
        auto height = [&](int offset) { return .09f + stone.lift * profile[phase(seed+offset,11)]; };
        float left = height(0), right = height(1);
        float ridge = .26f + .105f * phase(seed,5);
        // Turn the panel flutes along the horizontal platform.
        auto panel = [&](Polygon points, std::string_view tint) {
            if (!upright) for (auto& p : points) p = {1.f-p.y,p.x};
            paint(std::move(points),tint);
        };
        switch (theme.pattern) {
            case styles::Style::ZodiacCobalt: case styles::Style::ZodiacNeon: case styles::Style::ZodiacRuins: case styles::Style::ZodiacEmber: case styles::Style::Depressed: case styles::Style::Harbor: case styles::Style::Canyon: case styles::Style::Foundry: case styles::Style::Dusk: case styles::Style::Noir: return;
            case Bloom: {
                // Mauve mountains share endpoints across a run of adjacent blocks.
                constexpr float peaks[]{.12f,.73f,.25f,.41f,.88f,.17f,.35f};
                float a = peaks[phase(seed,7)], b = peaks[phase(seed+1,7)];
                paint({{0,0},{1,0},{1,b},{0,a}},stone.body);
                paint({{0,a},{.66f,0},{1,b}},stone.plane);
                if (phase(col,5)==1) {
                    paint({{.12f,1},{.85f,1},{.85f,.38f},{.51f,.06f},{.12f,.37f}},theme.accent);
                    paint({{.51f,.06f},{.85f,.38f},{.85f,1},{.65f,1}},stone.cut);
                }
                return;
            }
            case Prism: {
                // A broad two-tone amber slash runs through the amethyst faces.
                paint({{0,0},{1,0},{1,.76f}},stone.plane);
                paint({{0,0},{1,.76f},{.22f,1}},stone.body);
                float band = 1.25f-phase(col-row,5);
                paint({{band,0},{band+1.30f,0},{band+2.30f,1},{band+1.f,1}},theme.accent);
                paint({{band+.68f,0},{band+1.30f,0},{band+2.30f,1},{band+1.68f,1}},theme.secondary);
                return;
            }
            case Mint: {
                // Fold the pink ribbon across the grid and carry its white piping through each bend.
                paint({{0,0},{1,0},{1,.46f}},stone.body);
                constexpr float turns[]{.16f,.86f,1.56f,.86f};
                for (int repeat : {0,2}) {
                    float floor = float(phase(row,2)-repeat);
                    float a = turns[phase(col,4)]-floor, b = turns[phase(col+1,4)]-floor;
                    paint({{0,a-.22f},{1,b-.22f},{1,b+.22f},{0,a+.22f}},theme.secondary);
                    paint({{0,a-.11f},{1,b-.11f},{1,b-.035f},{0,a-.035f}},theme.accent);
                }
                return;
            }
            case Lime: {
                // Broad, low-contrast folds support a chartreuse shaft with a pointed end.
                paint({{0,0},{1,0},{1,.12f+.45f*right},{0,.12f+.45f*left}},stone.body);
                if (phase(col,3)==1) {
                    float stop = phase(row,3)==0 ? .19f : 0.f;
                    paint({{.14f,1},{.86f,1},{.86f,stop},{.50f,0},{.14f,stop}},theme.glow);
                    paint({{.14f,1},{.46f,1},{.46f,stop},{.14f,stop}},theme.accent);
                }
                return;
            }
            case Dark: {
                panel({{.12f,0},{.26f,0},{.26f,1},{.12f,1}},stone.body);
                panel({{.12f,.03f},{.20f,.17f},{.20f,.86f},{.12f,.97f}},stone.plane);
                panel({{.27f,0},{.30f,0},{.30f,1},{.27f,1}},"0a0a-0.57a1a1");
                panel({{.70f,0},{.84f,.16f},{.84f,.86f},{.70f,1}},stone.cut);
                if (phase(seed,3)==1) {
                    panel({{.78f,.26f},{.83f,.48f},{.78f,.69f},{.73f,.48f}},"0a0a-0.36a1a1");
                    panel({{.78f,.32f},{.81f,.48f},{.78f,.60f}},theme.face);
                }
                return;
            }
            case Copper:
                panel({{.11f,0},{.34f,0},{.34f,.68f},{.21f,.83f},{.11f,.83f}},stone.body);
                panel({{.11f,.83f},{.21f,.83f},{.22f,.885f},{.11f,.885f}},stone.plane);
                panel({{.21f,.83f},{.34f,.68f},{.34f,.745f},{.22f,.885f}},stone.plane);
                panel({{.66f,.23f},{.74f,.31f},{.74f,1},{.66f,1}},stone.cut);
                return;
            case Classic:
                panel({{.16f,.08f},{.27f,.19f},{.27f,.81f},{.16f,.93f}},stone.plane);
                panel({{.27f,.19f},{.75f,.19f},{.85f,.09f},{.16f,.09f}},stone.body);
                panel({{.75f,.19f},{.85f,.09f},{.85f,.91f},{.75f,.81f}},stone.cut);
                return;
            case Magma:
                panel({{.11f,.05f},{.36f,.05f},{.36f,.66f},{.11f,.91f}},stone.plane);
                panel({{.11f,.91f},{.36f,.66f},{.36f,.75f},{.12f,.99f}},stone.body);
                panel({{.65f,.32f},{.87f,.10f},{.87f,.94f},{.65f,.94f}},stone.cut);
                return;
            case Neon:
                paint({{0,left},{1,right},{1,right+.16f},{0,left+.16f}},stone.plane);
                paint({{0,left+.16f},{1,right+.16f},{1,right+.185f},{0,left+.185f}},stone.cut);
                return;
            case Stars:
                paint({{0,left},{1,right},{1,right+.18f},{0,left+.075f}},stone.body);
                paint({{0,left+.075f},{1,right+.18f},{1,right+.215f}},stone.cut);
                return;
            case Synthwave: {
                auto valley = .50f*(left+right)+.17f;
                paint({{0,0},{1,0},{1,right},{ridge,valley},{0,left}},stone.body);
                paint({{0,0},{1,0},{1,right*.55f},{0,left*.55f}},stone.cut);
                return;
            }
            case Solar: {
                paint({{0,0},{1,0},{1,right},{0,left}},stone.body);
                paint({{0,left},{ridge,0},{1,right}},stone.plane);
                float offset = .5f*phase(2*col-row,14);
                float a = 2.05f-offset, b = 4.35f-offset;
                Polygon sun{{a,0},{b,0},{b+.5f,1},{a+.5f,1}};
                paint(sun,"45a0.95a-0.04a1a1");
                paint({{a,0},{a+.55f,0},{a+1.05f,1},{a+.5f,1}},theme.accent);
                paint(clip({{0,left},{ridge,0},{1,right}},sun),"38a0.82a-0.08a1a1");
                return;
            }
            case Inferno: return;
            case Winter: case Glacier: break;
        }
        paint({{0,0},{ridge,0},{0,left}}, stone.body);
        paint({{0,left},{ridge,0},{1,right}}, stone.plane);
        paint({{ridge,0},{1,0},{1,right}}, stone.cut);
    }
}
