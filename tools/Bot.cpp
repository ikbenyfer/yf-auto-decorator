#include "Bot.hpp"
#include "../src/MacroPlayer.hpp"
#include "LevelBuilder.hpp"
#include "../tests/OrbCases.hpp"
#include "MusicSelector.hpp"
#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <fstream>
using namespace geode::prelude;
std::string devOut();
void devScreenshot(std::string const& name);

namespace {
    class Bot : public CCNode {
    public:
        std::vector<BotRun> runs;
        std::function<void(size_t, BotResult const&)> done;
        std::function<void()> finished;
        size_t index = 0;
        BotResult result;
        float nextShot = 0; int shot = 0;
        void takeShot(float) { if (active) devScreenshot(fmt::format("played_{}_{}", index, shot++)); }
        bool active = false, down = false, ended = false;
        int way = 0, deaths = 0;
        static Bot* get() { static Bot* b = [] { auto n = new Bot; n->init(); return n; }(); return b; }
        void later(SEL_SCHEDULE s, float t) { CCScheduler::get()->scheduleSelector(s, this, t, 0, 0.f, false); }

        void next(float) {
            if (index >= runs.size()) { CCScheduler::get()->setTimeScale(1); return finished(); }
            result = {};
            down = ended = false;
            way = deaths = 0;
            auto level = GJGameLevel::create();
            level->m_levelName = "bot";
            level->m_audioTrack = runs[index].track;
            level->m_levelType = GJLevelType::Editor;
            level->m_levelString = ZipUtils::compressString("kS38,1_40_2_125_3_255_11_255_12_255_13_255_4_-1_6_1000_7_1_15_1_18_0_8_1|1_0_2_102_3_255_11_255_12_255_13_255_4_-1_6_1001_7_1_15_1_18_0_8_1|,kA13,0,kA15,0,kA16,0,kA14,,kA6,0,kA7,0,kA17,0,kA18,0,kS39,0,kA2," + std::to_string(runs[index].mode) + ",kA3,0,kA8,0,kA4,0,kA9,0,kA10,0,kA11,0" + (runs[index].platformer ? ",kA22,1" : "") + runs[index].settings + ";" + runs[index].objects, false, 0, 11);
            if (auto const& full = runs[index].level; !full.empty()) level->m_levelString = full.starts_with("H4sI") ? full : ZipUtils::compressString(full, false, 0, 11);
            nextShot = 900; shot = 0;
            active = true;
            CCDirector::get()->replaceScene(PlayLayer::scene(level, false));
        }
        void step(GJBaseGameLayer* layer) {
            if (!active || ended) return;
            auto p = layer->m_player1;
            if (!p) return;
            BotStep s {static_cast<float>(p->getPositionX()), static_cast<float>(p->getPositionY()), p->m_yVelocity, p->m_isOnGround, down, p->m_isUpsideDown, p->m_isDashing, p->m_vehicleSize, layer->m_player2 ? static_cast<float>(layer->m_player2->getPositionY()) : 0.f, way, p->m_platformerXVelocity, p->m_decelerationRamp};
            s.frame = layer->m_gameState.m_currentProgress;
            if (result.steps.size() % 60 == 0) result.coins = layer->countCollectedUserCoins();
            result.steps.push_back(s);
            result.x = s.x; result.y = s.y;
            if (result.steps.size() % 480 == 0) {
                static std::ofstream sync(devOut() + "/sync.txt");
                auto engine = FMODAudioEngine::sharedEngine();
                sync << index << " level " << result.steps.size() / 240.f << " music " << engine->getMusicTimeMS(0) / 1000.f << " " << std::string(engine->getActiveMusic(0)) << std::endl;
            }
            if (s.x > runs[index].until) return this->end();
            if (static int const often = std::getenv("YFAD_SHOTSTEPS") ? std::atoi(std::getenv("YFAD_SHOTSTEPS")) : 0; often && result.steps.size() % often == 0) later(schedule_selector(Bot::takeShot), 0.f);
            if (runs[index].shots && s.x > nextShot) nextShot += std::getenv("YFAD_SHOT") ? std::atof(std::getenv("YFAD_SHOT")) : 1500, later(schedule_selector(Bot::takeShot), 0.f);
            bool want = runs[index].input(s);
            if (want != down) {
                if (std::getenv("YFAD_FRAMES")) { static std::ofstream f(devOut() + "/frames.txt"); f << result.steps.size() - 1 << " " << s.frame << " " << want << std::endl; }
                down = want; layer->handleButton(want, 1, true);
            }
            if (runs[index].walk) if (int const next = runs[index].walk(s, layer); next != way) {
                if (way) layer->handleButton(false, way < 0 ? 2 : 3, true);
                if (next) layer->handleButton(true, next < 0 ? 2 : 3, true);
                way = next;
            }
        }
        void end() {
            if (ended) return;
            ended = true;
            later(schedule_selector(Bot::leave), 0.05f);
        }
        void leave(float) {
            active = false;
            done(index, result);
            ++index;
            CCDirector::get()->replaceScene(CCScene::create());
            later(schedule_selector(Bot::next), 0.1f);
        }
    };
}

