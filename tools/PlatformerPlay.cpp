// YFAD_DEV=platformer: builds platformer levels in the editor and plays them in the real game. Developer tool.
// YFAD_CASE=<n>: only that one
#include "Bot.hpp"
#include "EditorIntegration.hpp"
#include "Platformer.hpp"
#include "PlatformerPopup.hpp"
#include "DecoratorPopup.hpp"
#include <Geode/Geode.hpp>
#include <fstream>
using namespace geode::prelude;
using namespace yfad;
using platformer::Kind;

std::string devOut();
void devScreenshot(std::string const& name);

namespace {
    struct Case { Kind kind; int difficulty; uint64_t seed; bool deco; };
    constexpr std::array kCases {
        Case {Kind::Rooms, 1, 11, true}, Case {Kind::Rooms, 8, 12, false}, Case {Kind::Obby, 4, 13, true}, Case {Kind::Obby, 9, 14, false},
        Case {Kind::OnlyUp, 2, 15, true}, Case {Kind::OnlyUp, 6, 16, false}, Case {Kind::Boss, 3, 17, true}, Case {Kind::Boss, 9, 18, false},
    };

    /// Plays the rooms the way the search found them: walks to the start of each, waits for what moves, and repeats the buttons.
    struct Player {
        platformer::Level level;
        size_t room = 0, next = 0;
        int time = 0, at = -1, way = 0, waited = 0;
        bool down = false;
        double drift = 0;
        std::string log;
        void step(BotStep const& s) {
            ++time;
            float const y = s.y - 90;
            if (room >= level.rooms.size()) { way = 1, down = false; return; }  // to the exit
            auto const& r = level.rooms[room];
            if (at < 0) {
                down = false;
                platformer::Walker::State now;
                now.x = s.x, now.vx = s.vx;
                way = platformer::settle(now, r.x);
                ++waited;
                if (way || !s.ground || std::abs(s.vx) > 0.01 || std::abs(s.x - r.x) > 1.2) return;
                if (r.timed && time % level.cycle) return;
                at = 0, next = 0, way = 0;
            }
            while (next < r.inputs.size() && r.inputs[next].step <= at) way = r.inputs[next].way, down = r.inputs[next].down, ++next;
            if (++at > r.steps) {
                log += fmt::format("    room {} {}: waited {}, ended {:.1f} {:.1f} from the middle of its end\n", room, r.name, waited, s.x - r.toX, y - r.toY);
                ++room, at = -1, way = 0, down = false, waited = 0;
            }
        }
    };

