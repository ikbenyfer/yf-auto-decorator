#pragma once
#include <limits>
#include "Core.hpp"
#include <set>

namespace yfad {
    /// How the inside of a structure is textured
    enum class Pattern : uint8_t {
        Plain, Full, Checker, Diagonal, Rows, Columns, Frame, Core, Scatter
    };

    /// The scene in the background of a section
    enum class Backdrop : uint8_t {
        City, Mountains, Snow, Forest, Hills, Spires, Volcano, Factory, Circuit, Retro, Cosmos, Rings, Shards, Panels, Bokeh, Prison,
        Ocean, Candy, Graveyard, Village, Desert, Void, Liminal, Circles, Hearts,
        Jungle, Castle, Cave, Sakura, Clockwork, Arcade, Toxic, Storm, Heaven, Circus, Slaughter, Tide, Scuffed, Acheron, Acu
    };

    /// What the inside of a block looks like
    enum class Interior : uint8_t {
        Plain, Tiles, Panels, Bricks, Facets, Circuit, Ribs, Cracks, Frames, Stripes, Soil, Lattice, Rails, Hearts,
        Stones, Gems, Gears, Pixels, Bubbles, Planks, Diamonds, Bolts, Clouds, Slashes, Swell, Grid, Slate, Swatch
    };

    /// What runs along the top edge of a block
    enum class Trim : uint8_t { None, Teeth, Drips, Tabs, Snow };

    /// What connects floating blocks with their surroundings, behind the gameplay
    enum class Support : uint8_t { None, Pillar, Chains, Light };

    struct Palette {
        std::array<RGB, kPaletteRoles> roles {};
        RGB sky, ground;
    };

    struct RoleLook { RGB color; float opacity; bool blending; };
    RoleLook roleLook(Palette const& palette, Role role);

    struct StyleDef {
        std::string key, name, description;
        Palette palette;
        float lineWidth;      // outline thickness in units
        bool innerLine;       // second, inset outline
        float innerGlow;      // 0-1, gradient from the edge into the block
        float outerGlow;      // 0-1, glow around blocks
        float tiles, motifs, surface, hanging, particles, accents;  // relative densities
        std::vector<Pattern> patterns;
        std::vector<Backdrop> backdrops;
        std::vector<Interior> interiors;
        Trim trim;
        Support support;
    };

    constexpr int kBuiltinStyles = 36;
    constexpr int kNewStyles = 12;  // the styles from here on are the ones of version 1.6.5
    constexpr int kCommunityStyles = 19;  // asked for by players: Nine Circles and Final Fantasy
    constexpr int kMoreStyles = 21;  // from Jungle to Circus, of version 2.0.3
    constexpr int kRequestedStyles = 31;  // ideas of players: Slaughter, Tidal Wave, Scuffed, Acheron and Acu
    /// Modern ... Acu, in the order of the style bits in the object table.
    std::array<StyleDef, kBuiltinStyles> const& builtinStyles();
    int styleIndex(std::string const& key);  // -1 when unknown

    /// Everything that determines a generation. This is also what a preset stores.
    struct GenerationConfig {
        std::string name = "Custom";
        int style = 0;              // index of the (base) style
        bool custom = false;        // palette or objects differ from the base style
        Palette palette;
        std::set<int> disabledObjects;

        float density = 60, detail = 60, glow = 60, background = 70, randomness = 40;  // 0-100
        bool symmetry = true;
        bool levelColors = true;    // draw a full sky and recolour the level's background and ground
        uint64_t seed = 1;
        bool noHitbox = false;        // blocks without a hitbox are decorated like real ones
        bool spikes = true;           // spikes are drawn in the style
        bool particles = true;        // custom particles in the air: snow, embers, petals...
        bool onlyBackground = false;  // the background, and decoration on Deco Blocks
        int backgroundLayer = 0;      // the same for the background
        int editorLayer = 0;          // layer of the editor that the decoration is put on
        int maxObjects = std::numeric_limits<int>::max();  // no limit
        bool blocks3D = false;        // a side and a top behind every block
        bool lowDetail = false;       // only what is needed, for slow phones
        bool drops = false;           // flashes and other colours where the song gets loud
        bool intro = false;           // the name at the start and light at the end
        std::string title;            // that name
        struct Part { int style; float from; };  // another theme from this percentage of the level on
        std::vector<Part> parts;
        bool ranged = false;          // only between these two places, the rest stays
        float rangeFrom = 0, rangeTo = 0;
        int scene = -1;               // always this Backdrop; -1 = those of the style. Only for platformer levels.

        static GenerationConfig forStyle(int style);
        StyleDef const& styleDef() const { return builtinStyles()[style]; }
    };
}
