// YFAD_DEV=online : tries the menu in the main menu against the real repository.
// Makes one dev key and one beta key and switches both off at the end; tools/clean_keys.py removes them.
// YFAD_DEV=update : presses Update and stops when the new file is in place.
#include "../src/ModMenu.hpp"
#include <fstream>
using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devScreenshot(std::string const& name);

namespace {
    class OnlineTest : public CCNode {
        std::ofstream m_out;
        int m_failed = 0;
        size_t m_step = 0;
        std::vector<std::function<void()>> m_steps;
        Ref<ModMenu> m_menu;
        std::string m_devKey, m_betaKey, m_devId, m_betaId;

        void check(bool ok, std::string const& text) { m_out << (ok ? "ok    " : "FAIL  ") << text << std::endl; if (!ok) ++m_failed; }
        // A selector cannot plan itself again while it runs, so there are two.
        bool m_odd = false;
        void later(float t) { m_odd = !m_odd; CCScheduler::get()->scheduleSelector(m_odd ? schedule_selector(OnlineTest::next) : schedule_selector(OnlineTest::again), this, t, 0, 0.f, false); }
        void again(float t) { next(t); }
        void next(float) {
            if (m_step < m_steps.size()) return m_steps[m_step++]();
            m_out << "DONE, " << m_failed << " failed" << std::endl;
            std::ofstream(devOut() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        void press(CCNode* in, char const* id) {
            auto item = in ? typeinfo_cast<CCMenuItem*>(in->getChildByIDRecursive(id)) : nullptr;
            check(item, std::string("button ") + id);
            if (item) item->activate();
        }
        CCNode* find(char const* id) { return CCDirector::get()->getRunningScene()->getChildByIDRecursive(id); }
        online::Done expect(bool good, std::string text, std::function<void(std::string)> then = nullptr) {
            return [=, this](Result<std::string> r) {
                check(r.isOk() == good, text + ": " + (r.isOk() ? (then ? "ok" : r.unwrap()) : r.unwrapErr()));
                if (r.isOk() && then) then(r.unwrap());
                later(0.3f);
            };
        }

    public:
        static OnlineTest* get() { static auto t = [] { auto n = new OnlineTest; n->init(); return n; }(); return t; }
        void begin(float) {
            m_out.open(devOut() + "/online.txt");
            using namespace online;
            if (std::string(std::getenv("YFAD_DEV")) == "leave") {  // needs a beta version
                m_steps = {
                    [this] { m_menu = ModMenu::open(); later(4.f); },
                    [this] { devScreenshot("leave_menu"); press(find("yf.auto-decorator/mod-menu"), "leave-beta"); later(0.6f); },
                    [this] { devScreenshot("leave_ask"); if (auto p = CCDirector::get()->getRunningScene()->getChildByType<FLAlertLayer>(-1)) static_cast<CCMenuItem*>(p->m_button2->getParent())->activate(); later(8.f); },
                    [this] { devScreenshot("leave_done"); check(restartNeeded(), "the normal version is in place"); later(0.1f); },
                };
                return later(0.1f);
            }
            if (std::string(std::getenv("YFAD_DEV")) == "update") {
                m_steps = {
                    [this] { checkUpdate([this](auto r) {
                        check(r.isOk() && r.unwrap(), "an update is found: " + (r.isErr() ? r.unwrapErr() : r.unwrap() ? r.unwrap()->version : "none"));
                        later(0.1f); }); },
                    [this] { if (!knownUpdate()) return later(0.1f);
                        auto bad = *knownUpdate(); bad.sha256[0] = bad.sha256[0] == '0' ? '1' : '0'; install(bad, expect(false, "a damaged download is refused")); },
                    [this] { if (!knownUpdate()) return later(0.1f); install(*knownUpdate(), expect(true, "installed")); },
                    [this] { check(restartNeeded(), "waiting for a restart"); later(0.1f); },
                };
                if (std::getenv("YFAD_KEY")) m_steps.push_back([this] { useKey(std::getenv("YFAD_KEY"), expect(true, "use a key made outside the game")); });
                return later(0.1f);
            }
            m_steps = {
                [this] { forgetKey(); devScreenshot("online_main"); check(find("yf.auto-decorator/menu-button"), "red button in the main menu");
                    if (auto b = typeinfo_cast<CCMenuItem*>(find("yf.auto-decorator/menu-button"))) b->activate(); later(2.5f); },
                [this] { devScreenshot("online_menu"); auto menu = find("yf.auto-decorator/mod-menu"); check(menu, "menu opens");
                    check(rank() == Rank::Player && menu && !menu->getChildByIDRecursive("dev-menu"), "a player has no dev menu");
                    check(allowed(Feature::BuildLevel), "players can build levels"); check(!DevMenu::open(), "the dev menu does not open for players");
                    press(menu, "insert-key"); later(0.6f); },
                [this] { devScreenshot("online_key"); useKey("DEV-WRONG-WRONG-WRONG-WRONG", expect(false, "wrong key")); },
                [this] { makeKey(Rank::Dev, "", expect(true, "make a dev key", [this](auto k) { m_devKey = k; m_devId = keys().back().id; })); },
                [this] { useKey(m_devKey, expect(true, "use the dev key")); },
                [this] { check(rank() == Rank::Dev, "rank is dev"); check(!keys().back().owner.empty(), "the dev key is claimed");
                    makeKey(Rank::Beta, "", expect(false, "a beta key needs a player")); },
                [this] { makeKey(Rank::Beta, std::getenv("YFAD_PLAYER"), expect(true, "make a beta key", [this](auto k) { m_betaKey = k; m_betaId = keys().back().id; })); },
                [this] { m_menu = ModMenu::open(); DevMenu::open(); later(2.f); },
                [this] { devScreenshot("online_dev"); press(find("yf.auto-decorator/dev-menu"), "tab-keys"); later(0.4f); },
                [this] { devScreenshot("online_keys"); press(find("yf.auto-decorator/dev-menu"), "tab-feedback"); later(3.f); },
                [this] { devScreenshot("online_feedback"); press(find("yf.auto-decorator/dev-menu"), "read-0"); later(0.6f); },
                [this] { devScreenshot("online_read"); press(find("yf.auto-decorator/dev-menu"), "done-0"); later(5.f); },
                [this] { check(!find("done-0"), "the feedback is off the list"); FeedbackPopup::open(); later(0.6f); },
                [this] { devScreenshot("online_send"); m_out << feedbackUrl("Bug", "It's 100% broken & \"weird\"") << std::endl; setFeature(Feature::AutoMusic, Rank::Beta, expect(true, "feature for beta")); },
                [this] { check(allowed(Feature::AutoMusic), "a dev can use beta features"); forgetKey(); check(!allowed(Feature::AutoMusic), "a player cannot");
                    useKey(m_betaKey, expect(true, "use the beta key")); },
                [this] { check(rank() == Rank::Beta && allowed(Feature::AutoMusic), "a beta playtester can");
                    _putenv_s("YFAD_PLAYER", "Somebody Else"); check(rank() == Rank::Player, "another player has no rank with it"); useKey(m_betaKey, expect(false, "another player uses the key")); },
                [this] { _putenv_s("YFAD_PLAYER", "Tester"); setKeyEnabled(m_betaId, false, expect(true, "switch off the beta key")); },
                [this] { check(rank() == Rank::Player, "the rank is gone"); setFeature(Feature::AutoMusic, Rank::Player, expect(true, "feature for everybody")); },
                [this] { check(allowed(Feature::AutoMusic), "players can use it again"); setKeyEnabled(m_devId, false, expect(true, "switch off the dev key")); },
            };
            if (std::getenv("YFAD_LOOK")) m_steps.resize(2);  // only look at the menu
            later(1.f);
        }
    };
}
void devOnlineTest() { CCScheduler::get()->scheduleSelector(schedule_selector(OnlineTest::begin), OnlineTest::get(), 3.f, 0, 0.f, false); }
