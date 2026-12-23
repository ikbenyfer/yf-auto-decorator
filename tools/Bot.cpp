#include "Bot.hpp"
#include "../src/MacroPlayer.hpp"
#include "LevelBuilder.hpp"
#include "Boss.hpp"
#include "Tune.hpp"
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
        float m_dt = 0;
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
            if (std::getenv("YFAD_MACROS")) {  // does the counter of the game go on evenly?
                static std::ofstream jumps(devOut() + "/jumps.txt");
                static long last = 0;
                long const off = static_cast<long>(s.frame) - 2 * static_cast<long>(result.steps.size());
                if (off != last || result.steps.empty()) jumps << index << " step " << result.steps.size() << " x " << s.x << " frame " << s.frame << " off " << off << " dt " << m_dt << std::endl, last = off;
            }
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
        Bot::get()->m_dt = dt;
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
        bool const macro = std::getenv("YFAD_MACROS") != nullptr;  // exactly what Play Macro does: buttons on frames
        if (macro) config.smooth = true;
        if (auto mode = std::getenv("YFAD_MODE")) config.modes.fill(false), config.modes[std::atoi(mode)] = true, config.startMode = static_cast<Mode>(std::atoi(mode));
        auto song = GJGameLevel::create();
        song->m_audioTrack = music::pick(d, static_cast<float>(d), -1);
        config.beat = music::beatOf(song, 0);
        if (std::getenv("YFAD_LIKE")) { auto& c = config; c.off.insert({45, 286, 1330}), c.space = 0, c.firework = false, c.tempo = c.beat.found(), c.boss = BossMode::End, c.bossSeed = 1 + seed; }  // the options of a player whose macro crashed
        auto level = buildWithBoss(config);
        if (auto buffs = std::getenv("YFAD_BUFF")) for (int i = 0; i < std::atoi(buffs); ++i) if (auto t = retune(level, config, true, seed * 10 + i); t.level.verified) level = t.level;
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
            if (std::getenv("YFAD_MACROS")) {  // where does the game get ahead of the simulator?
                static std::ofstream f(devOut() + "/ahead.txt");
                static double was = 0, before = 0;
                double const off = s.x - c->state.x, gone = s.x - before;
                if (s.frame == 2) was = off;
                if (std::abs(off - was) > 0.15) {
                    f << c->config.seed << "/" << static_cast<int>(c->config.difficulty) << " x " << s.x << " step " << gone << " sim " << c->state.x << " speed " << c->state.speed << " mini " << c->state.mini << " mode " << static_cast<int>(c->state.mode) << " off " << off << " was " << was << " dash " << s.dash << c->state.dash << " near";
                    for (auto const& o : c->level.objects) if (std::abs(o.x - s.x) < 45 && std::abs(o.y - (s.y - 90)) < 70 && o.id != part::Block) f << " " << o.id << "(" << o.x - s.x << ")";
                    f << std::endl, was = off;
                }
                before = s.x;
            }
            while (c->next < c->level.solution.size() && c->level.solution[c->next].x <= s.x + 0.6f * static_cast<float>(Simulator::stepX(c->state.speed))) c->down = c->level.solution[c->next++].down;
            c->sim.step(c->state, c->down);
            return c->down;
        };
        if (macro) {
            uint32_t frames = 0;
            int coins = 0;
            auto clicker = std::make_shared<macro::Clicker>();
            clicker->blind = std::getenv("YFAD_BLIND") != nullptr;
            clicker->start(macro::pressesOf(level, config, frames, std::getenv("YFAD_COINS") ? &coins : nullptr), level, config);
            run.lives = 12;
            auto record = std::make_shared<std::vector<macro::Press>>();
            run.input = [clicker, record, x = 0.f, was = false](BotStep const& s) mutable {
                if (s.frame <= 2 && x > 50) clicker->again(x), record->clear(), was = false;
                x = s.x;
                bool const down = clicker->want({s.x, s.y - 90, s.vy, s.ground, s.flipped});
                if (down != was) record->push_back({s.frame, 1, down}), was = down;
                return down;
            };
            if (std::getenv("YFAD_REPLAY")) {  // and then what was recorded, by the frames only, as other bots do
                runs.push_back(run);
                cases.push_back(std::make_unique<Case>(*c));
                run.lives = 1;
                run.input = [record, at = size_t {0}, down = false](BotStep const& s) mutable {
                    while (at < record->size() && (*record)[at].frame <= s.frame) down = (*record)[at++].down;
                    return down;
                };
            }
        }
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
          << " y " << r.y - 90 << " killer " << r.killer << " drift " << c.drift << " at " << c.driftX << " mode " << static_cast<int>(c.state.mode) << " coins " << r.coins << " crashed " << Bot::get()->deaths << std::endl;
    }, [] { f << "DONE, " << failed << " failed" << std::endl; std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}

