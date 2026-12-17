#pragma once
#include "LevelBuilder.hpp"

/// Something to hear for a level of a test: sounds at some quarters of a beat, loud and quiet parts, sometimes a
/// shuffle or a tempo that moves a little. The tempo itself stays what it was.
inline void addSong(yfad::BuildConfig& config, uint64_t seed) {
    auto rng = yfad::Rng(seed).fork(0x5049);
    auto& beat = config.beat;
    beat.confidence = 1;
    config.tempo = true;
    int const bars = 160;
    if (rng.chance(0.25f)) beat.swing = {0, 1 / 3.0, 2 / 3.0, 5 / 6.0};
    bool const moves = rng.chance(0.25f);
    float const often[4] {0.9f, rng.range(0.05f, 0.5f), rng.range(0.3f, 0.9f), rng.range(0.05f, 0.5f)};
    float loud = 0.6f;
    for (int b = 0; b < bars; ++b) {
        bool const other = b % 8 == 0 && rng.chance(0.7f);
        if (other) loud = rng.range(0.2f, 1);
        beat.energy.push_back(loud), beat.change.push_back(other ? rng.range(0.4f, 1) : rng.range(0, 0.2f));
        if (moves) beat.shift.push_back(0.04f * std::sin(static_cast<float>(b) * 0.2f));
        for (int q = 0; q < 16; ++q) beat.hits.push_back(rng.chance(often[q % 4]) ? rng.range(0.6f, 1) : rng.range(0, 0.25f));
    }
}
