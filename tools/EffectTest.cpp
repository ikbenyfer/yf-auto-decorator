// YFAD_DEV=effects : plays every trigger effect in an empty level, with a screenshot of each
#include "../src/BuildPopup.hpp"
#include "../src/EditorIntegration.hpp"
#include "../src/Effects.hpp"
#include <fstream>

using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devScreenshot(std::string const& name);

namespace {
    constexpr float kGap = 450, kStart = 600;
    class EffectTest : public CCNode {
        std::ofstream m_out;
        std::vector<EffectTrigger> m_list;
        size_t m_at = 0;
        int m_shot = 0;
        bool m_play = false;
        float m_wait = 0;
    public:
        static EffectTest* get() { static auto t = [] { auto n = new EffectTest; n->init(); return n; }(); return t; }
        void begin(float) {
            m_out.open(devOut() + "/effects.txt");
            auto level = GameLevelManager::get()->createNewLevel();
            level->m_levelName = "YFAD Effects";
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(level, false));
            CCScheduler::get()->scheduleSelector(schedule_selector(EffectTest::place), this, 2.f, 0, 0.f, false);
        }
        void place(float) {
            auto layer = LevelEditorLayer::get();
            std::string data;
            for (int i = 0; i < 400; ++i) data += fmt::format("1,{},2,{},3,{};", i % 7 ? 211 : 36, 300 + i * 60, i % 7 ? 165 : 195);
            layer->createObjectsFromString(data, true, true);
            auto add = [&](int id, float value, float in, float hold, float out, int channel) { m_list.push_back({id, kStart + m_list.size() * kGap, 435, value, in, hold, out, channel}); };
            add(trigger::Pulse, 1.7f, 0, 0.02f, 0.5f, 1000);
            add(trigger::Pulse, 1.3f, 0, 0.02f, 0.5f, 1000);
            for (int id : {trigger::Glitch, trigger::RadialBlur, trigger::Grayscale, trigger::Invert}) add(id, 1, 0.1f, 0, 0, 0), add(id, 0, 0.3f, 0, 0, 0);
            for (int id : {23, 24, 25, 26, 27, 28, 55, 56, 57, 58, 59, 22}) add(id, 0, 0, 0, 0, 0);
            auto made = editor::placeTriggers(layer, m_list);
            for (auto o : CCArrayExt<GameObject*>(made)) m_out << o->getPositionX() << " " << std::string(o->getSaveString(layer)) << std::endl;
            CCScheduler::get()->scheduleSelector(schedule_selector(EffectTest::play), this, 0.5f, 0, 0.f, false);
        }
        void play(float) {
            auto level = LevelEditorLayer::get()->m_level;
            level->m_levelString = ZipUtils::compressString(LevelEditorLayer::get()->getLevelString(), false, 0, 11);
            CCDirector::get()->replaceScene(PlayLayer::scene(level, false));
            CCScheduler::get()->scheduleSelector(schedule_selector(EffectTest::watch), this, 0, kCCRepeatForever, 0.f, false);
        }
        void watch(float) {
            if (!PlayLayer::get() || !PlayLayer::get()->m_player1) return;
            float const x = PlayLayer::get()->m_player1->getPositionX();
            constexpr std::array after {20.f, 90.f, 250.f};
            if (m_at >= m_list.size() || (m_wait += 1 / 60.f) > 120) {
                m_out << "DONE at " << x << std::endl;
                std::ofstream(devOut() + "/done.txt") << "ok";
                TerminateProcess(GetCurrentProcess(), 0);
            }
            if (x < m_list[m_at].x + after[m_shot]) return;
            devScreenshot(fmt::format("fx_{:02}_{}", m_at, m_shot));
            if (++m_shot == 3) m_shot = 0, ++m_at;
        }
    };
}

void devEffectTest() { CCScheduler::get()->scheduleSelector(schedule_selector(EffectTest::begin), EffectTest::get(), 1.f, 0, 0.f, false); }
