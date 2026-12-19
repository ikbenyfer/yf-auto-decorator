// YFAD_DEV=boss : builds boss fights, decorates them and plays them the way the simulator did, with screenshots
#include "Bot.hpp"
#include "../src/Boss.hpp"
#include "../src/EditorIntegration.hpp"
#include "../src/MusicSelector.hpp"
#include <fstream>

using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devScreenshot(std::string const& name);

namespace {
    struct Case { char const* style; Difficulty difficulty; BossMode mode; int seed; int track; };
    constexpr std::array kCases {
        Case {"halloween", Difficulty::Hard, BossMode::Whole, 3, 3},
        Case {"aqua", Difficulty::Easy, BossMode::End, 4, 0},
        Case {"hell", Difficulty::ExtremeDemon, BossMode::Whole, 5, 19},
        Case {"christmas", Difficulty::Insane, BossMode::End, 6, 8},
        Case {"modern", Difficulty::HardDemon, BossMode::Whole, 7, 14},
        Case {"nine-circles", Difficulty::Hard, BossMode::Whole, 8, 8},
        Case {"final-fantasy", Difficulty::Hard, BossMode::Whole, 9, 3},
    };
    class BossTest : public CCNode {
        std::ofstream m_out;
        size_t m_first = std::getenv("YFAD_BOSS_FROM") ? std::atoi(std::getenv("YFAD_BOSS_FROM")) : 0, m_at = m_first;
        int m_failed = 0;
        std::vector<BotRun> m_runs;
        std::vector<BuildResult> m_levels;
        std::vector<int> m_starts;
    public:
        static BossTest* get() { static auto t = [] { auto n = new BossTest; n->init(); return n; }(); return t; }
        void later(SEL_SCHEDULE s, float t) { CCScheduler::get()->scheduleSelector(s, this, t, 0, 0.f, false); }
        void begin(float) {
            if (!m_out.is_open()) m_out.open(devOut() + "/boss.txt");
            auto level = GameLevelManager::get()->createNewLevel();
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(level, false));
            later(schedule_selector(BossTest::build), 1.5f);
        }
        void retry(float) { later(schedule_selector(BossTest::build), 0.5f); }
        void build(float) {
            auto layer = LevelEditorLayer::get();
            if (!layer) return later(schedule_selector(BossTest::retry), 0.1f);  // still opening
            auto const& c = kCases[m_at];
            BuildConfig config;
            config.seed = c.seed, config.difficulty = c.difficulty, config.boss = c.mode, config.bossStyle = styleIndex(c.style);
            config.seconds = 30, config.everything = true, config.smooth = true;
            config.modes.fill(true);
            if (m_at % 2 == 0 && m_at < 5) config.bossSeed = 1000 + static_cast<uint32_t>(m_at);  // a new one
            config.beat = music::beatOfGame(c.track);
            config.tempo = true;
            config.startSpeed = startSpeedOf(config.beat, config.difficulty);
            auto level = editor::placeLevel(layer, config, buildWithBoss(config));
            if (level.isErr() || !level.unwrap().boss) {
                ++m_failed;
                m_out << "FAIL " << c.style << " " << (level.isErr() ? level.unwrapErr() : "no boss") << std::endl;
                return this->next();
            }
            auto const& boss = *level.unwrap().boss;
            m_out << "built " << c.style << ": " << boss.name << " from " << boss.from << " to " << boss.to << ", " << boss.lasers << " lasers, " << boss.blocks << " blocks, " << layer->m_objects->count() << " objects" << std::endl;
            m_levels.push_back(level.unwrap()), m_starts.push_back(config.startSpeed);
            GenerationJob::start(layer, GenerationConfig::forStyle(config.bossStyle), nullptr, [this](JobResult const& r) {
                if (!r.ok()) ++m_failed, m_out << "FAIL decoration " << r.error << std::endl;
                later(schedule_selector(BossTest::keep), 0.1f);
            });
        }
        void keep(float) {
            BotRun run;
            run.level = LevelEditorLayer::get()->getLevelString();
            run.track = kCases[m_at].track;
            run.shots = std::getenv("YFAD_SHOT") != nullptr;
            run.input = [this, i = m_levels.size() - 1, next = size_t {0}, down = false](BotStep const& s) mutable {
                auto const& plan = m_levels[i].solution;
                while (next < plan.size() && plan[next].x <= s.x + 0.01f) down = plan[next++].down;
                return down;
            };
            m_runs.push_back(std::move(run));
            this->next();
        }
        /// Where the game and the simulator go different ways for good
        void compare(BuildResult const& level, BotResult const& r, int speed) {
            Simulator sim(level.objects);
            Simulator::State s;
            s.speed = speed;
            std::vector<std::string> log;
            size_t next = 0, off = 0, told = 0;
            bool down = false;
            for (auto const& g : r.steps) {
                log.push_back(fmt::format("x {:.3f}/{:.3f} y {:.3f}/{:.3f} v {:.3f}/{:.3f} mode {} ground {}/{} down {}", g.x, s.x, g.y - 90, s.y, g.vy, s.v, static_cast<int>(s.mode), g.ground, s.ground, down));
                off = std::abs(s.y - (g.y - 90)) > 1 ? off + 1 : 0;
                if (off == 12 && told++ < 4) {
                    size_t const at = log.size() - 13;
                    m_out << "  different from x " << r.steps[at].x << std::endl;
                    for (size_t k = at < 4 ? 0 : at - 4; k < at + 6; ++k) m_out << "    " << log[k] << std::endl;
                    for (auto const& o : level.objects) if (std::abs(o.x - r.steps[at].x) < 60) m_out << "      " << o.id << " at " << o.x << " " << o.y << (o.hidden ? " hidden" : "") << (o.group ? " thrown" : "") << std::endl;
                }
                while (next < level.solution.size() && level.solution[next].x <= g.x + 0.01f) down = level.solution[next++].down;
                sim.step(s, down);
            }
        }
        void next() {
            char const* most = std::getenv("YFAD_BOSS");
            if (++m_at < (most ? std::atoi(most) : kCases.size())) {
                CCDirector::get()->replaceScene(MenuLayer::scene(false));  // the old editor has to be gone first
                return later(schedule_selector(BossTest::begin), 1.f);
            }
            if (!std::getenv("YFAD_SHOT")) CCScheduler::get()->setTimeScale(4);
            botPlay(m_runs, [this](size_t i, BotResult const& r) {
                if (!r.completed) ++m_failed;
                m_out << (r.completed ? "ok   " : "FAIL ") << kCases[m_first + i].style << " played to x " << r.x << " of " << m_levels[i].endX << ", killer " << r.killer << " at height " << r.y - 90 << std::endl;
                if (!r.completed) for (auto const& o : m_levels[i].objects) if (std::abs(o.x - r.x) < 50) m_out << "    " << o.id << " at " << o.x << " " << o.y << (o.hidden ? " hidden" : "") << (o.group ? " thrown" : "") << std::endl;
                this->compare(m_levels[i], r, m_starts[i]);
            }, [this] {
                m_out << "DONE, " << m_failed << " failed" << std::endl;
                std::ofstream(devOut() + "/done.txt") << "ok";
                TerminateProcess(GetCurrentProcess(), 0);
            });
        }
    };
}

void devBossTest() { CCScheduler::get()->scheduleSelector(schedule_selector(BossTest::begin), BossTest::get(), 2.f, 0, 0.f, false); }
