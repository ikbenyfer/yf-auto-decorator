#include "StylePresets.hpp"

namespace yfad {
    using P = Pattern;
    using B = Backdrop;
    using I = Interior;

    std::array<StyleDef, kBuiltinStyles> const& builtinStyles() {
        // Palette order: fill, tile, line, detail, accent, glow, far background, light background | sky, ground
        static std::array<StyleDef, kBuiltinStyles> const styles {{
            {"modern", "Modern", "Dark panels, crisp white outlines and clean shapes.",
             {{{{24,26,38},{38,42,62},{240,244,255},{96,122,255},{255,92,138},{110,130,255},{46,52,84},{70,84,150}}}, {30,34,58}, {20,22,34}},
             2.0f, true, 0.5f, 0.6f, 0.5f, 0.8f, 0.5f, 0.2f, 0.5f, 0.5f,
             {P::Frame, P::Diagonal, P::Core, P::Plain}, {B::Panels, B::City},
             {I::Panels, I::Frames, I::Facets, I::Panels}, Trim::Tabs, Support::Pillar},
            {"glow", "Glow", "Soft light everywhere: wide glows and bright edges.",
             {{{{10,12,28},{20,28,60},{150,238,255},{70,160,255},{255,255,255},{40,150,255},{24,60,130},{40,110,220}}}, {14,30,80}, {8,16,44}},
             1.5f, false, 1.0f, 1.0f, 0.25f, 0.6f, 0.6f, 0.5f, 1.0f, 0.8f,
             {P::Plain, P::Core, P::Scatter}, {B::Bokeh, B::Hills, B::Cosmos},
             {I::Frames, I::Facets, I::Lattice}, Trim::None, Support::Light},
            {"minimal", "Minimal", "Light, calm and almost empty. Only the essentials.",
             {{{{238,240,244},{222,226,232},{60,66,80},{170,178,190},{255,120,90},{255,255,255},{122,144,174},{150,170,200}}}, {150,172,200}, {110,130,160}},
             2.0f, false, 0.0f, 0.25f, 0.12f, 0.35f, 0.2f, 0.1f, 0.15f, 0.25f,
             {P::Plain, P::Core, P::Plain}, {B::Hills, B::Mountains},
             {I::Lattice, I::Plain, I::Lattice}, Trim::None, Support::None},
            {"tech", "Tech", "Circuit boards, data lines and teal light.",
             {{{{8,20,28},{16,64,74},{0,230,200},{0,150,140},{160,255,230},{0,190,170},{10,56,66},{0,90,100}}}, {6,34,44}, {4,20,26}},
             1.5f, true, 0.4f, 0.6f, 0.9f, 0.7f, 0.5f, 0.4f, 0.7f, 0.6f,
             {P::Full, P::Rows, P::Frame, P::Columns}, {B::Circuit, B::City},
             {I::Circuit, I::Panels, I::Circuit}, Trim::Tabs, Support::Pillar},
            {"neon", "Neon", "Night club colors with thick luminous outlines.",
             {{{{14,4,24},{44,10,66},{255,40,200},{0,230,255},{255,240,60},{255,30,180},{60,10,90},{0,90,160}}}, {36,6,60}, {20,2,36}},
             3.0f, true, 0.6f, 1.0f, 0.3f, 0.7f, 0.6f, 0.5f, 0.7f, 1.0f,
             {P::Plain, P::Checker, P::Core}, {B::Retro, B::City},
             {I::Frames, I::Panels, I::Frames, I::Lattice}, Trim::None, Support::Light},
            {"hell", "Hell", "Scorched stone, thorns, chains and red heat.",
             {{{{22,4,4},{60,14,10},{255,70,30},{170,24,14},{255,170,60},{255,40,10},{70,8,6},{130,20,6}}}, {60,6,4}, {24,2,2}},
             2.0f, false, 0.9f, 0.8f, 0.8f, 0.6f, 0.9f, 0.9f, 0.8f, 0.4f,
             {P::Full, P::Scatter, P::Frame}, {B::Spires, B::Volcano},
             {I::Cracks, I::Tiles, I::Bricks}, Trim::Drips, Support::Chains},
            {"fire", "Fire", "Flames on every ledge and drifting embers.",
             {{{{38,14,4},{88,34,10},{255,190,60},{255,110,20},{255,230,120},{255,130,20},{120,40,8},{190,80,10}}}, {110,36,8}, {56,16,4}},
             2.0f, false, 1.0f, 0.9f, 0.6f, 0.5f, 1.0f, 0.3f, 1.0f, 0.5f,
             {P::Scatter, P::Full, P::Plain}, {B::Volcano, B::Spires},
             {I::Cracks, I::Tiles, I::Cracks}, Trim::Drips, Support::Chains},
            {"ice", "Ice", "Frozen blocks with crystals, icicles and frost.",
             {{{{20,52,84},{54,108,150},{225,250,255},{150,215,245},{255,255,255},{120,210,255},{70,130,180},{110,180,220}}}, {60,120,170}, {40,90,140}},
             2.5f, false, 0.8f, 0.6f, 0.8f, 0.5f, 0.8f, 1.0f, 0.7f, 0.4f,
             {P::Full, P::Diagonal, P::Scatter}, {B::Snow, B::Shards},
             {I::Facets, I::Tiles, I::Facets}, Trim::Snow, Support::None},
            {"space", "Space", "Cratered rock floating between stars and orbits.",
             {{{{16,12,34},{42,34,78},{190,170,255},{120,90,220},{255,250,210},{130,80,255},{44,26,90},{90,40,150}}}, {14,8,36}, {10,6,26}},
             1.5f, false, 0.6f, 0.7f, 0.7f, 0.8f, 0.5f, 0.3f, 1.4f, 0.8f,
             {P::Scatter, P::Full, P::Core}, {B::Cosmos, B::Cosmos, B::Shards},
             {I::Tiles, I::Panels, I::Facets}, Trim::None, Support::Light},
            {"nature", "Nature", "Earth and wood, overgrown with grass and bushes.",
             {{{{74,48,28},{104,70,42},{120,200,70},{70,160,60},{255,220,110},{190,240,120},{60,130,110},{120,190,130}}}, {110,190,220}, {60,110,60}},
             4.0f, false, 0.2f, 0.3f, 0.9f, 0.3f, 1.6f, 0.9f, 0.4f, 0.2f,
             {P::Full, P::Scatter, P::Full}, {B::Forest, B::Mountains, B::Hills},
             {I::Soil, I::Tiles, I::Soil}, Trim::Teeth, Support::None},
            {"cyberpunk", "Cyberpunk", "Yellow warning lines over a dark neon city.",
             {{{{12,10,22},{38,28,60},{255,220,0},{0,220,230},{255,40,120},{255,30,130},{36,20,66},{90,20,90}}}, {24,12,46}, {14,6,26}},
             2.0f, true, 0.6f, 0.8f, 0.7f, 0.6f, 0.7f, 0.6f, 0.7f, 0.7f,
             {P::Rows, P::Columns, P::Frame, P::Full}, {B::City, B::Retro},
             {I::Panels, I::Stripes, I::Circuit}, Trim::Tabs, Support::Pillar},
            {"industrial", "Industrial", "Steel plates, turning gears and heavy chains.",
             {{{{46,44,42},{78,74,68},{214,150,50},{120,112,100},{255,190,80},{230,140,40},{74,68,60},{110,90,60}}}, {88,82,74}, {50,46,42}},
             3.0f, true, 0.2f, 0.35f, 1.0f, 1.2f, 0.5f, 1.1f, 0.3f, 0.3f,
             {P::Full, P::Frame, P::Rows}, {B::Factory, B::City},
             {I::Stripes, I::Panels, I::Ribs, I::Bricks}, Trim::Tabs, Support::Pillar},
            {"ninecircles", "Nine Circles-inspired", "Black silhouettes against one saturated color.",
             {{{{4,0,0},{34,0,6},{255,30,50},{150,0,24},{255,200,200},{255,0,40},{90,0,16},{160,0,30}}}, {120,0,20}, {20,0,4}},
             2.5f, false, 0.5f, 1.0f, 0.35f, 0.5f, 0.8f, 0.7f, 0.6f, 0.8f,
             {P::Plain, P::Frame, P::Checker}, {B::Rings, B::Spires},
             {I::Frames, I::Cracks, I::Facets}, Trim::Teeth, Support::Chains},
            {"acheron", "Acheron-inspired", "Cold, cracked depths with violet energy.",
             {{{{8,10,20},{26,32,56},{170,200,255},{90,70,170},{230,120,255},{110,70,230},{26,22,64},{60,30,120}}}, {16,12,40}, {6,6,18}},
             1.5f, true, 0.8f, 0.9f, 0.7f, 0.8f, 0.7f, 0.8f, 0.9f, 1.0f,
             {P::Full, P::Scatter, P::Diagonal, P::Frame}, {B::Shards, B::Cosmos, B::Spires},
             {I::Facets, I::Cracks, I::Tiles}, Trim::Teeth, Support::Chains},
            {"slaughterhouse", "Slaughterhouse-inspired", "Grimy brick, bone white edges and blood red light.",
             {{{{14,10,10},{48,32,30},{230,220,210},{150,16,20},{255,40,40},{200,10,16},{46,20,20},{100,10,14}}}, {44,14,14}, {18,8,8}},
             2.0f, false, 0.8f, 0.7f, 0.9f, 0.7f, 0.6f, 1.2f, 0.5f, 0.5f,
             {P::Full, P::Rows, P::Scatter}, {B::Prison, B::Factory},
             {I::Bricks, I::Stripes, I::Bricks, I::Ribs}, Trim::Drips, Support::Chains},
        }};
        return styles;
    }

