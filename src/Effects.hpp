#pragma once
#include "LevelBuilder.hpp"

namespace yfad {
    /// What triggers can do in a built level. They only change how it looks, never how it plays.
    enum class Effect : uint8_t { Pulse, Colors, Enter, Zoom, Tilt, Shake, Trail, Glitch, Blur, Grayscale, Invert, Count };
    constexpr int kEffectCount = static_cast<int>(Effect::Count);
    constexpr uint32_t kAllEffects = (1u << kEffectCount) - 1;
    struct EffectInfo { char const* id; char const* name; char const* about; };
    extern std::array<EffectInfo, kEffectCount> const kEffects;

    namespace trigger {
        constexpr int Pulse = 1006, Shake = 1520, Zoom = 1913, Rotate = 2015, TrailOn = 32, TrailOff = 33, EnterNormal = 22,
            Glitch = 2911, RadialBlur = 2914, Grayscale = 2919, Invert = 2921;
    }
    struct EffectTrigger {
        int id = 0;
        float x = 0, y = 0;
        float value = 0;     // strength, zoom, degrees or hue
        float in = 0, hold = 0, out = 0;  // seconds
        int channel = 0;     // of a pulse
    };

    /// Where the triggers of a finished level go: on the beat and where a new part starts.
    std::vector<EffectTrigger> planEffects(BuildResult const& level, BuildConfig const& config);
}
