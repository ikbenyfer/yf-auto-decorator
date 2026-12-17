#include "MusicSelector.hpp"
#include "EditorIntegration.hpp"
#include "StylePresets.hpp"
#include <random>

using namespace geode::prelude;

namespace yfad::music {
namespace {
    enum Mood { Bright = 1, Electronic = 2, Dark = 4 };
    struct Song { int track; float energy; int moods; };
    // The main levels, by how fast and heavy their music is
    constexpr std::array kSongs {
        Song {0, 0.5f, Bright},                 // Stereo Madness
        Song {1, 1.0f, Bright},                 // Back On Track
        Song {2, 1.5f, Bright | Electronic},    // Polargeist
        Song {3, 2.0f, Bright},                 // Dry Out
        Song {4, 2.5f, Electronic},             // Base After Base
        Song {5, 3.0f, Dark | Electronic},      // Can't Let Go
        Song {6, 3.0f, Bright},                 // Jumper
        Song {7, 3.5f, Electronic | Dark},      // Time Machine
        Song {8, 3.5f, Electronic | Bright},    // Cycles
        Song {9, 4.5f, Electronic},             // xStep
        Song {10, 5.0f, Electronic | Dark},     // Clutterfunk
        Song {11, 5.5f, Electronic | Bright},   // Theory of Everything
        Song {12, 5.0f, Electronic | Bright},   // Electroman Adventures
        Song {13, 7.5f, Dark},                  // Clubstep
        Song {14, 7.0f, Electronic},            // Electrodynamix
        Song {15, 6.0f, Electronic | Bright},   // Hexagon Force
        Song {16, 5.5f, Bright | Electronic},   // Blast Processing
        Song {17, 8.5f, Electronic | Dark},     // Theory of Everything 2
        Song {18, 6.5f, Electronic | Dark},     // Geometrical Dominator
        Song {19, 9.0f, Dark | Electronic},     // Deadlocked
        Song {20, 7.0f, Electronic | Bright},   // Fingerdash
    };

    int moodOf(int style) {
        auto const& key = builtinStyles()[std::clamp(style, 0, kBuiltinStyles - 1)].key;
        for (auto name : {"hell", "fire", "halloween", "null"}) if (key.starts_with(name)) return Dark;
        for (auto name : {"glow", "minimal", "ice", "nature", "aqua", "candy", "christmas"}) if (key.starts_with(name)) return Bright;
        return Electronic;
    }
}

    static float lengthOfFile(std::string path) {
        if (path.empty()) return 0;
        path = CCFileUtils::get()->fullPathForFilename(path.c_str(), false);
        static std::map<std::string, float> known;
        if (auto it = known.find(path); it != known.end()) return it->second;
        auto system = FMODAudioEngine::sharedEngine()->m_system;
        FMOD::Sound* sound = nullptr;
        unsigned int length = 0;
        if (!system || system->createSound(path.c_str(), FMOD_OPENONLY | FMOD_CREATESTREAM | FMOD_ACCURATETIME, nullptr, &sound) != FMOD_OK || !sound) return 0;
        if (sound->getLength(&length, FMOD_TIMEUNIT_MS) != FMOD_OK) length = 0;
        sound->release();
        return known[path] = length / 1000.f;
    }

    float lengthOfTrack(int track) { return lengthOfFile(LevelTools::getAudioFileName(track)); }
    std::string trackTitle(int track) { return LevelTools::getAudioTitle(track); }

    float lengthOf(GJGameLevel* level) {
        if (!hasCustomSong(level)) return lengthOfTrack(level->m_audioTrack);
        auto manager = MusicDownloadManager::sharedState();
        return manager->isSongDownloaded(level->m_songID) ? lengthOfFile(manager->pathForSong(level->m_songID)) : 0;
    }

    float longest() {
        float most = 0;
        for (auto const& song : kSongs) most = std::max(most, lengthOfTrack(song.track));
        return most;
    }

    /// With atLeast only songs of that many seconds count, or the longest one when there are none.
    int pick(int style, float energy, int current, float atLeast) {
        if (atLeast > 0) atLeast = std::min(atLeast, longest());
        int mood = moodOf(style);
        std::mt19937 random {std::random_device {}()};
        std::uniform_real_distribution<float> noise(0, 1.5f);
        int best = 0;
        float lowest = 1e9f;
        for (auto const& song : kSongs) {
            if (song.track == current && atLeast <= 0) continue;
            if (atLeast > 0 && lengthOfTrack(song.track) < atLeast - 0.01f) continue;
            float cost = std::abs(song.energy - energy) + (song.moods & mood ? 0 : 2.f) + (song.track == current ? 3.f : 0.f) + noise(random);
            if (cost < lowest) lowest = cost, best = song.track;
        }
        return best;
    }

