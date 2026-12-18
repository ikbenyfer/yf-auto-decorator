// YFAD_DEV=platformer: builds platformer levels in the editor and plays them in the real game. Developer tool.
// YFAD_CASE=<n>: only that one
#include "Bot.hpp"
#include "EditorIntegration.hpp"
#include "Platformer.hpp"
#include "Boss.hpp"
#include "PlatformerPopup.hpp"
#include "MusicSelector.hpp"
#include "DecoratorPopup.hpp"
#include "PlatformerPlayer.hpp"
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
        Case {Kind::ShipBoss, 0, 19, true}, Case {Kind::ShipBoss, 4, 21, false}, Case {Kind::ShipBoss, 7, 22, false}, Case {Kind::ShipBoss, 9, 20, true},
        Case {Kind::Tower, 2, 23, true}, Case {Kind::Tower, 7, 24, false},
        Case {Kind::Rooms, 2, 25, true}, Case {Kind::Rooms, 7, 26, false},  // with YFAD_ROOM=16: ship rooms
    };

    class PlatformerTest : public CCNode {
        std::ofstream m_out;
        int m_failed = 0;
        size_t m_at = 0;
        std::vector<BotRun> m_runs;
        std::vector<std::shared_ptr<dev::Player>> m_players;
        std::vector<size_t> m_cases;
        Ref<PlatformerPopup> m_popup;
    public:
        static PlatformerTest* get() { static auto t = [] { auto n = new PlatformerTest; n->init(); return n; }(); return t; }
        void later(SEL_SCHEDULE s, float t) { CCScheduler::get()->scheduleSelector(s, this, t, 0, 0.f, false); }
        void begin(float) {
            if (!m_out.is_open()) m_out.open(devOut() + "/platformer.txt");
            if (auto only = std::getenv("YFAD_CASE")) while (m_at < kCases.size() && static_cast<int>(m_at) < std::atoi(only)) ++m_at;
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
            static constexpr std::array ids {"build-level", "platformer", "normal", "platformer", "kind-only-up", "checkpoint-count", "difficulty-3"};
            if (m_click < ids.size()) {
                if (std::string_view(ids[m_click]) == "checkpoint-count") {
                    auto field = typeinfo_cast<TextInput*>(CCDirector::get()->getRunningScene()->getChildByIDRecursive(ids[m_click]));
                    if (field) field->setString("2", true);
                    devScreenshot("platformer_checks");
                    m_out << (field ? "ok   checkpoints typed" : "FAIL no checkpoints") << std::endl;
                    m_failed += !field;
                    ++m_click;
                    return later(schedule_selector(PlatformerTest::again), 0.1f);
                }
                auto item = typeinfo_cast<CCMenuItem*>(CCDirector::get()->getRunningScene()->getChildByIDRecursive(ids[m_click]));
                m_out << (item ? "ok   click " : "FAIL no button ") << ids[m_click] << std::endl;
                m_failed += !item;
                ++m_click;
                if (item) item->activate();
                return later(schedule_selector(PlatformerTest::again), 0.1f);
            }
            auto layer = LevelEditorLayer::get();
            if (++m_click < 60 && (editor::findGenerated(layer).empty() || GenerationJob::isBusy())) return later(schedule_selector(PlatformerTest::again), 0.1f);
            static int waited = 0;
            if (int const song = layer->m_level->m_songID; song && !music::isReady(song) && ++waited < 20) return later(schedule_selector(PlatformerTest::again), 0.1f);
            auto built = editor::findBuilt(layer).size(), made = editor::findGenerated(layer).size();
            bool const ok = built && made && layer->m_levelSettings->m_platformerMode;
            m_failed += !ok;
            m_out << (ok ? "ok   " : "FAIL ") << built << " objects built, " << made << " decoration, platformer " << layer->m_levelSettings->m_platformerMode << std::endl;
            devScreenshot("platformer_clicked");
            int checks = 0;
            for (auto object : editor::findBuilt(layer)) checks += object->m_objectID == 2063;
            m_failed += checks != 2;
            int const song = layer->m_level->m_songID;
            m_out << (checks == 2 ? "ok   " : "FAIL ") << checks << " checkpoints, song " << song << " track " << layer->m_level->m_audioTrack << " downloaded " << (song ? music::isReady(song) : false) << std::endl;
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
            config.kind = c.kind, config.difficulty = static_cast<Difficulty>(c.difficulty), config.seed = c.seed, config.rooms = std::getenv("YFAD_ROOMS") ? std::atoi(std::getenv("YFAD_ROOMS")) : 6;
            auto player = std::make_shared<dev::Player>();
            auto const scenery = sceneryOf(c.seed, true);
            auto const eye = bossEye(scenery.look.style, static_cast<uint32_t>(c.seed));
            config.eyeX = eye.x * 0.8f, config.eyeY = eye.y * 0.8f;
            player->level = platformer::build(config);
            if (auto ready = editor::checkLevel(layer, {}, true); ready.isErr()) ++m_failed, m_out << "FAIL " << ready.unwrapErr() << std::endl;
            auto placed = editor::placePlatformer(layer, config, player->level, scenery.look.style, static_cast<uint32_t>(c.seed));
            m_out << (placed.isErr() ? "FAIL " + placed.unwrapErr() : fmt::format("built kind {} difficulty {}: {} rooms, {} objects, theme {}", static_cast<int>(c.kind), c.difficulty, player->level.rooms.size(), placed.unwrap(), scenery.name)) << std::endl;
            if (placed.isErr()) { ++m_failed; return this->next(); }
            m_players.push_back(player), m_cases.push_back(m_at);
            if (!c.deco || c.kind == Kind::Rooms) return later(schedule_selector(PlatformerTest::keep), 0.1f);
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
            if (std::getenv("YFAD_RESPAWN")) run.lives = 4;
            auto player = m_players.back();
            run.input = [player](BotStep const& s) { player->step(s); return player->down; };
            run.walk = [player](BotStep const&, GJBaseGameLayer*) { return player->way; };
            m_runs.push_back(std::move(run));
            this->next();
        }
        void next() {
            if (++m_at < kCases.size() && (!std::getenv("YFAD_CASE") || std::getenv("YFAD_CASES"))) {
                CCDirector::get()->replaceScene(MenuLayer::scene(false));  // the old editor has to be gone first
                return later(schedule_selector(PlatformerTest::begin), 1.f);
            }
            CCScheduler::get()->setTimeScale(4);
            botPlay(m_runs, [this](size_t i, BotResult const& played) {
                auto r = played;
                if (kCases[m_cases[i]].kind == Kind::ShipBoss) { r.x -= platformer::kFightAway; for (auto& s : r.steps) s.x -= platformer::kFightAway; }
                auto const& p = *m_players[i];
                auto const& c = kCases[m_cases[i]];
                bool const all = r.completed && p.room >= p.level.rooms.size() - (c.kind == Kind::OnlyUp || c.kind == Kind::Tower || c.kind == Kind::ShipBoss ? 1 : 0);
                m_failed += !all;
                m_out << (all ? "ok   " : "FAIL ") << "kind " << static_cast<int>(c.kind) << " difficulty " << c.difficulty << " room " << p.room << " of " << p.level.rooms.size() << " step " << p.at << " at " << r.x << " " << r.y - 90 << " killer " << r.killer << " after " << r.steps.size() / 240 << " s\n" << p.log << std::flush;
                if (all) return;
                if (p.room < p.level.rooms.size()) {
                    // Where it went another way than the search thought
                    auto const& room = p.level.rooms[p.room];
                    platformer::Walker const walker(p.level.during(room), p.level.movers, room.ship);
                    platformer::Walker::State s;
                    int const start = static_cast<int>(r.steps.size()) - p.at;
                    if (p.at > 0 && start >= 0) {
                        s.x = r.steps[start].x, s.y = room.ship ? r.steps[start].y - 90 : room.y;
                        if (room.ship) s.vx = r.steps[start].vx, s.vy = r.steps[start].vy, s.slides = false;
                        int told = 0;
                        size_t n = 0;
                        int way = 0;
                        bool down = false;
                        for (int k = 0; k < p.at && start + k < static_cast<int>(r.steps.size()); ++k) {
                            while (n < room.inputs.size() && room.inputs[n].step <= k) way = room.inputs[n].way, down = room.inputs[n].down, ++n;
                            auto const& g = r.steps[start + k];
                            if (k + 3 > p.at || (std::abs(g.y - 90 - s.y) + std::abs(g.x - s.x) > 0.5 && told++ < 4)) m_out << fmt::format("      {} game {:.2f} {:.2f} v {:.2f} {:.2f} g{}  sim {:.2f} {:.2f} v {:.2f} {:.2f} g{} rides {}  way {} {}\n", k, g.x, g.y - 90, g.vx, g.vy, g.ground, s.x, s.y, s.vx, s.vy, s.ground, s.rides, way, down);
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

/// Asks the game which songs exist and may be used. YFAD_SONGS=<ids with commas>
class SongCheck : public CCNode, public MusicDownloadDelegate {
    std::vector<int> m_ids;
    size_t m_at = 0;
    std::ofstream m_out;
public:
    static SongCheck* get() { static auto s = [] { auto n = new SongCheck; n->init(); return n; }(); return s; }
    void start(float) {
        m_out.open(devOut() + "/songs.txt");
        std::stringstream list(std::getenv("YFAD_SONGS") ? std::getenv("YFAD_SONGS") : "");
        for (std::string id; std::getline(list, id, ',');) m_ids.push_back(std::atoi(id.c_str()));
        MusicDownloadManager::sharedState()->addMusicDownloadDelegate(this);
        CCScheduler::get()->scheduleSelector(schedule_selector(SongCheck::ask), this, 1.2f, false);
    }
    void ask(float) {
        if (m_at >= m_ids.size()) {
            m_out << "DONE" << std::endl;
            std::ofstream(devOut() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        auto manager = MusicDownloadManager::sharedState();
        int const id = m_ids[m_at++];
        if (auto info = manager->getSongInfoObject(id)) return this->loadSongInfoFinished(info);
        manager->getSongInfo(id, true);
    }
    void loadSongInfoFinished(SongInfoObject* o) override { m_out << o->m_songID << " | " << std::string(o->m_songName) << " | " << std::string(o->m_artistName) << " | " << o->m_fileSize << std::endl; }
    void loadSongInfoFailed(int id, GJSongError e) override { m_out << id << " no " << static_cast<int>(e) << std::endl; }
};
void devSongs() { CCScheduler::get()->scheduleSelector(schedule_selector(SongCheck::start), SongCheck::get(), 0, 0, 1.f, false); }
