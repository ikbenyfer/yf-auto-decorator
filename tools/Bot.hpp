#pragma once
// Plays levels in the real game with scripted input. Developer tool, not in release builds.
#include <functional>
#include <string>
#include <vector>

struct BotStep { float x, y; double vy; bool ground, down; bool flipped = false, dash = false; float size = 1; float y2 = 0; int way = 0; double vx = 0; float ramp = 0; unsigned frame = 0; };
class GJBaseGameLayer;
struct BotRun {
    bool platformer = false;
    std::function<int(BotStep const&, GJBaseGameLayer*)> walk;  // platformer: -1 = left, 1 = right
    int lives = 1;                                        // how often it may die
    std::string settings;                                 // more settings of the level
    int mode = 0;  // form at the start
    std::string objects;                                  // object strings, ground at y 90... as saved by the game
    std::function<bool(BotStep const&)> input;            // called every physics step: hold the button?
    std::string level;                                    // instead of objects: a whole level string
    int track = 0;                                        // song of the game
    bool shots = false;                                   // screenshots while playing
    float until = 1e9f;                                   // stop here; otherwise at the end of the level or the first death
};
struct BotResult { std::vector<BotStep> steps; bool died = false, completed = false; float x = 0, y = 0; int killer = 0; int coins = 0; };
/// Plays the runs one after another, calls done for each of them.
void botPlay(std::vector<BotRun> runs, std::function<void(size_t, BotResult const&)> done, std::function<void()> finished);
void devPhysics();
void devPlatformerPhysics();
void devPlatformerPlay();
void devSongs();
void devSwitches();
void devElements();
void devOrbs();
void devBuiltLevels();
void devEcho();
void devSpiders();
void devBuildTest();