    float energyOf(LevelEditorLayer* layer) {
        auto analysis = LevelAnalyzer::analyze(editor::readLevel(layer));
        if (analysis.empty()) return 2;
        // Built levels have about 1 spike in 10 blocks when easy and 6 in an extreme demon.
        return std::clamp(analysis.hazardCount * 16.f / std::max(60, analysis.cols), 0.f, 9.f);
    }

    bool hasCustomSong(GJGameLevel* level) { return level->m_songID > 0; }

    /// The first minutes of a song, as mono samples at kBeatRate
    static std::vector<float> decode(std::string const& path) {
        std::vector<float> out;
        auto system = FMODAudioEngine::sharedEngine()->m_system;
        FMOD::Sound* sound = nullptr;
        if (!system || system->createSound(path.c_str(), FMOD_OPENONLY | FMOD_CREATESTREAM | FMOD_LOOP_OFF, nullptr, &sound) != FMOD_OK || !sound) return out;
        FMOD_SOUND_FORMAT format;
        int channels = 0, bits = 0, priority = 0;
        float rate = 0;
        sound->getFormat(nullptr, &format, &channels, &bits);
        sound->getDefaults(&rate, &priority);
        bool real = format == FMOD_SOUND_FORMAT_PCMFLOAT;
        if (channels > 0 && rate >= kBeatRate && (real || format == FMOD_SOUND_FORMAT_PCM16)) {
            size_t frame = static_cast<size_t>(channels) * (real ? 4 : 2), most = kBeatRate * 240;
            std::vector<char> buffer(frame * 16384);
            double step = rate / kBeatRate, next = step, at = 0, sum = 0;
            int count = 0;
            while (out.size() < most) {
                unsigned int read = 0;
                auto result = sound->readData(buffer.data(), static_cast<unsigned int>(buffer.size()), &read);
                for (size_t i = 0; i + frame <= read; i += frame) {
                    for (int c = 0; c < channels; ++c) {
                        if (real) {
                            float v;
                            std::memcpy(&v, &buffer[i + c * 4], 4);
                            sum += v;
                        } else {
                            int16_t v;
                            std::memcpy(&v, &buffer[i + c * 2], 2);
                            sum += v / 32768.0;
                        }
                    }
                    ++count;
                    if (++at >= next) {
                        out.push_back(static_cast<float>(sum / (count * channels)));
                        next += step;
                        sum = count = 0;
                    }
                }
                if (result != FMOD_OK || !read) break;
            }
        }
        sound->release();
        return out;
    }

    BeatMap beatOf(LevelEditorLayer* layer) { return beatOf(layer->m_level, layer->m_levelSettings->m_songOffset); }

    BeatMap beatOf(GJGameLevel* level, float songOffset) {
        std::string path;
        if (hasCustomSong(level)) {
            auto manager = MusicDownloadManager::sharedState();
            if (manager->isSongDownloaded(level->m_songID)) path = manager->pathForSong(level->m_songID);
        } else {
            path = LevelTools::getAudioFileName(level->m_audioTrack);
        }
        if (path.empty()) return {};
        path = CCFileUtils::get()->fullPathForFilename(path.c_str(), false);
        // Measured once for every song
        static std::map<std::string, BeatMap> known;
        auto it = known.find(path);
        if (it == known.end()) {
            auto samples = decode(path);
            it = known.emplace(path, findBeat(samples.data(), samples.size())).first;
            auto const& m = it->second;
            log::info("Beat: {:.2f} bpm, first bar at {:.3f} s, confidence {:.2f}, {} samples", m.bpm(), m.offset, m.confidence, samples.size());
        }
        auto map = it->second;
        if (!map.found()) return {};
        // The level may start later in the song.
        double bar = map.period * 4, start = songOffset;
        int skipped = std::max(0, static_cast<int>(std::ceil((start - map.offset) / bar)));
        map.offset += skipped * bar - start;
        map.energy.erase(map.energy.begin(), map.energy.begin() + std::min<size_t>(skipped, map.energy.size()));
        return map;
    }

    std::string titleOf(int songID) {
        auto info = MusicDownloadManager::sharedState()->getSongInfoObject(songID);
        std::string name = info ? std::string(info->m_songName) : "";
        return name.empty() ? fmt::format("song {}", songID) : name;
    }

    std::string apply(GJGameLevel* level, int style, float energy, float atLeast) {
        int track = pick(style, energy, hasCustomSong(level) ? -1 : level->m_audioTrack, atLeast);
        level->m_songID = 0;
        level->m_audioTrack = track;
        std::string title = LevelTools::getAudioTitle(track);
        log::info("Music: {} ({}), energy {:.1f}", title, track, energy);
        return title;
    }
}
