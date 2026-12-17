// YFAD_DEV=daily : makes the level of today twice (it has to be the same), and tries the song lists of the build menu
#include "../src/BuildPopup.hpp"
#include "../src/DailyPopup.hpp"
#include "../src/ModMenu.hpp"
#include <fstream>

using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devScreenshot(std::string const& name);

namespace {
    class DailyTest : public CCNode {
        std::ofstream m_out;
        int m_failed = 0, m_round = 0;
        size_t m_step = 0;
        std::vector<std::string> m_made;
        std::vector<std::function<void()>> m_steps;
        BuildPopup* m_build = nullptr;
        GJGameLevel* m_level = nullptr;
        void check(bool ok, std::string const& what) { m_out << (ok ? "ok   " : "FAIL ") << what << std::endl; if (!ok) ++m_failed; }
        bool m_odd = false;
        void again(float t) { step(t); }
        void later(float t) { m_odd = !m_odd; CCScheduler::get()->scheduleSelector(m_odd ? schedule_selector(DailyTest::step) : schedule_selector(DailyTest::again), this, t, 0, 0.f, false); }
        void step(float) { if (m_step < m_steps.size()) m_steps[m_step++](); }
        void press(CCNode* popup, char const* id) {
            auto button = popup ? typeinfo_cast<CCMenuItem*>(popup->getChildByIDRecursive(id)) : nullptr;
            check(button, std::string("button ") + id);
            if (button) button->activate();
        }
        bool m_built = false;
        int m_waited = 0;
        std::string m_song;
        void wait() {
            if (m_built || ++m_waited > 60) return later(0.1f);
            m_steps.insert(m_steps.begin() + m_step, [this] { wait(); });
            later(1);
        }
        void make() {
            auto start = std::chrono::steady_clock::now();
            DailyPopup::s_ready = [this, start](GJGameLevel* level) {
                m_level = level;
                m_made.push_back(level->m_levelString);
                check(m_made.back().size() > 1000, fmt::format("level {} \"{}\", {} bytes, after {:.1f} s", ++m_round, std::string(level->m_levelName), m_made.back().size(), std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()));
                devScreenshot("daily_editor");
                later(1);
            };
            DailyPopup::open()->make();
        }
    public:
        static DailyTest* get() { static auto t = [] { auto n = new DailyTest; n->init(); return n; }(); return t; }
        void begin(float) {
            m_out.open(devOut() + "/daily.txt");
            auto const plan = daily::planOf(daily::today());
            m_out << plan.date << " difficulty " << static_cast<int>(plan.difficulty) << " style " << plan.style << " track " << plan.track << " boss " << static_cast<int>(plan.boss) << std::endl;
            m_steps = {
                [this] { ModMenu::open(); later(1); },
                [this] { devScreenshot("daily_menu"); press(CCScene::get()->getChildByID("mod-menu"_spr), "daily"); later(1); },
                [this] { devScreenshot("daily_popup"); check(!DailyPopup::levelOf(daily::planOf(daily::today())), "not made yet"); make(); },
                [this] {
                    auto plan = daily::planOf(daily::today());
                    check(DailyPopup::levelOf(plan) == m_level, "it is found again");
                    check(m_level->m_audioTrack == plan.track && m_level->m_songID == 0, "with its song");
                    m_level->m_normalPercent = 100;
                    check(DailyPopup::streak() == 1, "a streak of one day");
                    m_level->m_normalPercent = 0;
                    m_level->m_levelName = "Old";
                    CCDirector::get()->replaceScene(MenuLayer::scene(false));
                    later(1.5f);
                },
                [this] { make(); },
                [this] {
                    auto inside = [](std::string const& s) { return std::string(ZipUtils::decompressString(s, false, 0)); };
                    auto a = inside(m_made[0]), b = inside(m_made.back());
                    check(a.size() > 1000 && a == b, fmt::format("the same level both times ({} and {} bytes)", a.size(), b.size()));
                    std::ofstream(devOut() + "/daily_a.lvl") << a;
                    std::ofstream(devOut() + "/daily_b.lvl") << b;
                    CCDirector::get()->replaceScene(EditLevelLayer::scene(m_level));
                    later(1.5f);
                },
                [this] { devScreenshot("daily_level"); CCDirector::get()->replaceScene(LevelEditorLayer::scene(GameLevelManager::get()->createNewLevel(), false)); later(1.5f); },
                [this] { m_build = BuildPopup::open(LevelEditorLayer::get(), [this](bool, std::string const& song) { m_built = true, m_song = song; }); later(0.6f); },
                [this] { devScreenshot("daily_build"); press(m_build, "ncs"); later(4); },
                [this] {
                    devScreenshot("daily_ncs");
                    auto browser = CCScene::get()->getChildByType<MusicBrowser>(0);
                    check(browser, "the NCS list opens");
                    if (browser) browser->m_songID = 10000001, browser->m_selectedCell = true, browser->onClose(nullptr);
                    check(buildOptions().songID == 10000001, "the song of NCS is used");
                    later(0.6f);
                },
                [this] { press(m_build, "saved-songs"); later(1.5f); },
                [this] {
                    devScreenshot("daily_saved");
                    auto browser = CCScene::get()->getChildByType<GJSongBrowser>(0);
                    check(browser, "the saved songs open");
                    if (browser) browser->m_songID = 803223, browser->m_selected = true, browser->exitLayer(nullptr);
                    later(1);
                },
                [this] {
                    check(buildOptions().songID == 803223, "the saved song is used");
                    devScreenshot("daily_build2");
                    press(m_build, "extras");
                    later(0.8f);
                },
                [this] {
                    devScreenshot("daily_extras");
                    if (auto extras = CCScene::get()->getChildByID("extras-popup"_spr)) extras->removeFromParent();
                    m_build->useSong(10013018);
                    buildOptions().boss = 2, buildOptions().newBoss = true, buildOptions().seconds = 30;
                    m_build->build(Difficulty::Easy);
                    later(1);
                },
                [this] { wait(); },
                [this] {
                    check(m_built, "a level on a song of NCS: " + m_song);
                    buildOptions().boss = 0, buildOptions().songID = 0;
                    m_out << "DONE, " << m_failed << " failed" << std::endl;
                    std::ofstream(devOut() + "/done.txt") << "ok";
                    TerminateProcess(GetCurrentProcess(), 0);
                },
            };
            later(1);
        }
    };
}

void devDailyTest() { CCScheduler::get()->scheduleSelector(schedule_selector(DailyTest::begin), DailyTest::get(), 2.f, 0, 0.f, false); }
