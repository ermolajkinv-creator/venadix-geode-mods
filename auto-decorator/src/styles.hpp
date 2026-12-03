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
            if (atlas()) return 3300 + 10*(int(style)-int(Style::AtlasBeacon));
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
        // The opaque Atlas faces sit above the artwork and outlines saved by 1.36.
        Theme{Style::AtlasBeacon, "Beacon Bay", 3000, 3007, .025f, .08f,
              "-144.44a0.7297a-0.8549a1a1", "-157.24a0.7160a-0.6824a1a1", "34.90a0.7686a0.0000a1a1", "48.89a0.3176a0.0000a1a1", "-163.33a0.5255a-0.4627a1a1"},
        Theme{Style::AtlasAlpine, "Alpine Pass", 3010, 3017, .025f, .08f,
              "-160.00a0.7714a-0.8627a1a1", "-160.00a0.6429a-0.7255a1a1", "-173.08a0.3768a-0.1882a1a1", "-180.00a0.0902a0.0000a1a1", "-165.82a0.4472a-0.5176a1a1"},
        Theme{Style::AtlasObservatory, "Observatory", 3020, 3027, .025f, .08f,
              "-114.55a0.6111a-0.8588a1a1", "-108.89a0.4426a-0.7608a1a1", "35.81a0.5443a-0.0706a1a1", "47.27a0.2588a0.0000a1a1", "-105.71a0.3022a-0.4549a1a1"},
        Theme{Style::AtlasLantern, "Lantern Grove", 3030, 3037, .025f, .08f,
              "-77.14a0.3333a-0.9176a1a1", "-12.00a0.2778a-0.7882a1a1", "26.60a0.7608a0.0000a1a1", "50.56a0.3490a0.0000a1a1", "34.74a0.3838a-0.6118a1a1"},
        Theme{Style::AtlasBridge, "Cable Crossing", 3040, 3047, .025f, .08f,
              "-142.50a0.4706a-0.8667a1a1", "-144.00a0.2778a-0.7176a1a1", "32.76a0.6552a-0.0902a1a1", "41.49a0.3686a0.0000a1a1", "-155.17a0.2180a-0.4784a1a1"},
        Theme{Style::AtlasCave, "Ice Cavern", 3050, 3057, .025f, .08f,
              "-141.82a0.8250a-0.8431a1a1", "-153.23a0.7738a-0.6706a1a1", "-171.59a0.6255a-0.0157a1a1", "-180.00a0.0863a0.0000a1a1", "-165.74a0.7394a-0.3529a1a1"},
        Theme{Style::AtlasOrbital, "Orbital Dock", 3060, 3067, .025f, .08f,
              "-137.50a0.7500a-0.8745a1a1", "-140.00a0.5065a-0.6980a1a1", "-165.27a0.6653a-0.0157a1a1", "38.64a0.4627a0.0000a1a1", "-142.62a0.4236a-0.4353a1a1"},
        Theme{Style::AtlasDistrict, "Rain District", 3070, 3077, .025f, .08f,
              "-117.14a0.5833a-0.8588a1a1", "-110.77a0.4194a-0.7569a1a1", "-27.95a0.6033a-0.0510a1a1", "41.16a0.3373a0.0000a1a1", "-148.12a0.4776a-0.4745a1a1"},
        Theme{Style::AtlasSignal, "Signal Circuit", 3080, 3087, .025f, .08f,
              "-167.50a0.8000a-0.8824a1a1", "-169.33a0.7377a-0.7608a1a1", "163.25a0.8455a-0.0863a1a1", "76.76a0.4353a0.0000a1a1", "174.46a0.5372a-0.5255a1a1"},
        Theme{Style::AtlasLava, "Lava Delta", 3090, 3097, .025f, .08f,
              "-54.55a0.4583a-0.9059a1a1", "-17.37a0.5000a-0.7020a1a1", "13.57a0.8667a0.0000a1a1", "46.98a0.5059a0.0000a1a1", "1.33a0.3846a-0.5412a1a1"},
        Theme{Style::AtlasWind, "Wind Farm", 3100, 3107, .025f, .08f,
              "-158.82a0.5000a-0.8667a1a1", "175.00a0.3871a-0.7569a1a1", "109.23a0.3594a-0.1490a1a1", "91.20a0.0996a-0.0157a1a1", "154.29a0.2258a-0.5137a1a1"},
        Theme{Style::AtlasRuins, "Desert Ruins", 3110, 3117, .025f, .08f,
              "-64.62a0.3824a-0.8667a1a1", "7.50a0.3721a-0.6627a1a1", "32.47a0.6033a-0.0510a1a1", "46.67a0.2471a0.0000a1a1", "27.04a0.4671a-0.4039a1a1"},
        Theme{Style::AtlasPools, "Tide Pools", 3120, 3127, .025f, .08f,
              "-156.00a0.8333a-0.8353a1a1", "-163.00a0.7895a-0.7020a1a1", "173.25a0.6623a-0.1059a1a1", "114.00a0.1569a0.0000a1a1", "-170.87a0.6525a-0.4471a1a1"},
        Theme{Style::AtlasRelay, "Lunar Relay", 3130, 3137, .025f, .08f,
              "-113.33a0.5455a-0.8706a1a1", "-117.50a0.3529a-0.7333a1a1", "-79.25a0.2454a-0.1529a1a1", "40.34a0.4549a0.0000a1a1", "-96.92a0.1970a-0.4824a1a1"},
        Theme{Style::AtlasGlasshouse, "Glasshouse", 3140, 3147, .025f, .08f,
              "-166.36a0.6667a-0.8706a1a1", "178.38a0.6066a-0.7608a1a1", "91.46a0.4769a-0.1529a1a1", "90.00a0.2431a0.0000a1a1", "162.63a0.5390a-0.4471a1a1"},
        Theme{Style::AtlasPagoda, "Moon Pagoda", 3150, 3157, .025f, .08f,
              "-45.88a0.5312a-0.8745a1a1", "-24.29a0.5250a-0.6863a1a1", "-1.61a0.4870a-0.0980a1a1", "35.51a0.3843a0.0000a1a1", "-2.14a0.4029a-0.4549a1a1"},
        Theme{Style::AtlasAurora, "Polar Night", 3160, 3167, .025f, .08f,
              "-135.48a0.7045a-0.8275a1a1", "-130.91a0.5714a-0.6980a1a1", "162.96a0.6894a-0.0784a1a1", "144.83a0.1137a0.0000a1a1", "-129.73a0.4157a-0.3020a1a1"},
        Theme{Style::AtlasVault, "Crystal Vault", 3170, 3177, .025f, .08f,
              "-105.00a0.6512a-0.8314a1a1", "-97.33a0.5696a-0.6902a1a1", "-96.59a0.4881a-0.0118a1a1", "-66.86a0.1373a0.0000a1a1", "-92.17a0.4481a-0.3961a1a1"},
        Theme{Style::AtlasTram, "Tram Summit", 3180, 3187, .025f, .08f,
              "-152.73a0.5000a-0.8275a1a1", "-157.24a0.3816a-0.7020a1a1", "22.12a0.6639a-0.0549a1a1", "40.88a0.3569a0.0000a1a1", "-159.55a0.2953a-0.4157a1a1"},
        Theme{Style::AtlasHall, "Sunken Hall", 3190, 3197, .025f, .08f,
              "-152.90a0.7750a-0.8431a1a1", "-161.86a0.5890a-0.7137a1a1", "164.12a0.3417a-0.2196a1a1", "70.71a0.2276a-0.0353a1a1", "-165.43a0.5072a-0.4588a1a1"}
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