    static RGB mix(RGB a, RGB b, float t) {
        auto one = [t](uint8_t l, uint8_t r) { return static_cast<uint8_t>(std::lround(l + (r - l) * t)); };
        return {one(a.r, b.r), one(a.g, b.g), one(a.b, b.b)};
    }

    RoleLook roleLook(Palette const& p, Role role) {
        auto c = [&](Role r) { return p.roles[static_cast<size_t>(r)]; };
        constexpr RGB black {0, 0, 0}, white {255, 255, 255};
        // The hue of the background at the brightness of the blocks
        auto shadow = [&] {
            auto light = [](RGB v) { return 0.3f * v.r + 0.59f * v.g + 0.11f * v.b; };
            auto base = c(Role::BgA);
            float k = light(c(Role::Fill)) / std::max(1.f, light(base));
            auto one = [k](uint8_t v) { return static_cast<uint8_t>(std::clamp(v * k, 0.f, 255.f)); };
            return RGB {one(base.r), one(base.g), one(base.b)};
        };
        switch (role) {
            case Role::Tile: return {c(role), 0.8f, false};
            case Role::Detail: return {c(role), 0.85f, false};
            case Role::Accent: return {c(role), 0.8f, true};
            case Role::Glow: return {c(role), 0.55f, true};
            case Role::BgA: return {mix(c(Role::BgA), c(Role::BgB), 0.6f), 0.8f, false};
            case Role::BgB: return {c(role), 0.3f, true};
            // Far scenery takes on the colour of the air, near scenery that of the blocks.
            case Role::Far: return {mix(p.sky, c(Role::BgA), 0.7f), 1.f, false};
            case Role::Mid: return {mix(mix(p.sky, c(Role::BgA), 0.5f), shadow(), 0.42f), 1.f, false};
            case Role::Near: return {mix(mix(p.sky, c(Role::BgA), 0.4f), shadow(), 0.74f), 1.f, false};
            case Role::Haze: return {mix(c(Role::BgB), c(Role::Glow), 0.35f), 0.42f, true};
            case Role::Light: return {mix(c(Role::Glow), c(Role::Accent), 0.3f), 0.5f, true};
            case Role::Sun: return {mix(c(Role::Glow), c(Role::Accent), 0.55f), 0.9f, false};
            case Role::SkyTop: return {mix(p.sky, black, 0.5f), 1.f, false};
            case Role::Cloud: return {mix(p.sky, white, 0.5f), 0.65f, false};
            case Role::Shade: return {mix(c(Role::Fill), black, 0.85f), 0.3f, false};
            case Role::Shine: return {mix(c(Role::Line), white, 0.3f), 0.17f, false};
            case Role::Sky: return {p.sky, 1.f, false};
            default: return {c(role), 1.f, false};
        }
    }

    int styleIndex(std::string const& key) {
        auto const& s = builtinStyles();
        for (int i = 0; i < kBuiltinStyles; ++i) if (s[i].key == key) return i;
        return -1;
    }

    GenerationConfig GenerationConfig::forStyle(int style) {
        GenerationConfig c;
        c.style = std::clamp(style, 0, kBuiltinStyles - 1);
        c.palette = builtinStyles()[c.style].palette;
        c.name = builtinStyles()[c.style].name;
        return c;
    }
}
