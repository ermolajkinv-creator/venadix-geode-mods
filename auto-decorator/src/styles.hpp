#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace styles {
    enum class Style { Neon, Dark, Glacier, Magma, Stars, Synthwave, Copper, Classic, Inferno, Solar, Bloom, Prism, Mint, Lime, Depressed, Harbor, Canyon, Foundry, Dusk, Noir, ZodiacCobalt, ZodiacNeon, ZodiacRuins, ZodiacEmber, Winter, NightDesk, AuroraRibbon, AmberGlass, PolarGradient, AeroAquarium, AeroMeadow, AeroOrbit, AeroReef, AeroMetro, AeroCanopy, AeroTide, AeroCirrus, AeroPrism, AeroLagoon, BlackBlizzard, Tabby, AtlasBeacon, AtlasAlpine, AtlasObservatory, AtlasLantern, AtlasBridge, AtlasCave, AtlasOrbital, AtlasDistrict, AtlasSignal, AtlasLava, AtlasWind, AtlasRuins, AtlasPools, AtlasRelay, AtlasGlasshouse, AtlasPagoda, AtlasAurora, AtlasVault, AtlasTram, AtlasHall };

    struct Theme {
        Style style;
        std::string_view name;
        int frameOrder, detailOrder;
        float rim, depth;
        std::string_view frame, face, glow, accent, secondary;

        constexpr bool aero() const { return style >= Style::AeroAquarium && style <= Style::AeroLagoon; }

        constexpr bool atlas() const { return style>=Style::AtlasBeacon && style<=Style::AtlasHall; }
        constexpr bool platformScene() const { return atlas() || aero() || style==Style::BlackBlizzard || style==Style::Tabby; }

        constexpr bool usesLandscape() const {
            return realistic() || zodiac() || studio() || platformScene();
        }

        constexpr bool studio() const { return style >= Style::NightDesk && style <= Style::PolarGradient; }

        constexpr bool realistic() const { return style >= Style::Depressed && style <= Style::Noir; }

        constexpr bool zodiac() const { return style >= Style::ZodiacCobalt && style <= Style::ZodiacEmber; }

        constexpr int zodiacHaloOrder() const { return 232 + 3*(int(style)-int(Style::ZodiacCobalt)); }

        constexpr int spikeOrder() const { return realistic() ? frameOrder : 420 + 5 * static_cast<int>(style); }
        constexpr int accentOrder() const { return 500 + 4 * static_cast<int>(style); }
        constexpr int effectOrder() const {
            if (atlas()) return 2500 + 10*(int(style)-int(Style::AtlasBeacon));
            if (style == Style::Tabby) return 1840;
            if (style == Style::BlackBlizzard) return 1810;
            if (aero()) return 1660 + 10 * (int(style) - int(Style::AeroAquarium));
            if (studio()) return 1300 + 10 * (int(style) - int(Style::NightDesk));
            if (style == Style::Winter) return 890;
            if (zodiac()) return 840 + 10 * (int(style)-int(Style::ZodiacCobalt));
            return 600 + 10 * int(style);
        }
        constexpr int pulseOrder() const { return 800 + static_cast<int>(style); }
        constexpr int sideOrder() const { return 400 + static_cast<int>(style); }
        constexpr int inlayOrder() const { return frameOrder + 2; }
        constexpr int reliefOrder() const { return frameOrder + (style == Style::Classic ? 1 : 2); }
        constexpr int motifOrder() const { return detailOrder; }

        constexpr bool flatSilhouette() const {
            return style == Style::Bloom || style == Style::Prism || style == Style::Mint || style == Style::Lime;
        }
        constexpr bool hasPattern() const {
            return style != Style::Dark && style != Style::Neon && style != Style::Classic;
        }
    };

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
        Theme{Style::AtlasBeacon, "Beacon Bay", 2200, 2207, .025f, .08f,
              "-148.80a0.5747a-0.6588a1a1", "-150.70a0.7288a-0.7686a1a1", "33.33a0.6000a0.0000a1a1", "45.00a0.2196a0.0000a1a1", "-160.74a0.4682a-0.3216a1a1"},
        Theme{Style::AtlasAlpine, "Alpine Pass", 2210, 2217, .025f, .08f,
              "-156.00a0.5155a-0.6196a1a1", "-170.20a0.2526a-0.2392a1a1", "-170.53a0.2484a-0.4000a1a1", "55.71a0.1143a-0.0392a1a1", "-163.53a0.4250a-0.5294a1a1"},
        Theme{Style::AtlasObservatory, "Observatory", 2220, 2227, .025f, .08f,
              "-140.34a0.5268a-0.5608a1a1", "-136.55a0.6304a-0.8196a1a1", "-143.61a0.3315a-0.2784a1a1", "43.64a0.3092a-0.0235a1a1", "-140.82a0.3712a-0.4824a1a1"},
        Theme{Style::AtlasLantern, "Lantern Grove", 2230, 2237, .025f, .08f,
              "153.00a0.2597a-0.6980a1a1", "-171.43a0.5600a-0.8039a1a1", "28.35a0.6447a-0.2275a1a1", "42.86a0.3843a0.0000a1a1", "88.57a0.3443a-0.5216a1a1"},
        Theme{Style::AtlasBridge, "Cable Crossing", 2240, 2247, .025f, .08f,
              "-159.00a0.4000a-0.6078a1a1", "-156.77a0.1658a-0.2667a1a1", "19.51a0.6089a-0.2078a1a1", "39.75a0.3175a-0.0118a1a1", "-164.62a0.2847a-0.4627a1a1"},
        Theme{Style::AtlasCave, "Ice Cavern", 2250, 2257, .025f, .08f,
              "-148.83a0.7549a-0.6000a1a1", "-143.18a0.7333a-0.7647a1a1", "-175.68a0.6579a-0.2549a1a1", "-175.26a0.1490a0.0000a1a1", "-162.77a0.6351a-0.4196a1a1"},
        Theme{Style::AtlasOrbital, "Orbital Dock", 2260, 2267, .025f, .08f,
              "-138.46a0.4239a-0.6392a1a1", "-137.14a0.6829a-0.8392a1a1", "-178.56a0.6250a-0.2157a1a1", "39.00a0.6478a-0.0314a1a1", "-141.18a0.3355a-0.4039a1a1"},
        Theme{Style::AtlasDistrict, "Rain District", 2270, 2277, .025f, .08f,
              "-147.27a0.5366a-0.6784a1a1", "-144.32a0.6271a-0.7686a1a1", "-19.09a0.4933a-0.1255a1a1", "36.40a0.3490a0.0000a1a1", "-162.41a0.4143a-0.4510a1a1"},
        Theme{Style::AtlasSignal, "Signal Circuit", 2280, 2287, .025f, .08f,
              "176.09a0.5610a-0.6784a1a1", "-171.18a0.6800a-0.8039a1a1", "156.92a0.5474a-0.2549a1a1", "75.00a0.3065a-0.0275a1a1", "172.73a0.5641a-0.5412a1a1"},
        Theme{Style::AtlasLava, "Lava Delta", 2290, 2297, .025f, .08f,
              "-24.00a0.3049a-0.6784a1a1", "-111.00a0.4000a-0.8039a1a1", "8.32a0.6227a-0.1373a1a1", "40.60a0.5216a0.0000a1a1", "-11.49a0.3672a-0.4980a1a1"},
        Theme{Style::AtlasWind, "Wind Farm", 2300, 2307, .025f, .08f,
              "158.71a0.2719a-0.5529a1a1", "158.18a0.1684a-0.2314a1a1", "113.88a0.2882a-0.3333a1a1", "56.84a0.1551a-0.0392a1a1", "165.88a0.3208a-0.5843a1a1"},
        Theme{Style::AtlasRuins, "Desert Ruins", 2310, 2317, .025f, .08f,
              "13.00a0.4688a-0.4980a1a1", "30.00a0.4737a-0.1059a1a1", "25.14a0.5412a-0.2392a1a1", "41.60a0.2941a0.0000a1a1", "15.90a0.5092a-0.3608a1a1"},
        Theme{Style::AtlasPools, "Tide Pools", 2320, 2327, .025f, .08f,
              "-170.27a0.6852a-0.5765a1a1", "-158.05a0.6721a-0.7608a1a1", "172.50a0.6809a-0.2627a1a1", "126.86a0.1373a0.0000a1a1", "178.97a0.4143a-0.4510a1a1"},
        Theme{Style::AtlasRelay, "Lunar Relay", 2330, 2337, .025f, .08f,
              "-132.31a0.3786a-0.5961a1a1", "-126.67a0.5400a-0.8039a1a1", "-138.46a0.2216a-0.3098a1a1", "34.47a0.3790a-0.0275a1a1", "-130.34a0.2197a-0.4824a1a1"},
        Theme{Style::AtlasGlasshouse, "Glasshouse", 2340, 2347, .025f, .08f,
              "152.73a0.3750a-0.6549a1a1", "-174.00a0.6000a-0.8039a1a1", "116.79a0.3256a-0.3255a1a1", "80.26a0.3195a-0.0549a1a1", "157.36a0.4141a-0.4980a1a1"},
        Theme{Style::AtlasPagoda, "Moon Pagoda", 2350, 2357, .025f, .08f,
              "-64.14a0.3258a-0.6510a1a1", "-94.29a0.4375a-0.7490a1a1", "-9.11a0.4202a-0.2627a1a1", "34.57a0.3608a0.0000a1a1", "-29.36a0.3643a-0.4941a1a1"},
        Theme{Style::AtlasAurora, "Polar Night", 2360, 2367, .025f, .08f,
              "-142.00a0.6186a-0.6196a1a1", "-136.50a0.7143a-0.7804a1a1", "164.00a0.5172a-0.2039a1a1", "114.19a0.1265a-0.0392a1a1", "-130.00a0.4235a-0.3333a1a1"},
        Theme{Style::AtlasVault, "Crystal Vault", 2370, 2377, .025f, .08f,
              "-100.47a0.4526a-0.6275a1a1", "-126.00a0.5660a-0.7922a1a1", "-95.17a0.4244a-0.1961a1a1", "-78.00a0.1569a0.0000a1a1", "-100.36a0.4074a-0.4706a1a1"},
        Theme{Style::AtlasTram, "Tram Summit", 2380, 2387, .025f, .08f,
              "-159.55a0.4356a-0.6039a1a1", "-163.78a0.2357a-0.3843a1a1", "19.22a0.5450a-0.2588a1a1", "36.49a0.2902a0.0000a1a1", "-163.78a0.2662a-0.4549a1a1"},
        Theme{Style::AtlasHall, "Sunken Hall", 2390, 2397, .025f, .08f,
              "-169.66a0.6170a-0.6314a1a1", "-153.91a0.7302a-0.7529a1a1", "165.48a0.3605a-0.3255a1a1", "62.03a0.2532a-0.0863a1a1", "-168.53a0.5152a-0.4824a1a1"}
    };

    inline constexpr Theme const& resolve(std::string_view name) {
        for (auto const& theme : themes) if (theme.name == name) return theme;
        return themes.front();
    }

    enum class Tab { General, Minimalistic, Realistic, Zodiac, Studio, FrutigerAero, Levels, Atlas };

    inline constexpr std::array general{
        Style::Neon, Style::Dark, Style::Glacier, Style::Magma, Style::Stars,
        Style::Synthwave, Style::Copper, Style::Classic, Style::Inferno
    };
    inline constexpr std::array minimalistic{Style::Bloom, Style::Prism, Style::Mint, Style::Lime, Style::Solar};

    inline constexpr std::array realistic{Style::Depressed, Style::Harbor, Style::Canyon, Style::Foundry, Style::Dusk, Style::Noir};

    inline constexpr std::array zodiacStyles{Style::ZodiacCobalt, Style::ZodiacNeon, Style::ZodiacRuins, Style::ZodiacEmber};

    inline constexpr std::array studio{Style::NightDesk, Style::AuroraRibbon, Style::AmberGlass, Style::PolarGradient};
    inline constexpr std::array aeroStyles{Style::AeroAquarium, Style::AeroMeadow, Style::AeroOrbit, Style::AeroReef, Style::AeroMetro, Style::AeroCanopy, Style::AeroTide, Style::AeroCirrus, Style::AeroPrism, Style::AeroLagoon};
    inline constexpr std::array levelStyles{Style::BlackBlizzard, Style::Tabby};
    inline constexpr std::array atlasStyles{Style::AtlasBeacon, Style::AtlasAlpine, Style::AtlasObservatory, Style::AtlasLantern, Style::AtlasBridge, Style::AtlasCave, Style::AtlasOrbital, Style::AtlasDistrict, Style::AtlasSignal, Style::AtlasLava, Style::AtlasWind, Style::AtlasRuins, Style::AtlasPools, Style::AtlasRelay, Style::AtlasGlasshouse, Style::AtlasPagoda, Style::AtlasAurora, Style::AtlasVault, Style::AtlasTram, Style::AtlasHall};
    inline constexpr std::array<std::span<Style const>, 8> pages{
        general, minimalistic, realistic, zodiacStyles, studio, aeroStyles, levelStyles, atlasStyles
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