    class PlatformerTest : public CCNode {
        std::ofstream m_out;
        int m_failed = 0;
        size_t m_at = 0;
        std::vector<BotRun> m_runs;
        std::vector<std::shared_ptr<Player>> m_players;
        std::vector<size_t> m_cases;
        Ref<PlatformerPopup> m_popup;
    public:
        static PlatformerTest* get() { static auto t = [] { auto n = new PlatformerTest; n->init(); return n; }(); return t; }
        void later(SEL_SCHEDULE s, float t) { CCScheduler::get()->scheduleSelector(s, this, t, 0, 0.f, false); }
        void begin(float) {
            if (!m_out.is_open()) m_out.open(devOut() + "/platformer.txt");
            if (auto only = std::getenv("YFAD_CASE")) while (m_at < kCases.size() && static_cast<int>(m_at) != std::atoi(only)) ++m_at;
            auto level = GameLevelManager::get()->createNewLevel();
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(level, false));
            later(schedule_selector(PlatformerTest::menu), 1.5f);
        }
        void retry(float) { later(schedule_selector(PlatformerTest::menu), 0.5f); }
        void menu(float) {
            if (!LevelEditorLayer::get()) return later(schedule_selector(PlatformerTest::retry), 0.1f);
            if (!m_players.empty()) return later(schedule_selector(PlatformerTest::build), 0.1f);
            m_popup = PlatformerPopup::open(LevelEditorLayer::get(), [](auto) {}, nullptr);
            later(schedule_selector(PlatformerTest::shot), 0.6f);
        }
        void shot(float) {
            devScreenshot("platformer_menu");
            m_popup->removeFromParent();
            m_popup = nullptr;
            if (!std::getenv("YFAD_CLICK")) return later(schedule_selector(PlatformerTest::build), 0.1f);
            DecoratorPopup::open(LevelEditorLayer::get());
            m_click = 0;
            later(schedule_selector(PlatformerTest::click), 0.8f);
        }
        // The same buttons as a player: Build Level, the tab, a kind and a difficulty
        size_t m_click = 0;
        void again(float) { later(schedule_selector(PlatformerTest::click), 0.8f); }
        void click(float) {
            static constexpr std::array ids {"build-level", "platformer", "normal", "platformer", "kind-only-up", "difficulty-3"};
            if (m_click < ids.size()) {
                auto item = typeinfo_cast<CCMenuItem*>(CCDirector::get()->getRunningScene()->getChildByIDRecursive(ids[m_click]));
                m_out << (item ? "ok   click " : "FAIL no button ") << ids[m_click] << std::endl;
                m_failed += !item;
                ++m_click;
                if (item) item->activate();
                return later(schedule_selector(PlatformerTest::again), 0.1f);
            }
            auto layer = LevelEditorLayer::get();
            if (++m_click < 60 && (editor::findGenerated(layer).empty() || GenerationJob::isBusy())) return later(schedule_selector(PlatformerTest::again), 0.1f);
            auto built = editor::findBuilt(layer).size(), made = editor::findGenerated(layer).size();
            bool const ok = built && made && layer->m_levelSettings->m_platformerMode;
            m_failed += !ok;
            m_out << (ok ? "ok   " : "FAIL ") << built << " objects built, " << made << " decoration, platformer " << layer->m_levelSettings->m_platformerMode << std::endl;
            devScreenshot("platformer_clicked");
            // And a normal level in its place
            BuildConfig config;
            config.seed = 5, config.seconds = 20, config.everything = true;
            auto normal = editor::buildLevel(layer, config);
            bool const back = normal.isOk() && !layer->m_levelSettings->m_platformerMode;
            m_failed += !back;
            m_out << (back ? "ok   a normal level in its place" : "FAIL " + (normal.isErr() ? normal.unwrapErr() : std::string("still a platformer"))) << std::endl;
            m_out << "DONE, " << m_failed << " failed" << std::endl;
            std::ofstream(devOut() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        void build(float) {
            auto const& c = kCases[m_at];
            auto layer = LevelEditorLayer::get();
            platformer::Config config;
            config.kind = c.kind, config.difficulty = static_cast<Difficulty>(c.difficulty), config.seed = c.seed, config.rooms = 6;
            auto player = std::make_shared<Player>();
            player->level = platformer::build(config);
            auto const scenery = sceneryOf(c.seed, true);
            if (auto ready = editor::checkLevel(layer, {}, true); ready.isErr()) ++m_failed, m_out << "FAIL " << ready.unwrapErr() << std::endl;
            auto placed = editor::placePlatformer(layer, config, player->level, scenery.look.style, static_cast<uint32_t>(c.seed));
            m_out << (placed.isErr() ? "FAIL " + placed.unwrapErr() : fmt::format("built kind {} difficulty {}: {} rooms, {} objects, theme {}", static_cast<int>(c.kind), c.difficulty, player->level.rooms.size(), placed.unwrap(), scenery.name)) << std::endl;
            if (placed.isErr()) { ++m_failed; return this->next(); }
            m_players.push_back(player), m_cases.push_back(m_at);
            if (!c.deco) return later(schedule_selector(PlatformerTest::keep), 0.1f);
            GenerationJob::start(layer, scenery.look, nullptr, [this](JobResult const& r) {
                m_out << (r.ok() ? fmt::format("  {} decoration", r.placed) : "FAIL decoration " + r.error) << std::endl;
                m_failed += !r.ok();
                later(schedule_selector(PlatformerTest::keep), 0.1f);
            });
        }
        void keep(float) {
            BotRun run;
            run.level = LevelEditorLayer::get()->getLevelString();
            if (run.level.find("kA22,1") == std::string::npos) ++m_failed, m_out << "FAIL not a platformer level" << std::endl;
            run.shots = kCases[m_at].deco;
            auto player = m_players.back();
            run.input = [player](BotStep const& s) { player->step(s); return player->down; };
            run.walk = [player](BotStep const&, GJBaseGameLayer*) { return player->way; };
            m_runs.push_back(std::move(run));
            this->next();
        }
        void next() {
            if (++m_at < kCases.size() && !std::getenv("YFAD_CASE")) {
                CCDirector::get()->replaceScene(MenuLayer::scene(false));  // the old editor has to be gone first
                return later(schedule_selector(PlatformerTest::begin), 1.f);
            }
            CCScheduler::get()->setTimeScale(4);
            botPlay(m_runs, [this](size_t i, BotResult const& r) {
                auto const& p = *m_players[i];
                auto const& c = kCases[m_cases[i]];
                bool const all = r.completed && p.room >= p.level.rooms.size() - (c.kind == Kind::OnlyUp ? 1 : 0);
                m_failed += !all;
                m_out << (all ? "ok   " : "FAIL ") << "kind " << static_cast<int>(c.kind) << " difficulty " << c.difficulty << " room " << p.room << " of " << p.level.rooms.size() << " step " << p.at << " at " << r.x << " " << r.y - 90 << " killer " << r.killer << " after " << r.steps.size() / 240 << " s\n" << p.log << std::flush;
                if (all) return;
                if (p.room < p.level.rooms.size()) {
                    // Where it went another way than the search thought
                    auto const& room = p.level.rooms[p.room];
                    platformer::Walker const walker(p.level.pieces, p.level.movers);
                    platformer::Walker::State s;
                    int const start = static_cast<int>(r.steps.size()) - p.at;
                    if (p.at > 0 && start >= 0) {
                        s.x = r.steps[start].x, s.y = room.y;
                        size_t n = 0;
                        int way = 0;
                        bool down = false;
                        for (int k = 0; k < p.at && start + k < static_cast<int>(r.steps.size()); ++k) {
                            while (n < room.inputs.size() && room.inputs[n].step <= k) way = room.inputs[n].way, down = room.inputs[n].down, ++n;
                            auto const& g = r.steps[start + k];
                            if (k % 12 == 0 || k + 8 > p.at) m_out << fmt::format("      {} game {:.2f} {:.2f} v {:.2f} {:.2f} g{}  sim {:.2f} {:.2f} v {:.2f} {:.2f} g{} rides {}  way {} {}\n", k, g.x, g.y - 90, g.vx, g.vy, g.ground, s.x, s.y, s.vx, s.vy, s.ground, s.rides, way, down);
                            walker.step(s, way, down);
                        }
                    }
                    for (auto const& o : p.level.pieces) if (std::abs(o.x - r.x) < 150 && std::abs(o.y - r.y + 90) < 130) m_out << "      near " << o.id << " " << o.x << " " << o.y << " mover " << o.mover << (o.mover >= 0 ? fmt::format(" {} {} in {}", p.level.movers[o.mover].dx, p.level.movers[o.mover].dy, p.level.movers[o.mover].half) : "") << "\n";
                }
                m_out << std::flush;
            }, [this] {
                m_out << "DONE, " << m_failed << " failed" << std::endl;
                std::ofstream(devOut() + "/done.txt") << "ok";
                TerminateProcess(GetCurrentProcess(), 0);
            });
        }
    };
}

void devPlatformerPlay() { PlatformerTest::get()->later(schedule_selector(PlatformerTest::begin), 0.5f); }