class $modify(GJBaseGameLayer) {
    void processCommands(float dt, bool half, bool last) {
        GJBaseGameLayer::processCommands(dt, half, last);
        if (typeinfo_cast<PlayLayer*>(static_cast<GJBaseGameLayer*>(this))) Bot::get()->step(this);
    }
};
class $modify(PlayLayer) {
    // The game pauses itself when its window loses the focus.
    void pauseGame(bool unfocused) { if (!Bot::get()->active && !yfad::macro::playing()) PlayLayer::pauseGame(unfocused); }
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto bot = Bot::get();
        // The game calls this once at the start for its own anti-cheat spike.
        bool fake = object && object == m_anticheatSpike;
        if (std::getenv("YFAD_GHOST") && bot->active && !fake) return;  // only to look at a level
        if (bot->active && !fake && !bot->ended && bot->runs[bot->index].lives > 1) log::info("death at step {} {} {} by {}", bot->result.steps.size(), m_player1->getPositionX(), m_player1->getPositionY(), object ? object->m_objectID : 0);
        if (bot->active && !fake && !bot->ended && ++bot->deaths >= bot->runs[bot->index].lives) { bot->result.died = true; bot->result.killer = object ? object->m_objectID : 0; bot->end(); }
        PlayLayer::destroyPlayer(player, object);
    }
    void checkpointActivated(CheckpointGameObject* object) {
        if (Bot::get()->active) log::info("checkpoint at {} {} with the player at {} {}", object->getPositionX(), object->getPositionY(), m_player1->getPositionX(), m_player1->getPositionY());
        PlayLayer::checkpointActivated(object);
    }
    void levelComplete() {
        auto bot = Bot::get();
        if (bot->active) { bot->result.completed = true; bot->end(); return; }
        PlayLayer::levelComplete();
    }
};

void botPlay(std::vector<BotRun> runs, std::function<void(size_t, BotResult const&)> done, std::function<void()> finished) {
    auto b = Bot::get();
    b->runs = std::move(runs); b->done = std::move(done); b->finished = std::move(finished); b->index = 0;
    b->later(schedule_selector(Bot::next), 0.1f);
}

