#pragma once
#include "DecorationDatabase.hpp"
#include "LevelAnalyzer.hpp"
#include "StylePresets.hpp"

namespace yfad {
    struct GenerationResult {
        std::vector<Placement> objects;
        std::vector<std::vector<int>> follows;  // groups for what is on something that moves
        std::vector<Palette> palettes;          // see Placement::style
        struct Fade { float x; Palette to; };   // the sky and the ground get these colours from here on
        std::vector<Fade> fades;
        size_t dropped = 0;  // removed because of the object limit
    };

    class DecorationGenerator {
    public:
        /// Pure function: the same analysis and config always give the same objects.
        static GenerationResult generate(Analysis const& analysis, GenerationConfig const& config);
        static GenerationResult generate(std::vector<ObjInfo> const& objects, GenerationConfig const& config);
    };
}
