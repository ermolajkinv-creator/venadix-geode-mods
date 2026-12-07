#pragma once

#include "../../winter-worlds/preset-ids.hpp"
#include "../../extensions/winter-loader/src/grid.hpp"
#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace styles {
    enum class Style { Neon, Dark, Glacier, Magma, Stars, Synthwave, Copper, Classic, Inferno, Solar, Bloom, Prism, Mint, Lime, Depressed, Harbor, Canyon, Foundry, Dusk, Noir, ZodiacCobalt, ZodiacNeon, ZodiacRuins, ZodiacEmber, Winter, NightDesk, AuroraRibbon, AmberGlass, PolarGradient, AeroAquarium, AeroMeadow, AeroOrbit, AeroReef, AeroMetro, AeroCanopy, AeroTide, AeroCirrus, AeroPrism, AeroLagoon, BlackBlizzard, Tabby, AtlasBeacon, AtlasAlpine, AtlasObservatory, AtlasLantern, AtlasBridge, AtlasCave, AtlasOrbital, AtlasDistrict, AtlasSignal, AtlasLava, AtlasWind, AtlasRuins, AtlasPools, AtlasRelay, AtlasGlasshouse, AtlasPagoda, AtlasAurora, AtlasVault, AtlasTram, AtlasHall, WorldFirst, MedievalFirst = int(WorldFirst)+winter::world::firstMedieval, MechanicalShowdown=int(WorldFirst)+winter::world::firstShowcase, TabbySpectrum, BlizzardWhiteout, WmodMaterial };

    struct Theme {
        Style style;
        std::string_view name;
        int frameOrder, detailOrder;
        float rim, depth;
        std::string_view frame, face, glow, accent, secondary;

        // Geometry is shared within a family; the public style ID owns the saved
        // setting, deterministic variation and the z-orders used to recognize edits.
        Style pattern = style;
        Style emblem = pattern;
        std::array<std::string_view,3> reliefColors{};

        unsigned faceRGB = 0, accentRGB = 0, secondaryRGB = 0, skyRGB = 0;
        wmod::Grid grid{};
        constexpr bool world() const { return style >= Style::WorldFirst && style < Style::MedievalFirst; }
        constexpr unsigned worldIndex() const { return unsigned(style) - unsigned(Style::WorldFirst); }
        constexpr bool medieval() const { return style >= Style::MedievalFirst && style < Style::MechanicalShowdown; }
        constexpr unsigned medievalIndex() const { return unsigned(style)-unsigned(Style::MedievalFirst); }
        constexpr bool showcase() const { return style>=Style::MechanicalShowdown; }
        constexpr bool tileMaterial() const { return style>=Style::WorldFirst; }
        constexpr bool layered() const { return atlas() || tileMaterial(); }

        constexpr bool aero() const { return style >= Style::AeroAquarium && style <= Style::AeroLagoon; }

        constexpr bool atlas() const { return style>=Style::AtlasBeacon && style<=Style::AtlasHall; }
        constexpr bool platformScene() const { return aero() || style==Style::BlackBlizzard || style==Style::Tabby; }

        constexpr bool usesLandscape() const {
            return realistic() || zodiac() || studio() || platformScene() || tileMaterial();
        }

        constexpr bool studio() const { return style >= Style::NightDesk && style <= Style::PolarGradient; }

        constexpr bool realistic() const { return style >= Style::Depressed && style <= Style::Noir; }

        constexpr bool zodiac() const { return style >= Style::ZodiacCobalt && style <= Style::ZodiacEmber; }

        constexpr int zodiacHaloOrder() const { return 232 + 3*(int(style)-int(Style::ZodiacCobalt)); }

        // New panel faces cover the older emblem at +20..23, below the glow at +32.
        constexpr int landscapeOrder() const { return frameOrder+(tileMaterial() ? 24 : 0); }

        constexpr int spikeOrder() const {
            if (layered()) return frameOrder + 10;
            return realistic() ? frameOrder : 420 + 5 * static_cast<int>(style);
        }
        constexpr int accentOrder() const { return layered() ? frameOrder+20 : 500 + 4 * static_cast<int>(style); }
        constexpr int effectOrder() const {
            if (layered()) return frameOrder+32;
            if (style == Style::Tabby) return 1840;
            if (style == Style::BlackBlizzard) return 1810;
            if (aero()) return 1660 + 10 * (int(style) - int(Style::AeroAquarium));
            if (studio()) return 1300 + 10 * (int(style) - int(Style::NightDesk));
            if (style == Style::Winter) return 890;
            if (zodiac()) return 840 + 10 * (int(style)-int(Style::ZodiacCobalt));
            return 600 + 10 * int(style);
        }
        constexpr int pulseOrder() const { return layered() ? frameOrder+30 : 800 + static_cast<int>(style); }
        constexpr int sideOrder() const { return layered() ? frameOrder+26 : 400 + static_cast<int>(style); }
        constexpr int inlayOrder() const { return frameOrder + 2; }
        constexpr int reliefOrder() const { return frameOrder + (style == Style::Classic ? 1 : 2); }
        constexpr int motifOrder() const { return detailOrder; }

        constexpr bool flatSilhouette() const {
            return style == Style::Bloom || style == Style::Prism || style == Style::Mint || style == Style::Lime;
        }
        constexpr bool hasPattern() const {
            return pattern != Style::Dark && pattern != Style::Neon && pattern != Style::Classic;
        }
    };

    constexpr Theme makeWorldTheme(int index, std::string_view name, Style pattern, Style emblem,
        float rim, float depth, std::string_view frame, std::string_view face, std::string_view glow,
        std::string_view accent, std::string_view secondary, std::array<std::string_view,3> relief,
        unsigned faceRGB, unsigned accentRGB, unsigned secondaryRGB) {
        int order = 5100 + index * 48;
        return {static_cast<Style>(int(Style::WorldFirst) + index), name, order, order+5,
            rim, depth, frame, face, glow, accent, secondary, pattern, emblem, relief, faceRGB, accentRGB, secondaryRGB};
    }

    constexpr Theme medievalTheme(size_t i,size_t light=0) {
        using namespace winter::medieval;
        auto const& p=paints[i][light];
        int order=10100+int(i)*48;
        return {static_cast<Style>(int(Style::MedievalFirst)+int(i)),locations[i].name,order,order+5,
            .044f,.15f,p.ink[0].data(),p.ink[1].data(),p.ink[2].data(),p.ink[3].data(),p.ink[4].data(),
            Style::Copper,Style::Copper,{p.ink[5].data(),p.ink[6].data(),p.ink[7].data()},p.stone,p.accent,p.secondary,p.sky};
    }
    inline constexpr std::array showcasePaint{
        winter::medieval::paint({"Mechanical Showdown",0x182122,0x262a30,0x7d8786,0xa9fff2,0x2cccaa},winter::medieval::lighting[0]),
        winter::medieval::paint({"Tabby Spectrum",0x101220,0x16131e,0x534559,0xe5edff,0xd73078},winter::medieval::lighting[0]),
        winter::medieval::paint({"Black Blizzard 2",0x141419,0x242427,0x79787a,0xe2dfdf,0x939193},winter::medieval::lighting[0])
    };
    constexpr Theme showcaseTheme(int i,std::string_view name) {
        auto const& p=showcasePaint[i];
        int order=10700+i*48;
        return {static_cast<Style>(int(Style::MechanicalShowdown)+i),name,order,order+5,.04f,.16f,
            p.ink[0].data(),p.ink[1].data(),p.ink[2].data(),p.ink[3].data(),p.ink[4].data(),
            Style::Copper,Style::Dark,{p.ink[5].data(),p.ink[6].data(),p.ink[7].data()},p.stone,p.accent,p.secondary,p.sky};
    }
    constexpr Theme wmodTheme() {
        auto theme=showcaseTheme(0,"WMOD Material");
        theme.style=Style::WmodMaterial;
        theme.frameOrder=10844;theme.detailOrder=10849;
        theme.grid=wmod::defaultGrid();
        return theme;
    }
    inline constexpr std::array themes{
        Theme{Style::Neon, "Neon Lime", 294, 304, 0.10f, 0.32f,
              "92a0.78a0a1a1", "-77a0.66a-0.83a1a1", "92a0.80a-0.12a1a1", "85a0.34a0a1a1", "-75a0.56a-0.29a1a1"},
        Theme{Style::Dark, "Dark Minimal", 290, 303, 0.055f, 0.24f,
              "0a0a-0.18a1a1", "0a0a-0.88a1a1", "0a0a0a1a1", "0a0a-0.12a1a1", "0a0a-0.52a1a1"},
        Theme{Style::Glacier, "Glacier", 310, 314, 0.048f, 0.22f,
              "-170a0.65a-0.15a1a1", "-136a0.75a-0.78a1a1", "175a0.47a0a1a1", "-164a0.10a0a1a1", "-147a0.66a-0.04a1a1"},
        Theme{Style::Magma, "Magma Forge", 316, 320, 0.075f, 0.16f,
              "15a0.91a-0.42a1a1", "7a0.58a-0.86a1a1", "22a0.94a-0.01a1a1", "47a0.70a0a1a1", "6a0.90a-0.12a1a1"},
        Theme{Style::Stars, "Star Map", 322, 326, 0.035f, 0.17f,
              "-117a0.52a-0.37a1a1", "-121a0.67a-0.85a1a1", "-103a0.38a-0.05a1a1", "42a0.20a0a1a1", "-128a0.40a-0.18a1a1"},
        Theme{Style::Synthwave, "Synthwave", 328, 332, 0.064f, 0.25f,
              "-37a0.86a-0.12a1a1", "-84a0.73a-0.80a1a1", "-37a0.74a0a1a1", "22a0.60a0a1a1", "-75a0.63a-0.03a1a1"},
        Theme{Style::Copper, "Copper Signal", 334, 338, 0.048f, 0.105f,
              "177a0.72a-0.59a1a1", "-169a0.65a-0.85a1a1", "172a0.58a-0.31a1a1", "42a0.72a0a1a1", "21a0.70a-0.12a1a1"},
        Theme{Style::Classic, "Classic", 220, 226, 0.f, 0.f,
              "-140a0.45a-0.34a1a1", "-131a0.61a-0.75a1a1", "-151a0.26a-0.07a1a1", "40a0.63a0a1a1", "-135a0.58a-0.58a1a1"},
        Theme{Style::Inferno, "Inferno", 340, 344, .050f, .13f,
              "3a0.82a-0.60a1a1", "-14a0.55a-0.91a1a1", "9a0.95a-0.17a1a1", "46a0.65a0a1a1", "22a0.94a0a1a1"},
        Theme{Style::Solar, "Solar Cobalt", 346, 350, .026f, .075f,
              "-122a0.84a-0.35a1a1", "-121a0.90a-0.58a1a1", "-131a0.86a-0.10a1a1", "51a0.86a0a1a1", "38a0.91a0a1a1"},
        Theme{Style::Bloom, "Plum Bloom", 352, 356, 0.f, 0.f,
              "-35a0.57a-0.74a1a1", "-35a0.57a-0.74a1a1", "-51a0.52a0a1a1", "-84a0.45a0a1a1", "-39a0.61a-0.04a1a1"},
        Theme{Style::Prism, "Apricot Prism", 358, 362, 0.f, 0.f,
              "-79a0.83a-0.51a1a1", "-79a0.83a-0.51a1a1", "42a0.82a0a1a1", "48a0.72a0a1a1", "23a0.91a0a1a1"},
        Theme{Style::Mint, "Mint Pop", 364, 368, 0.f, 0.f,
              "160a0.63a-0.03a1a1", "160a0.63a-0.03a1a1", "-29a0.76a-0.02a1a1", "0a0a0a1a1", "-29a0.76a-0.02a1a1"},
        Theme{Style::Lime, "Lime Beam", 370, 374, 0.f, 0.f,
              "111a0.75a-0.75a1a1", "111a0.75a-0.75a1a1", "77a0.72a-0.02a1a1", "60a0.70a0a1a1", "95a0.78a-0.07a1a1"},
        Theme{Style::Depressed, "Depressed", 376, 383, .025f, .10f,
              "-146a0.208a-0.435a1a1", "-145a0.443a-0.725a1a1", "-153a0.219a-0.176a1a1", "36a0.461a-0.039a1a1", "-150a0.325a-0.518a1a1"},
        Theme{Style::Harbor, "Rainy Harbor", 384, 391, .025f, .10f,
              "-171a0.325a-0.529a1a1", "-164a0.472a-0.718a1a1", "-176a0.235a-0.216a1a1", "33a0.534a-0.067a1a1", "177a0.258a-0.392a1a1"},
        Theme{Style::Canyon, "Red Canyon", 392, 399, .025f, .10f,
              "14a0.612a-0.373a1a1", "9a0.548a-0.592a1a1", "24a0.546a-0.102a1a1", "35a0.380a-0.039a1a1", "19a0.577a-0.259a1a1"},
        Theme{Style::Foundry, "Society Foundry", 568, 575, .025f, .10f,
              "-136a0.16a-0.59a1a1","-132a0.21a-0.87a1a1","-142a0.12a-0.38a1a1","28a0.52a-0.07a1a1","-129a0.19a-0.67a1a1"},
        Theme{Style::Dusk, "Society Dusk", 576, 583, .025f, .10f,
              "-104a0.56a-0.55a1a1","-113a0.62a-0.89a1a1","-105a0.42a-0.18a1a1","-16a0.65a-0.10a1a1","-118a0.62a-0.65a1a1"},
        Theme{Style::Noir, "Society Noir", 584, 591, .025f, .10f,
              "-138a0.05a-0.66a1a1","-135a0.10a-0.96a1a1","-144a0.04a-0.18a1a1","-146a0.02a-0.05a1a1","-132a0.09a-0.76a1a1"},
        Theme{Style::ZodiacCobalt, "Circuit Cobalt", 250, 257, 0.f, 0.f,
              "-143a0.65a-0.56a1a1", "-143a0.72a-0.93a1a1", "-151a0.93a-0.03a1a1", "-145a0.15a-0.02a1a1", "-142a0.91a-0.52a1a1"},
        Theme{Style::ZodiacNeon, "Circuit Neon", 258, 265, 0.f, 0.f,
              "-74a0.69a-0.59a1a1", "-73a0.62a-0.95a1a1", "-65a0.79a-0.19a1a1", "-64a0.13a-0.07a1a1", "-68a0.82a-0.45a1a1"},
        Theme{Style::ZodiacRuins, "Wave Ruins", 266, 273, 0.f, 0.f,
              "-35a0.80a-0.56a1a1", "-38a0.76a-0.93a1a1", "-36a0.90a-0.20a1a1", "-33a0.12a-0.03a1a1", "-37a0.88a-0.73a1a1"},
        Theme{Style::ZodiacEmber, "Wave Ember", 274, 281, 0.f, 0.f,
              "9a0.95a-0.42a1a1", "0a0.69a-0.95a1a1", "14a0.99a-0.01a1a1", "24a0.065a-0.015a1a1", "4a0.98a-0.61a1a1"},
        Theme{Style::Winter, "Winter", 282, 288, .045f, .16f,
              "-151a0.53a-0.22a1a1", "-144a0.72a-0.80a1a1", "-164a0.55a-0.04a1a1",
              "-157a0.13a0a1a1", "-147a0.67a-0.37a1a1"},
        Theme{Style::NightDesk, "Night Desk", 1200, 1207, .02f, .05f,
              "-121a0.21a-0.79a1a1","0a0a-0.98a1a1","169a0.62a-0.10a1a1","-67a0.78a-0.03a1a1","32a0.83a-0.08a1a1"},
        Theme{Style::AuroraRibbon, "Aurora Ribbon", 1210, 1217, .03f, .12f,
              "-144a0.66a-0.60a1a1","-124a0.80a-0.88a1a1","161a0.60a-0.06a1a1","-82a0.53a-0.05a1a1","-154a0.73a-0.12a1a1"},
        Theme{Style::AmberGlass, "Amber Glass", 1220, 1227, .03f, .14f,
              "17a0.79a-0.47a1a1","11a0.78a-0.89a1a1","43a0.71a-0.05a1a1","35a0.40a-0.03a1a1","8a0.73a-0.34a1a1"},
        Theme{Style::PolarGradient, "Polar Gradient", 1230, 1237, .025f, .12f,
              "-141a0.55a-0.55a1a1","-130a0.84a-0.79a1a1","170a0.59a-0.11a1a1","174a0.21a0a1a1","-131a0.59a-0.28a1a1"},
        Theme{Style::AeroAquarium, "Aqua Bubbles", 1450, 1457, .025f, .08f,
              "-154.7a0.853a-0.412a1a1", "-171.4a0.686a-0.325a1a1", "-174.5a0.513a-0.075a1a1", "-180.0a0.063a0.000a1a1", "179.0a0.257a-0.039a1a1"},
        Theme{Style::AeroMeadow, "Vista Meadow", 1460, 1467, .025f, .08f,
              "176.2a0.744a-0.494a1a1", "-165.6a0.542a-0.153a1a1", "85.8a0.363a-0.071a1a1", "55.4a0.310a0.000a1a1", "105.5a0.644a-0.318a1a1"},
        Theme{Style::AeroOrbit, "Orbital Glass", 1470, 1477, .025f, .08f,
              "-116.0a0.550a-0.573a1a1", "-120.7a0.461a-0.302a1a1", "-119.3a0.349a-0.090a1a1", "29.0a0.122a0.000a1a1", "-124.6a0.208a-0.020a1a1"},
        Theme{Style::AeroReef, "Coral Reef", 1480, 1487, .025f, .08f,
              "-172.8a0.926a-0.576a1a1", "-180.0a0.882a-0.400a1a1", "169.4a0.543a-0.141a1a1", "22.0a0.161a0.000a1a1", "11.8a0.580a0.000a1a1"},
        Theme{Style::AeroMetro, "Glass Metro", 1490, 1497, .025f, .08f,
              "-147.0a0.661a-0.525a1a1", "-155.3a0.613a-0.271a1a1", "-167.0a0.311a-0.129a1a1", "70.4a0.183a-0.012a1a1", "-157.7a0.278a-0.012a1a1"},
        Theme{Style::AeroCanopy, "Mint Canopy", 1500, 1507, .025f, .08f,
              "159.3a0.692a-0.541a1a1", "159.6a0.478a-0.204a1a1", "153.4a0.379a-0.090a1a1", "107.5a0.094a0.000a1a1", "147.5a0.604a-0.376a1a1"},
        Theme{Style::AeroTide, "Deep Tide", 1510, 1517, .025f, .08f,
              "-146.5a0.841a-0.557a1a1", "-154.5a0.769a-0.388a1a1", "-164.0a0.659a-0.196a1a1", "-174.0a0.196a0.000a1a1", "-180.0a0.515a-0.102a1a1"},
        Theme{Style::AeroCirrus, "Cloud Nine", 1520, 1527, .025f, .08f,
              "-148.3a0.518a-0.341a1a1", "-159.1a0.475a-0.125a1a1", "-162.0a0.250a-0.059a1a1", "60.0a0.027a0.000a1a1", "-158.0a0.118a0.000a1a1"},
        Theme{Style::AeroPrism, "Pearl Prism", 1530, 1537, .025f, .08f,
              "-108.2a0.418a-0.380a1a1", "-120.0a0.270a-0.173a1a1", "-117.1a0.173a-0.047a1a1", "-27.3a0.086a0.000a1a1", "160.4a0.224a-0.035a1a1"},
        Theme{Style::AeroLagoon, "Lime Lagoon", 1540, 1547, .025f, .08f,
              "175.9a0.541a-0.573a1a1", "170.5a0.415a-0.282a1a1", "94.1a0.459a-0.129a1a1", "69.1a0.259a0.000a1a1", "110.6a0.558a-0.325a1a1"},
        Theme{Style::BlackBlizzard, "Black Blizzard", 1770, 1777, .025f, .08f,
              "0a0.0222a-0.8235a1a1", "0a0.0000a-0.9490a1a1", "0a0.0185a-0.3647a1a1", "0a0.0195a-0.1961a1a1", "0a0.0196a-0.6000a1a1"},
        Theme{Style::Tabby, "Tabby", 1830, 1837, .025f, .08f,
              "-22.7234a1.0000a-0.0784a1a1", "0.0000a0.0000a-1.0000a1a1", "-19.3722a0.8745a0.0000a1a1", "113.8824a1.0000a0.0000a1a1", "-75.0000a0.0186a-0.1569a1a1"},
        // Each Atlas design owns 48 orders above all earlier Atlas faces and lights.
        Theme{Style::AtlasBeacon, "Beacon Bay", 4000, 4005, .10f, .32f,
              "32.05a0.6902a0.0000a1a1", "-93.10a0.6042a-0.8118a1a1", "41.25a0.6902a0.0000a1a1", "49.74a0.2980a0.0000a1a1", "-93.10a0.5421a-0.1608a1a1",
              Style::Neon, Style::Stars, {"-8.89a0.3506a-0.6980a1a1", "-93.44a0.5648a-0.5765a1a1", "-2.86a0.2838a-0.7098a1a1"}},
        Theme{Style::AtlasAlpine, "Alpine Pass", 4048, 4053, .048f, .22f,
              "177.30a0.5187a-0.1608a1a1", "-152.31a0.7647a-0.7333a1a1", "158.40a0.4065a-0.0353a1a1", "132.86a0.0549a0.0000a1a1", "-143.83a0.5949a-0.0706a1a1",
              Style::Glacier, Style::Dark, {"-162.86a0.6562a-0.6235a1a1", "-147.14a0.6512a-0.4941a1a1", "-165.56a0.5684a-0.6275a1a1"}},
        Theme{Style::AtlasObservatory, "Observatory", 4096, 4101, .035f, .17f,
              "-119.34a0.4461a-0.2000a1a1", "-117.27a0.5000a-0.8275a1a1", "-114.13a0.3608a0.0000a1a1", "45.88a0.4000a0.0000a1a1", "-104.35a0.3690a-0.2667a1a1",
              Style::Stars, Style::Copper, {"-118.33a0.4737a-0.7020a1a1", "-108.95a0.4000a-0.6275a1a1", "-116.57a0.4167a-0.6706a1a1"}},
        Theme{Style::AtlasLantern, "Lantern Grove", 4144, 4149, .10f, .32f,
              "28.28a0.7040a-0.1255a1a1", "-50.00a0.5000a-0.8118a1a1", "31.05a0.6825a-0.0118a1a1", "48.31a0.3020a0.0000a1a1", "110.77a0.3059a-0.3333a1a1",
              Style::Neon, Style::Copper, {"-1.67a0.4337a-0.6745a1a1", "70.00a0.0779a-0.6980a1a1", "1.67a0.4138a-0.6588a1a1"}},
        Theme{Style::AtlasBridge, "Cable Crossing", 4192, 4197, .048f, .105f,
              "-180.00a0.3942a-0.4627a1a1", "-156.36a0.6600a-0.8039a1a1", "177.53a0.4755a-0.2000a1a1", "40.00a0.4706a0.0000a1a1", "26.36a0.6735a-0.2314a1a1",
              Style::Copper, Style::Magma, {"-163.78a0.5522a-0.7373a1a1", "30.00a0.3210a-0.6824a1a1", "-167.73a0.5641a-0.6941a1a1"}},
        Theme{Style::AtlasCave, "Ice Cavern", 4240, 4245, .048f, .22f,
              "-172.55a0.6955a-0.1373a1a1", "-144.00a0.7258a-0.7569a1a1", "-171.97a0.6157a0.0000a1a1", "-180.00a0.0667a0.0000a1a1", "-131.23a0.6596a-0.0784a1a1",
              Style::Glacier, Style::Neon, {"-156.72a0.7128a-0.6314a1a1", "-135.71a0.6774a-0.5137a1a1", "-156.72a0.6768a-0.6118a1a1"}},
        Theme{Style::AtlasOrbital, "Orbital Dock", 4288, 4293, .10f, .32f,
              "-163.80a0.6417a-0.0039a1a1", "-116.13a0.5849a-0.7922a1a1", "-165.71a0.5765a0.0000a1a1", "60.00a0.1961a0.0000a1a1", "-98.78a0.5880a-0.0196a1a1",
              Style::Neon, Style::Synthwave, {"-144.64a0.6022a-0.6353a1a1", "-103.56a0.5887a-0.5137a1a1", "-143.53a0.5604a-0.6431a1a1"}},
        Theme{Style::AtlasDistrict, "Rain District", 4336, 4341, .064f, .25f,
              "-35.06a0.6553a-0.0784a1a1", "-84.55a0.5116a-0.8314a1a1", "-33.73a0.6000a0.0000a1a1", "38.92a0.5850a-0.0078a1a1", "-120.00a0.5616a-0.2039a1a1",
              Style::Synthwave, Style::Magma, {"-52.68a0.5541a-0.7098a1a1", "-110.36a0.5545a-0.6039a1a1", "-52.50a0.5263a-0.7020a1a1"}},
        Theme{Style::AtlasSignal, "Signal Circuit", 4384, 4389, .048f, .105f,
              "159.50a0.7186a-0.3451a1a1", "-169.41a0.7556a-0.8235a1a1", "157.86a0.7029a-0.0627a1a1", "70.79a0.3490a0.0000a1a1", "-166.09a0.6079a-0.1098a1a1",
              Style::Copper, Style::Neon, {"174.89a0.7231a-0.7451a1a1", "-166.67a0.6486a-0.5647a1a1", "172.36a0.7143a-0.6980a1a1"}},
        Theme{Style::AtlasLava, "Lava Delta", 4432, 4437, .075f, .16f,
              "12.08a0.7801a-0.2510a1a1", "-30.97a0.5962a-0.7961a1a1", "19.91a0.8745a0.0000a1a1", "53.33a0.4235a0.0000a1a1", "-6.42a0.7924a-0.0745a1a1",
              Style::Magma, Style::Glacier, {"-8.57a0.6125a-0.6863a1a1", "-12.41a0.7373a-0.5373a1a1", "1.09a0.6044a-0.6431a1a1"}},
        Theme{Style::AtlasWind, "Wind Farm", 4480, 4485, .10f, .32f,
              "87.91a0.5945a-0.1490a1a1", "-133.85a0.4815a-0.7882a1a1", "87.35a0.5574a-0.0431a1a1", "72.41a0.1137a0.0000a1a1", "-146.45a0.4745a-0.2314a1a1",
              Style::Neon, Style::Glacier, {"144.71a0.2394a-0.7216a1a1", "-142.80a0.4762a-0.5882a1a1", "144.71a0.2297a-0.7098a1a1"}},
        Theme{Style::AtlasRuins, "Desert Ruins", 4528, 4533, .075f, .16f,
              "29.71a0.6287a-0.3451a1a1", "-28.57a0.4375a-0.8118a1a1", "30.39a0.6580a-0.0941a1a1", "42.13a0.3686a0.0000a1a1", "7.74a0.6231a-0.2196a1a1",
              Style::Magma, Style::Copper, {"4.00a0.4167a-0.7176a1a1", "-1.15a0.5098a-0.6000a1a1", "11.05a0.4578a-0.6745a1a1"}},
        Theme{Style::AtlasPools, "Tide Pools", 4576, 4581, .10f, .32f,
              "171.75a0.7240a-0.1333a1a1", "-159.47a0.6786a-0.7804a1a1", "164.03a0.6444a-0.0627a1a1", "90.00a0.2588a0.0000a1a1", "-145.71a0.6814a-0.1137a1a1",
              Style::Neon, Style::Dark, {"-173.79a0.6824a-0.6667a1a1", "-150.00a0.6838a-0.5412a1a1", "-176.54a0.6265a-0.6745a1a1"}},
        Theme{Style::AtlasRelay, "Lunar Relay", 4624, 4629, .035f, .17f,
              "-124.76a0.3298a-0.2510a1a1", "-127.20a0.5102a-0.8078a1a1", "-114.10a0.2563a-0.0667a1a1", "39.21a0.3961a0.0000a1a1", "-134.03a0.3468a-0.1294a1a1",
              Style::Stars, Style::Neon, {"-125.62a0.4156a-0.6980a1a1", "-131.16a0.3874a-0.5647a1a1", "-123.87a0.3647a-0.6667a1a1"}},
        Theme{Style::AtlasGlasshouse, "Glasshouse", 4672, 4677, .048f, .22f,
              "145.41a0.4229a-0.2118a1a1", "173.57a0.6364a-0.8275a1a1", "118.48a0.3333a-0.0706a1a1", "76.44a0.2863a0.0000a1a1", "165.38a0.6879a-0.3216a1a1",
              Style::Glacier, Style::Copper, {"161.54a0.5200a-0.7059a1a1", "168.00a0.6667a-0.6471a1a1", "151.58a0.4691a-0.6824a1a1"}},
        Theme{Style::AtlasPagoda, "Moon Pagoda", 4720, 4725, .064f, .25f,
              "-18.39a0.6493a-0.1725a1a1", "-40.00a0.5192a-0.7961a1a1", "4.82a0.4609a-0.0471a1a1", "34.29a0.3020a0.0000a1a1", "-80.80a0.4237a-0.3059a1a1",
              Style::Synthwave, Style::Stars, {"-28.16a0.5833a-0.6706a1a1", "-64.74a0.4176a-0.6431a1a1", "-19.02a0.4659a-0.6549a1a1"}},
        Theme{Style::AtlasAurora, "Polar Night", 4768, 4773, .035f, .17f,
              "-136.05a0.4599a-0.2667a1a1", "-140.00a0.6316a-0.7765a1a1", "176.54a0.4464a-0.0863a1a1", "84.00a0.1765a0.0000a1a1", "-111.32a0.3248a-0.0824a1a1",
              Style::Stars, Style::Synthwave, {"-138.26a0.5542a-0.6745a1a1", "-125.11a0.3884a-0.5255a1a1", "-157.02a0.5281a-0.6510a1a1"}},
        Theme{Style::AtlasVault, "Crystal Vault", 4816, 4821, .048f, .22f,
              "-94.77a0.4954a-0.1529a1a1", "-97.24a0.5370a-0.7882a1a1", "-83.43a0.4118a0.0000a1a1", "-45.71a0.0824a0.0000a1a1", "-98.18a0.5340a-0.1922a1a1",
              Style::Glacier, Style::Stars, {"-95.45a0.5116a-0.6627a1a1", "-98.28a0.5321a-0.5725a1a1", "-90.70a0.4674a-0.6392a1a1"}},
        Theme{Style::AtlasTram, "Tram Summit", 4864, 4869, .048f, .105f,
              "-162.41a0.3671a-0.3804a1a1", "-156.77a0.5849a-0.7922a1a1", "170.77a0.2600a-0.2157a1a1", "34.11a0.3725a0.0000a1a1", "21.51a0.6766a-0.0784a1a1",
              Style::Copper, Style::Dark, {"-158.33a0.4865a-0.7098a1a1", "20.53a0.3838a-0.6118a1a1", "-165.45a0.4177a-0.6902a1a1"}},
        Theme{Style::AtlasHall, "Sunken Hall", 4912, 4917, .055f, .24f,
              "-165.33a0.2778a-0.3647a1a1", "-153.10a0.6444a-0.8235a1a1", "161.67a0.1714a-0.1765a1a1", "80.73a0.2254a-0.0431a1a1", "-159.43a0.2991a-0.5412a1a1",
              Style::Dark, Style::Stars, {"-157.50a0.4706a-0.7333a1a1", "-154.84a0.4366a-0.7216a1a1", "-162.86a0.3784a-0.7098a1a1"}},
#include "../../winter-worlds/themes.inc"
        medievalTheme(0), medievalTheme(1), medievalTheme(2), medievalTheme(3), medievalTheme(4), medievalTheme(5), medievalTheme(6), medievalTheme(7), medievalTheme(8), medievalTheme(9), medievalTheme(10),
        showcaseTheme(0,"Mechanical Showdown"), showcaseTheme(1,"Tabby Spectrum"), showcaseTheme(2,"Black Blizzard 2"), wmodTheme()
    };

    inline constexpr Theme themeForPalette(int id,size_t light=0) {
        if(winter::world::medievalPalette(id))return medievalTheme(id-winter::world::firstMedieval,light);
        return themes[size_t(Style::WorldFirst)+id];
    }
    inline constexpr Theme const& resolve(std::string_view name) {
        for (auto const& theme : themes) if (theme.name == name) return theme;
        return themes.front();
    }

    enum class Tab { General, Minimalistic, Realistic, Zodiac, Studio, FrutigerAero, Levels, Atlas, Medieval };

    inline constexpr std::array general{
        Style::Neon, Style::Dark, Style::Glacier, Style::Magma, Style::Stars,
        Style::Synthwave, Style::Copper, Style::Classic, Style::Inferno
    };
    inline constexpr std::array minimalistic{Style::Bloom, Style::Prism, Style::Mint, Style::Lime, Style::Solar};

    inline constexpr std::array realistic{Style::Depressed, Style::Harbor, Style::Canyon, Style::Foundry, Style::Dusk, Style::Noir};

    inline constexpr std::array zodiacStyles{Style::ZodiacCobalt, Style::ZodiacNeon, Style::ZodiacRuins, Style::ZodiacEmber};

    inline constexpr std::array studio{Style::NightDesk, Style::AuroraRibbon, Style::AmberGlass, Style::PolarGradient};
    inline constexpr std::array aeroStyles{Style::AeroAquarium, Style::AeroMeadow, Style::AeroOrbit, Style::AeroReef, Style::AeroMetro, Style::AeroCanopy, Style::AeroTide, Style::AeroCirrus, Style::AeroPrism, Style::AeroLagoon};
    inline constexpr auto levelStyles = [] {
        constexpr size_t first = static_cast<size_t>(Style::WorldFirst);
        constexpr size_t end = static_cast<size_t>(Style::MedievalFirst);
        std::array<Style, 3 + end - first + showcasePaint.size()> result{Style::BlackBlizzard, Style::Tabby};
        for (size_t i = first; i < end; ++i) result[2+i-first] = themes[i].style;
        for(size_t i=0;i<showcasePaint.size();++i)result[2+end-first+i]=themes[size_t(Style::MechanicalShowdown)+i].style;
        result.back()=Style::WmodMaterial;
        return result;
    }();
    inline constexpr std::array atlasStyles{Style::AtlasBeacon, Style::AtlasAlpine, Style::AtlasObservatory, Style::AtlasLantern, Style::AtlasBridge, Style::AtlasCave, Style::AtlasOrbital, Style::AtlasDistrict, Style::AtlasSignal, Style::AtlasLava, Style::AtlasWind, Style::AtlasRuins, Style::AtlasPools, Style::AtlasRelay, Style::AtlasGlasshouse, Style::AtlasPagoda, Style::AtlasAurora, Style::AtlasVault, Style::AtlasTram, Style::AtlasHall};
    inline constexpr auto medievalStyles=[]{
        std::array<Style,winter::medieval::locations.size()> result{};
        for(size_t i=0;i<result.size();++i)result[i]=medievalTheme(i).style;
        return result;
    }();
    static_assert(themes.size()==size_t(Style::WorldFirst)+winter::world::routePaletteCount);
    inline constexpr std::array<std::span<Style const>, 9> pages{
        general, minimalistic, realistic, zodiacStyles, studio, aeroStyles, levelStyles, atlasStyles, medievalStyles
    };
    inline constexpr size_t levelsPerPage = 6;
    constexpr size_t levelPageCount(size_t count) {
        return count / levelsPerPage + (count % levelsPerPage != 0);
    }
    constexpr bool onLevelPage(size_t index, size_t page) {
        return index / levelsPerPage == page;
    }

    constexpr Tab tabFor(Style style) {
        for (size_t i = 0; i < pages.size(); ++i)
            for (auto item : pages[i]) if (item == style) return static_cast<Tab>(i);
        return Tab::General; // Winter is pinned on every page.
    }
}