// YFAD_BOT="first seed,count,seconds,time scale": every difficulty with each seed
void devBuiltLevels() {
    using namespace yfad;
    int first = 1, count = 2, seconds = 40; float scale = 4;
    if (auto v = std::getenv("YFAD_BOT")) std::sscanf(v, "%d,%d,%d,%f", &first, &count, &seconds, &scale);
    struct Case { BuildConfig config; BuildResult level; Simulator sim; Simulator::State state; size_t next = 0; float drift = 0, driftX = 0; bool down = false; };
    static std::vector<std::unique_ptr<Case>> cases;
    static int failed = 0;
    std::vector<BotRun> runs;
    for (int seed = first; seed < first + count; ++seed) for (int d = std::getenv("YFAD_HARD") ? std::atoi(std::getenv("YFAD_HARD")) : 0; d < kDifficultyCount; ++d) {
        BuildConfig config;
        config.seed = seed; config.seconds = seconds; config.difficulty = static_cast<Difficulty>(d);
        config.everything = true;
        config.modes.fill(true);
        if (auto mode = std::getenv("YFAD_MODE")) config.modes.fill(false), config.modes[std::atoi(mode)] = true, config.startMode = static_cast<Mode>(std::atoi(mode));
        auto song = GJGameLevel::create();
        song->m_audioTrack = music::pick(d, static_cast<float>(d), -1);
        config.beat = music::beatOf(song, 0);
        auto level = LevelBuilder::build(config);
        auto c = std::make_unique<Case>(Case {config, level, Simulator(level.objects)});
        c->state.mode = config.startMode, c->state.y = halfOf(config.startMode, false);
        BotRun run;
        run.mode = static_cast<int>(config.startMode);
        run.track = song->m_audioTrack;
        for (auto const& o : level.objects) run.objects += fmt::format("1,{},2,{},3,{}{};", o.id, o.x, o.y, (o.flipX ? ",4,1" : std::string()) + (o.flipY ? ",5,1" : "") + (o.rot != 0 ? fmt::format(",6,{:.0f}", o.rot) : "") + (o.id == part::Teleport ? fmt::format(",54,{:.0f}", o.offset) : ""));
        if (auto zoom = std::getenv("YFAD_ZOOM")) run.objects += fmt::format("1,1913,2,400,3,400,371,{},10,0.3;", zoom);
        run.shots = std::getenv("YFAD_SHOT") != nullptr;
        run.input = [c = c.get()](BotStep const& s) {
            float off = std::abs(s.y - 90 - static_cast<float>(c->state.y));
            if (off > 0.5f && s.x < c->level.endX - 700) {
                static std::ofstream trace(devOut() + "/drift.txt");
                trace << c->config.seed << "/" << static_cast<int>(c->config.difficulty) << " x " << s.x << " game " << s.y - 90 << " v " << s.vy << " g " << s.ground
                      << " sim " << c->state.y << " v " << c->state.v << " g " << c->state.ground << " mode " << static_cast<int>(c->state.mode) << " down " << s.down << "\n";
            }
            if (off > c->drift && s.x < c->level.endX - 700) c->drift = off, c->driftX = s.x;
            while (c->next < c->level.solution.size() && c->level.solution[c->next].x <= s.x + 0.6f * static_cast<float>(Simulator::stepX(c->state.speed))) c->down = c->level.solution[c->next++].down;
            c->sim.step(c->state, c->down);
            return c->down;
        };
        runs.push_back(run);
        cases.push_back(std::move(c));
    }
    CCScheduler::get()->setTimeScale(scale);
    static std::ofstream f(devOut() + "/bot.txt");
    botPlay(runs, [](size_t i, BotResult const& r) {
        auto& c = *cases[i];
        if (!r.completed) ++failed;
        if (std::getenv("YFAD_DUMP")) {  // for tests/replay.cpp
            std::ofstream d(devOut() + fmt::format("/run_{}_{}.txt", c.config.seed, static_cast<int>(c.config.difficulty)));
            d << c.level.objects.size() << "\n";
            for (auto const& o : c.level.objects) d << o.id << " " << o.x << " " << o.y << " " << o.flipY << " " << o.flipX << " " << o.rot << " " << o.offset << " " << o.tall << " " << o.look << "\n";
            d << r.steps.size() << "\n";
            for (auto const& s : r.steps) d << fmt::format("{} {} {} {} {} {} {}\n", s.x, s.y - 90, s.vy, s.ground, s.down, s.flipped, s.size);
            std::ofstream two(devOut() + fmt::format("/two_{}_{}.txt", c.config.seed, static_cast<int>(c.config.difficulty)));
            for (auto const& s : r.steps) if (s.y2) two << fmt::format("{} {} {}\n", s.x, s.y - 90, s.y2 - 90);
        }
        f << (r.completed ? "ok   " : "FAIL ") << "seed " << c.config.seed << " difficulty " << static_cast<int>(c.config.difficulty) << " x " << r.x << " of " << c.level.endX
          << " y " << r.y - 90 << " killer " << r.killer << " drift " << c.drift << " at " << c.driftX << " mode " << static_cast<int>(c.state.mode) << std::endl;
    }, [] { f << "DONE, " << failed << " failed" << std::endl; std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}

/// YFAD_DEV=switch : what every portal does to the vertical speed, from every form into every other
void devSwitches() {
    static std::vector<std::string> names;
    std::vector<BotRun> runs;
    using namespace yfad;
    for (int from = std::getenv("YFAD_FROM") ? std::atoi(std::getenv("YFAD_FROM")) : 0; from < kModeCount; ++from) for (int to = 0; to < kModeCount; ++to) for (int twice : {0}) {
        if (from == to) continue;
        BotRun r;
        if (from) r.objects = fmt::format("1,{},2,150,3,45;", part::Modes[from]);
        r.objects += "1,35,2,440,3,2;";
        r.objects += fmt::format("1,{},2,500,3,105,128,1,129,5;", part::Modes[to]);
        if (twice) r.objects += fmt::format("1,{},2,500,3,45,121,1;", part::Modes[to]);
        r.objects += "1,1,2,2000,3,810;";
        r.input = [from](BotStep const& s) { return from == static_cast<int>(Mode::Wave) && s.x > 430; };
        r.until = 490;
        runs.push_back(r);
        names.push_back(fmt::format("{} to {}{}", from, to, twice ? " twice" : ""));
    }
    CCScheduler::get()->setTimeScale(4);
    static std::ofstream f(devOut() + "/switch.txt");
    botPlay(runs, [](size_t i, BotResult const& r) {
        f << names[i];
        for (size_t k = 1; k < r.steps.size(); ++k) if (r.steps[k].x > 462 && r.steps[k].x < 478) f << fmt::format(" {:.3f}", r.steps[k].vy);
        f << std::endl;
    }, [] { std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}

void devPhysics() {
    struct Mode { char const* name; int portal; };
    static std::vector<std::string> names;
    std::vector<BotRun> runs;
    for (auto [name, portal] : {Mode {"cube", 12}, {"ship", 13}, {"ball", 47}, {"ufo", 111}, {"wave", 660}}) for (int speed : {201, 202, 203, 1334}) {
        BotRun r;
        r.objects = fmt::format("1,{},2,150,3,15;1,{},2,300,3,45;", speed, portal);
        // pad, orb and a drop from a platform, for the cube
        if (portal == 12) r.objects += "1,35,2,1500,3,2;1,36,2,2400,3,75;1,1,2,3000,3,15;1,1,2,3030,3,15;1,1,2,3060,3,15;";
        r.objects += "1,1,2,9000,3,810;";
        std::string n = name;
        r.input = [n](BotStep const& s) {
            auto in = [&](float a, float b) { return s.x >= a && s.x < b; };
            if (n == "cube") return in(700, 710) || in(2300, 2310) || in(2390, 2405) || in(2930, 2940);
            if (n == "ship") return in(700, 900) || in(1200, 1300) || in(1350, 1400) || in(1800, 3000);
            if (n == "ball") return in(700, 710) || in(1200, 1210) || in(1800, 1810);
            if (n == "ufo") return in(700, 710) || in(800, 810) || in(850, 860) || in(1500, 1510) || (s.x > 2000 && std::fmod(s.x, 60.f) < 10);
            return in(700, 800) || in(900, 950) || in(1000, 1400) || in(1800, 3000);
        };
        r.until = 3600;
        runs.push_back(r);
        names.push_back(n + "_" + std::to_string(speed));
    }
    botPlay(runs, [](size_t i, BotResult const& r) {
        std::ofstream f(devOut() + "/phys_" + names[i] + ".csv");
        for (auto const& s : r.steps) f << s.x << "," << s.y << "," << s.vy << "," << s.ground << "," << s.down << "\n";
        log::info("{} steps {} died {} by {} at {} {}", names[i], r.steps.size(), r.died, r.killer, r.x, r.y);
    }, [] { std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}

// YFAD_DEV=elements : what every orb, pad and portal does. One file for each case.
void devElements() {
    static std::vector<std::string> names;
    std::vector<BotRun> runs;
    auto add = [&](std::string name, std::string objects, std::vector<std::pair<float, float>> holds) {
        BotRun r;
        r.objects = objects + "1,1,2,9000,3,810;";
        r.input = [holds](BotStep const& s) { for (auto [a, b] : holds) if (s.x >= a && s.x < b) return true; return false; };
        r.until = 1600;
        runs.push_back(r);
        names.push_back(name);
    };
    auto obj = [](int id, float x, float y, std::string extra = "") { return fmt::format("1,{},2,{},3,{}{};", id, x, y, extra); };
    // A ceiling at 8 blocks, so upside down players land somewhere
    std::string roof;
    for (int c = 20; c < 70; ++c) roof += obj(1, c * 30 + 15, 255);
    constexpr std::array speeds {201, 202, 203, 1334, 200};
    auto floor = [&](int from, int to, int rows) { std::string out; for (int c = from; c < to; ++c) for (int r = 0; r < rows; ++r) out += obj(1, c * 30 + 15, r * 30 + 15); return out; };
    // Up a hill, over a platform and down again; or over the edge without a platform
    auto hill = [&](int rows, bool flat) {
        std::string out;
        for (int r = 0; r < rows; ++r) { out += obj(289, 915 + r * 30, 15 + r * 30) + floor(31 + r, 31 + rows, 1); if (r) for (int q = 1; q < r; ++q) out += obj(1, 915 + r * 30, 15 + q * 30); }
        if (!flat) return out;
        out += floor(30 + rows, 36 + rows, rows);
        for (int r = 0; r < rows; ++r) { out += obj(289, (36 + rows + r) * 30 + 15, 15 + (rows - 1 - r) * 30, ",4,1"); for (int q = 0; q < rows - 1 - r; ++q) out += obj(1, (36 + rows + r) * 30 + 15, 15 + q * 30); }
        return out;
    };
    auto wide = [&](bool flat) {
        std::string out = obj(291, 930, 15);
        if (flat) out += floor(32, 38, 1) + obj(291, 1170, 15, ",4,1");
        return out;
    };
    for (int v = 0; v < 5; ++v) {
        std::string start = obj(speeds[v], 150, 30), tag = fmt::format("_{}", v);
        add("hill1" + tag, start + hill(1, true), {});
        add("hill3" + tag, start + hill(3, true), {});
        add("wide" + tag, start + wide(true), {});
        add("edge1" + tag, start + hill(1, false), {});
        add("edge3" + tag, start + hill(3, false), {});
        add("edgew" + tag, start + wide(false), {});
        if (v) {
            add("robot_tap" + tag, start + obj(745, 500, 45), {{900, 902}});
            add("robot_hold" + tag, start + obj(745, 500, 45), {{900, 1150}});
            add("mini" + tag, start + obj(101, 300, 45), {{900, 905}});
            add("orb1333" + tag, start + roof + obj(1333, 960, 60), {{900, 905}, {950, 960}});
        }
        if (v == 4) add("cube" + tag, start, {{900, 905}}), add("wave" + tag, start + obj(660, 500, 45), {{800, 850}});
    }
    std::string start;
    add("hill3_jump", hill(3, true), {{940, 945}});
    add("down3_jump", hill(3, true), {{1200, 1205}});
    add("hill3_ball", obj(47, 500, 45) + hill(3, true), {});
    add("edge3_ball", obj(47, 500, 45) + hill(3, false), {});
    add("hill3_robot", obj(745, 500, 45) + hill(3, true), {});
    add("hill3_spider", obj(1331, 500, 45) + hill(3, true), {});
    add("hill3_mini", obj(101, 500, 45) + hill(3, true), {});
    add("hill3_ship", obj(13, 400, 45) + hill(3, true), {});
    add("spider_block", obj(1331, 500, 45) + floor(34, 50, 2) + obj(1, 1215, 195) + obj(1, 1245, 195), {{900, 905}, {1200, 1205}, {1300, 1305}, {1400, 1405}});
    add("teleport", obj(747, 960, 45, ",54,90"), {});
    for (int mode : {12, 13, 47, 111, 660, 745, 1331, 1933}) add(fmt::format("dual_{}", mode), obj(mode, 500, 45) + obj(286, 700, 45) + obj(287, 1300, 45), {{900, 950}, {1100, 1130}});
    add("dual_floor", obj(286, 700, 45) + floor(30, 34, 1) + obj(287, 1300, 45), {{870, 890}});
    CCScheduler::get()->setTimeScale(6);
    botPlay(runs, [](size_t i, BotResult const& r) {
        std::ofstream f(devOut() + "/el/" + names[i] + ".csv");
        for (auto const& s : r.steps) if (s.x > 480) f << s.x << "," << s.y - 90 << "," << s.vy << "," << s.ground << "," << s.down << "," << s.flipped << "," << s.dash << "," << s.size << "," << (s.y2 ? s.y2 - 90 : 0) << "\n";
        if (r.died) f << "died " << r.killer << "\n";
    }, [] { std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}

// YFAD_DEV=orbs : every orb and pad in every way of playing that is not the cube
void devOrbs() {
    static std::vector<std::string> names;
    std::vector<BotRun> runs;
    // Several copies of the game can share the work (YFAD_SHARD = which one of three).
    auto shard = std::getenv("YFAD_SHARD");
    int number = 0;
    for (auto const& c : yfad::orbCases()) {
        if (std::ifstream(devOut() + "/el2/" + c.name + ".csv") || (shard && number++ % 3 != std::atoi(shard))) continue;
        BotRun r;
        for (auto const& o : c.objects) r.objects += fmt::format("1,{},2,{},3,{}{}{};", o.id, o.x, o.y, o.flipY ? ",5,1" : "", o.rot != 0 ? fmt::format(",6,{:.0f}", o.rot) : "");
        r.objects += "1,1,2,9000,3,810;";
        r.input = [c](BotStep const& s) { return c.held(s.x); };
        r.until = 1000;
        runs.push_back(r);
        names.push_back(c.name);
    }
    CCScheduler::get()->setTimeScale(6);
    botPlay(runs, [](size_t i, BotResult const& r) {
        std::ofstream f(devOut() + "/el2/" + names[i] + ".csv");
        for (auto const& s : r.steps) if (s.x > 480) f << s.x << "," << s.y - 90 << "," << s.vy << "," << s.ground << "," << s.down << "," << s.flipped << "," << s.dash << "," << s.size << "," << (s.y2 ? s.y2 - 90 : 0) << "\n";
        if (r.died) f << "died " << r.killer << "\n";
    }, [] { std::ofstream(devOut() + "/done" + std::string(std::getenv("YFAD_SHARD") ? std::getenv("YFAD_SHARD") : "") + ".txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}