/// YFAD_DEV=echo YFAD_LEVEL=<level string> YFAD_SONG=<id> YFAD_SEED=<seed> : the macro in a level of a player that crashed there.
/// The way through it comes from building the level again; a buff only changes the spikes.
void devEcho() {
    using namespace yfad;
    static std::ofstream f(devOut() + "/echo.txt");
    std::ifstream in(std::getenv("YFAD_LEVEL"), std::ios::binary);
    std::string const text((std::istreambuf_iterator<char>(in)), {});
    static BuildConfig c;
    auto song = GJGameLevel::create();
    song->m_songID = std::atoi(std::getenv("YFAD_SONG"));
    c.beat = music::beatOf(song, 0);
    c.seed = std::strtoull(std::getenv("YFAD_SEED"), nullptr, 10), c.seconds = 51, c.difficulty = Difficulty::ExtremeDemon, c.modes.fill(true), c.everything = c.smooth = true, c.tempo = c.beat.found();
    c.space = 0, c.firework = false, c.effects = kAllEffects & ~8u, c.boss = BossMode::End, c.bossSeed = 5, c.startSpeed = startSpeedOf(c.beat, c.difficulty);
    for (auto& o : c.offIn) o = {45, 286, 1329, 1330};
    auto level = buildWithBoss(c);
    std::vector<BuildObject> real;
    for (auto const& part : string::split(text, ";")) {
        auto const k = string::split(part, ",");
        std::map<std::string, std::string> d;
        for (size_t i = 0; i + 1 < k.size(); i += 2) d[k[i]] = k[i + 1];
        if (!d.contains("1") || !d.contains("2") || d.contains("121")) continue;
        auto num = [&](char const* key, float other) { auto it = d.find(key); return it == d.end() ? other : std::strtof(it->second.c_str(), nullptr); };
        BuildObject o;
        o.id = static_cast<int>(num("1", 0)), o.x = num("2", 0), o.y = num("3", 0), o.flipX = d.contains("4"), o.flipY = d.contains("5"), o.rot = num("6", 0), o.offset = num("54", 0), o.tall = num("129", 1);
        real.push_back(o);
    }
    if (std::getenv("YFAD_FRESH")) {  // or the same settings, built and buffed three times by this version
        for (int i = 0; i < 3; ++i) if (auto t = retune(level, c, true, 10 + i); t.level.verified) level = t.level;
        real = level.objects;
    }
    std::set<std::tuple<int, int, int>> has;
    for (auto const& o : real) has.insert({o.id, static_cast<int>(o.x), static_cast<int>(o.y)});
    int same = 0, all = 0;
    for (auto const& o : level.objects) if (!o.look && !o.group) ++all, same += has.contains({o.id, static_cast<int>(o.x), static_cast<int>(o.y)});
    f << "bpm " << c.beat.bpm() << " offset " << c.beat.offset << ", " << level.objects.size() << " objects, " << same << " of " << all << " are in the level of the player" << std::endl;
    std::erase_if(real, [](BuildObject const& o) { return hitbox(o.id).w <= 0; });
    level.objects = std::move(real);
    static BuildResult c2;
    c2 = level;
    static std::vector<macro::Press> p2;
    std::vector<BotRun> runs;
    static std::vector<std::string> names;
    for (int round = std::getenv("YFAD_COINS") ? 1 : 0; round < (std::getenv("YFAD_COINS") ? 2 : 3); ++round) for (bool blind : {true, false}) {
        if (blind && std::getenv("YFAD_COINS")) continue;
        uint32_t frames = 0;
        int coins = 0;
        auto clicker = std::make_shared<macro::Clicker>();
        clicker->blind = blind;
        auto presses = macro::pressesOf(level, c, frames, round ? &coins : nullptr);
        if (!round && blind) f << presses.size() << " clicks, end " << level.endX << std::endl;
        clicker->start(presses, level, c);
        if (!round) p2 = presses;
        BotRun run;
        run.level = text, run.lives = 4;
        if (std::getenv("YFAD_FRESH")) {
            run.level = text.substr(0, text.find(';') + 1);
            for (auto const& o : level.objects) run.level += fmt::format("1,{},2,{},3,{}{};", o.id, o.x, o.y, (o.flipX ? ",4,1" : std::string()) + (o.flipY ? ",5,1" : "") + (o.rot != 0 ? fmt::format(",6,{:.0f}", o.rot) : "") + (o.offset != 0 ? fmt::format(",54,{}", o.offset) : "") + (o.tall != 1 ? fmt::format(",128,1,129,{}", o.tall) : "") + (o.look ? ",121,1" : ""));
        }
        run.input = [clicker, x = 0.f](BotStep const& s) mutable {
            static std::vector<BotStep> last;
            if (s.frame <= 2) {
                while (last.size() > 2 && last[last.size() - 2].x == last.back().x) last.pop_back();
                if (x > 50 && last.size() > 45) {  // the game next to the simulator with the same clicks, where they first differ
                    Simulator const sim(c2.objects);
                    Simulator::State q;
                    q.mode = c.startMode, q.speed = c.startSpeed, q.y = halfOf(q.mode, false);
                    size_t at = 0;
                    while (at < last.size() && last[at].x <= 0) ++at;
                    if (at < last.size()) q.x = last[at].x;
                    std::vector<std::string> lines;
                    int more = -1;
                    for (; at + 1 < last.size() && more; ++at) {
                        auto const& g = last[at];
                        lines.push_back(fmt::format("      game x {:.1f} y {:.1f} v {:.2f} {}{}{}| sim x {:.1f} y {:.1f} v {:.2f} mode {} mini {} speed {} {}{}{}", g.x, g.y - 90, g.vy, g.ground ? "ground " : "", g.down ? "hold " : "", g.flipped ? "flipped " : "",
                            q.x, q.y, q.v, static_cast<int>(q.mode), q.mini, q.speed, q.ground ? "ground " : "", q.flipped ? "flipped " : "", q.dead ? "DEAD" : ""));
                        if (more < 0 && std::abs(g.y - 90 - q.y) > 1.5) more = 6;
                        if (more > 0) --more;
                        sim.step(q, last[at + 1].down);
                    }
                    for (size_t k = lines.size() > 22 ? lines.size() - 22 : 0; k < lines.size(); ++k) f << lines[k] << std::endl;
                    for (auto const& o : c2.objects) if (std::abs(o.x - q.x) < 50 && o.id != 1) f << "      " << o.id << " at " << o.x << " " << o.y << " rot " << o.rot << " flip " << o.flipY << std::endl;
                }
                last.clear();
            }
            last.push_back(s);
            if (s.frame <= 2 && x > 50) f << "   crashed at " << x << std::endl, clicker->again(x);
            x = s.x;
            return clicker->want({s.x, s.y - 90, s.vy, s.ground, s.flipped});
        };
        runs.push_back(run);
        names.push_back(fmt::format("{}{}", blind ? "old" : "new", round ? " with coins" : ""));
    }
    CCScheduler::get()->setTimeScale(6);
    botPlay(runs, [](size_t i, BotResult const& r) { f << names[i] << ": " << (r.completed ? "done" : "FAILED") << " at " << r.x << ", coins " << r.coins << ", crashed " << Bot::get()->deaths << " times, by " << r.killer << std::endl; },
        [] { f << "DONE" << std::endl; std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}

/// YFAD_DEV=spiders : at which distance does a spider pad, orb or click still take a plank or block next to the player?
void devSpiders() {
    using namespace yfad;
    static std::ofstream f(devOut() + "/spiders.txt");
    static std::vector<std::string> names;
    static std::vector<std::vector<BuildObject>> levels;
    std::vector<BotRun> runs;
    // kinds: a pad while walking, an orb, a click of the spider, a pad while falling
    int const first = std::getenv("YFAD_KIND") ? std::atoi(std::getenv("YFAD_KIND")) : 0;
    for (int speed : {0, 3}) for (int kind = first; kind < 4; ++kind) for (int what : {part::Plank}) for (int behind = 12; behind <= 32; behind += 2) {
        int const d = (kind == 0 ? -29 : kind == 1 ? -8 : kind == 3 ? 18 : 0) - behind;
        std::vector<BuildObject> o;
        for (int x = 15; x < 900; x += 30) o.push_back({part::Block, static_cast<float>(x), 255});
        o.push_back({what, 300.f + d, what == part::Plank ? 217.f : 195.f, what == part::Plank});
        if (speed) o.push_back({part::Speeds[speed], 60, 45});
        if (kind % 3 == 0) o.push_back({part::PadSpider, 300, 5.5f});
        if (kind == 1) o.push_back({part::OrbSpider, 300, 70});
        if (kind == 2) o.push_back({part::Modes[6], 100, 45});
        BotRun r;
        for (auto const& b : o) r.objects += fmt::format("1,{},2,{},3,{}{};", b.id, b.x, b.y, b.flipY ? ",5,1" : "");
        r.input = [kind](BotStep const& s) { return kind == 3 ? s.x > 190 && s.x < 196 : kind == 1 ? (s.x > 255 && s.x < 262) || (s.x > 290 && s.x < 300) : kind == 2 && s.x > 300 && s.x < 304; };
        r.until = 330;
        runs.push_back(r), levels.push_back(o);
        names.push_back(fmt::format("speed {} {} {} {}", speed, kind == 0 ? "pad" : kind == 1 ? "orb" : kind == 2 ? "click" : "falling", what, d));
    }
    CCScheduler::get()->setTimeScale(6);
    botPlay(runs, [](size_t i, BotResult const& r) {
        Simulator const sim(levels[i]);
        Simulator::State s;
        size_t at = 0;
        while (at < r.steps.size() && r.steps[at].x <= 0) ++at;
        if (at < r.steps.size()) s.x = r.steps[at].x;
        f << names[i];
        double was = 0, simWas = 0;
        bool game = false, ours = false;
        for (; at + 1 < r.steps.size() && !(game && ours); ++at) {
            auto const& g = r.steps[at];
            if (!game && g.y - 90 - was > 60 && g.x > 150) game = true, f << fmt::format(" game to {:.1f} at x {:.2f}", g.y - 90, g.x - 300);
            if (!ours && s.y - simWas > 60 && s.x > 150) ours = true, f << fmt::format(" sim to {:.1f} at x {:.2f}", s.y, s.x - 300);
            was = g.y - 90, simWas = s.y;
            sim.step(s, r.steps[at + 1].down);
        }
        f << (r.died ? " died" : "") << std::endl;
    }, [] { f << "DONE" << std::endl; std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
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
