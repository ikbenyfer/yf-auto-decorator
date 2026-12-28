// YFAD_DEV=ideas : the options of the More screen in the real editor (YFAD_OUT/ideas.txt, ideas_*.ppm).
#include "../src/BuildPopup.hpp"
#include "../src/DecoratorPopup.hpp"
#include "../src/Effects.hpp"
#include "../src/MorePopup.hpp"
#include "../src/MusicSelector.hpp"
#include "../src/ThemeTools.hpp"
#include <fstream>

using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devScreenshot(std::string const& name);
void devScreen();

namespace {
    class IdeasTest : public CCNode {
        std::ofstream m_out;
        int m_failed = 0;
        size_t m_step = 0;
        bool m_odd = false;
        std::vector<std::function<void()>> m_steps;
        Ref<GJGameLevel> m_level;
        std::vector<std::string> m_before;
        size_t m_outside = 0;

        void check(bool ok, std::string const& what) { m_out << (ok ? "ok    " : "FAIL  ") << what << std::endl; m_failed += !ok; }
        void later(float t) { m_odd = !m_odd; CCScheduler::get()->scheduleSelector(m_odd ? schedule_selector(IdeasTest::next) : schedule_selector(IdeasTest::again), this, t, 0, 0.f, false); }
        void again(float t) { next(t); }
        void next(float) {
            if (GenerationJob::isBusy()) return later(0.3f);
            if (m_step < m_steps.size()) { m_steps[m_step++](); return later(0.6f); }
            m_out << "DONE, " << m_failed << " failed" << std::endl;
            std::ofstream(devOut() + "/results.txt") << "DONE, " << m_failed << " failed\n";
            std::ofstream(devOut() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        static LevelEditorLayer* editorLayer() { return LevelEditorLayer::get(); }
        CCNode* find(char const* id) { return CCDirector::get()->getRunningScene()->getChildByIDRecursive(id); }
        void press(char const* id) {
            auto item = typeinfo_cast<CCMenuItem*>(this->find(id));
            check(item, std::string("button ") + id);
            if (item) item->activate();
        }
        void type(char const* id, std::string const& value) {
            auto input = typeinfo_cast<TextInput*>(this->find(id));
            check(input, std::string("text ") + id);
            if (input) input->setString(value, true);
        }
        void closeAll() {
            auto children = CCDirector::get()->getRunningScene()->getChildren();
            for (int i = static_cast<int>(children->count()) - 1; i >= 0; --i) if (auto popup = typeinfo_cast<Popup*>(static_cast<CCNode*>(children->objectAtIndex(i)))) popup->onClose(nullptr);
        }
        std::vector<std::string> own() {
            std::vector<std::string> out;
            for (auto o : CCArrayExt<GameObject*>(editorLayer()->m_objects)) if (!editor::isGenerated(o)) out.push_back(o->getSaveString(editorLayer()));
            std::sort(out.begin(), out.end());
            return out;
        }
        template <class Fn> size_t count(Fn&& fn) {
            size_t n = 0;
            for (auto o : editor::findGenerated(editorLayer())) n += fn(o);
            return n;
        }
        void run(char const* name, GenerationConfig config) {
            auto start = std::chrono::steady_clock::now();
            std::string const what = name;
            GenerationJob::start(editorLayer(), config, nullptr, [this, what, start](JobResult const& r) {
                m_out << what << ": placed " << r.placed << ", replaced " << r.replaced << ", rejected " << r.rejected << ", drops " << r.drops << ", " << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() << " s " << r.error << std::endl;
                check(r.ok() && !r.rejected, what);
                check(editor::findGenerated(editorLayer()).size() == r.placed || what == "range", what + ": everything is recognised");
                auto now = this->own();
                check(now == m_before, what + ": the level itself did not change");
                if (now != m_before) {
                    std::vector<std::string> gone, added;
                    std::set_difference(m_before.begin(), m_before.end(), now.begin(), now.end(), std::back_inserter(gone));
                    std::set_difference(now.begin(), now.end(), m_before.begin(), m_before.end(), std::back_inserter(added));
                    m_out << gone.size() << " gone, " << added.size() << " new" << std::endl;
                    for (size_t i = 0; i < std::min<size_t>(3, std::min(gone.size(), added.size())); ++i) m_out << "  was " << gone[i] << std::endl << "  now " << added[i] << std::endl;
                }
            });
        }
        void view(float x, float scale) {
            auto layer = editorLayer();
            layer->m_objectLayer->setScale(scale);
            layer->m_objectLayer->setPosition({-x * scale, 20});
            layer->m_editorUI->setVisible(false);
        }

    public:
        static IdeasTest* get() { static auto t = [] { auto n = new IdeasTest; n->init(); return n; }(); return t; }

        void begin(float) {
            devScreen();
            m_out.open(devOut() + "/ideas.txt");
            m_level = GameLevelManager::get()->createNewLevel();
            m_level->m_levelName = "Cursed Orbit";
            m_level->m_audioTrack = 11;
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(m_level, false));
            auto base = GenerationConfig::forStyle(styleIndex("neon"));
            base.seed = 7;
            auto all = base;
            all.blocks3D = all.drops = all.intro = true, all.detail = 200, all.parts = {{styleIndex("hell"), 35}, {styleIndex("ice"), 70}};
            m_steps = {
                [=] {}, [=] {}, [=] {}, [=] {},
                [=, this] {
                    BuildConfig c;
                    c.difficulty = Difficulty::Harder, c.seconds = 60, c.seed = 5, c.everything = true, c.beat = music::beatOf(editorLayer());
                    auto r = editor::buildLevel(editorLayer(), c);
                    check(r.isOk(), "a level to decorate " + (r.isErr() ? r.unwrapErr() : ""));
                    (void)editorLayer()->getLevelString();  // the game itself adds 155 to every object when it saves
                    m_before = this->own();
                    auto drops = findDrops(c.beat, 60);
                    for (auto const& d : drops) m_out << "drop at " << d.time << " for " << d.length << " s, x " << editorLayer()->posForTime(d.time).x << std::endl;
                    this->run("plain", base);
                },
                [=, this] { this->view(1500, 0.8f); },
                [=, this] { devScreenshot("ideas_plain"); this->run("everything", all); },
                [=, this] {
                    this->view(1500, 0.8f);
                    check(count([](GameObject* o) { return o->m_objectID == 899; }) == 6, "colors go over twice");
                    m_out << "pulses " << count([](GameObject* o) { return o->m_objectID == 1006; }) << std::endl;
                    check(count([](GameObject* o) { return o->m_objectID == 1006; }) > 0 && count([](GameObject* o) { return o->m_objectID == 1006; }) <= 20, "a few pulses at the drops");
                    check(count([](GameObject* o) { return o->m_objectID == 914; }) == 1, "the name is there");
                    for (auto o : editor::findGenerated(editorLayer())) if (o->m_objectID == 914 || o->m_objectID == 899) m_out << o->getSaveString(editorLayer()) << std::endl;
                },
                [=, this] { devScreenshot("ideas_everything"); this->view(-60, 0.8f); },
                [=, this] { devScreenshot("ideas_intro"); float end = 0; for (auto o : editor::findBuilt(editorLayer())) end = std::max(end, o->getPositionX()); this->view(end - 520, 0.8f); },
                [=, this] {
                    devScreenshot("ideas_end");
                    float x = 0;
                    for (auto o : editor::findGenerated(editorLayer())) if (o->m_objectID == 899) { x = o->getPositionX(); break; }
                    this->view(x, 0.5f);
                },
                [=, this] {
                    devScreenshot("ideas_change");
                    auto c = all;
                    c.parts.clear(), c.ranged = true, c.rangeFrom = 3000, c.rangeTo = 4200, c.style = styleIndex("candy"), c.palette = builtinStyles()[c.style].palette;
                    m_outside = count([](GameObject* o) { return o->getPositionX() < 3000 || o->getPositionX() >= 4200; });
                    this->run("range", c);
                },
                [=, this] {
                    check(count([](GameObject* o) { return o->getPositionX() < 3000 || o->getPositionX() >= 4200; }) == m_outside, "the rest of the decoration stays");
                    this->view(2700, 0.4f);
                },
                [=, this] { devScreenshot("ideas_range"); auto c = base; c.lowDetail = true; this->run("low", c); },
                [=, this] { this->view(1500, 0.8f); },
                [=, this] {
                    devScreenshot("ideas_low");
                    check(count([](GameObject* o) { return o->m_isTrigger; }) == 0, "old triggers are gone");
                    check(editor::undoGeneration(editorLayer()).isOk() && this->own() == m_before, "undo");
                    editor::removeGenerated(editorLayer());
                    check(editor::findGenerated(editorLayer()).empty() && this->own() == m_before, "remove");
                    editorLayer()->m_editorUI->setVisible(true);
                    currentConfig() = base;
                    DecoratorPopup::open(editorLayer());
                },
                [=] {},
                [=, this] { devScreenshot("ideas_menu"); this->press("more"); },
                [=, this] { devScreenshot("ideas_more"); this->press("theme-parts"); },
                [=, this] { this->press("part-1"); },
                [=, this] { this->press("style-5"); },
                [=, this] { devScreenshot("ideas_parts"); check(currentConfig().parts.size() == 1 && currentConfig().parts[0].style == 5, "a part"); this->closeAll(); },
                [=, this] { DecoratorPopup::open(editorLayer()); },
                [=, this] { this->press("more"); },
                [=, this] { this->press("copy-style"); },
                [=, this] { devScreenshot("ideas_levels"); if (this->find("copy-1")) this->press("copy-1"); },
                [=, this] { this->closeAll(); },
                [=, this] { DecoratorPopup::open(editorLayer()); },
                [=, this] { this->press("more"); },
                [=, this] { this->press("share-code"); this->press("enter-code"); },
                [=, this] { this->type("code", "AB1.wrong"); this->press("use"); },
                [=, this] { devScreenshot("ideas_code"); auto c = GenerationConfig::forStyle(styleIndex("sakura")); this->type("code", themeToCode(c)); this->press("use"); },
                [=, this] { check(currentConfig().style == styleIndex("sakura"), "the code of a friend"); devScreenshot("ideas_after_code"); },
                [=, this] { this->press("describe"); },
                [=, this] { (void)editor::removeBuilt(editorLayer()); this->type("description", "donker, ijs, makkelijk, ship en wave, 30 seconden"); },
                [=, this] { devScreenshot("ideas_describe"); this->press("describe-build"); },
                [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {},
                [=, this] {
                    devScreenshot("ideas_built");
                    check(currentConfig().style == styleIndex("ice"), "ice");
                    check(buildOptions().seconds == 30 && editor::lastPlaced() && editor::lastPlaced()->seconds < 45, "a level of 30 seconds");
                    check(!editor::findGenerated(editorLayer()).empty(), "it is decorated");
                    int ship = editorLayer()->m_levelSettings->m_startMode == 1, wave = editorLayer()->m_levelSettings->m_startMode == 4, other = !ship && !wave;
                    for (auto o : editor::findBuilt(editorLayer())) {
                        if (o->m_objectID == 13) ++ship;
                        if (o->m_objectID == 660) ++wave;
                        for (int id : {12, 47, 111, 745, 1331, 1933}) other += o->m_objectID == id;
                    }
                    check(ship && wave && !other, fmt::format("only ship and wave: {} {} {}", ship, wave, other));
                },
            };
            later(1);
        }
    };
}

void devIdeas() { CCScheduler::get()->scheduleSelector(schedule_selector(IdeasTest::begin), IdeasTest::get(), 1.f, 0, 0.f, false); }
