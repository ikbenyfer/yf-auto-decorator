#pragma once
#include "Beat.hpp"
#include "StylePresets.hpp"
#include <optional>
#include <string_view>

namespace yfad {
    /// A theme with its colours and sliders as a short code that can be sent to a friend.
    std::string themeToCode(GenerationConfig const& config);
    /// Nothing when it is not a code, or when a letter was lost on the way.
    std::optional<GenerationConfig> themeFromCode(std::string_view code);

    /// What somebody typed about the level they want, in English or Dutch.
    struct Described {
        GenerationConfig config;
        int difficulty = -1;                  // Difficulty, or -1 when nothing was said about it
        int seconds = 0;                      // 0 = nothing said
        int modes = 0;                        // a bit for every Mode that may be used; 0 = nothing said
        int boss = -1;                        // BossMode: 0 = none, 1 = at the end; -1 = nothing said
        std::vector<std::string> understood;  // the words that were used
    };
    Described describe(std::string_view text, GenerationConfig const& now);

    /// The colours and the mood of another level, from its (unpacked) level string. Nothing when it has too few colours.
    std::optional<GenerationConfig> styleOfLevel(std::string_view level, GenerationConfig const& now);

    /// A place in the song where it gets loud all of a sudden. Times are in seconds from the start of the level.
    struct Drop { float time = 0, length = 0; };
    std::vector<Drop> findDrops(BeatMap const& beat, float seconds);
}
