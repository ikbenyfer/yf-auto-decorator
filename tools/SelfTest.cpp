// Runs the complete mod inside the real Level Editor (YFAD_DEV=test, only with -DYFAD_DEVTOOLS=ON).
// Results go to YFAD_OUT/results.txt, screenshots to YFAD_OUT/*.ppm
#include "BackupManager.hpp"
#include "DecoratorPopup.hpp"
#include "PresetStorage.hpp"
#include "PreviewSystem.hpp"
#include <fstream>

using namespace geode::prelude;
using namespace yfad;

void devScreenshot(std::string const& name);
std::string devOut();

namespace {
    std::ofstream s_out;
    int s_failed = 0;
    void note(std::string const& line) { s_out << line << std::endl; log::info("{}", line); }
    void check(bool ok, std::string const& what) {
        note((ok ? "ok    " : "FAIL  ") + what);
        s_failed += !ok;
    }

    std::string object(int id, float x, float y, std::string const& extra = "") {
        return fmt::format("1,{},2,{},3,{}{};", id, x, y, extra);
    }
    std::string cell(int id, int c, int r, std::string const& extra = "") { return object(id, c * 30 + 15, r * 30 + 15, extra); }

    /// A small but complete level: cube, ship and ball parts, slopes, slabs, saws, orbs, a moving block.
    std::string testLevel() {
        std::string s;
        auto box = [&](int c, int r, int w, int h) { for (int i = 0; i < w; ++i) for (int j = 0; j < h; ++j) s += cell(1, c + i, r + j); };
        box(12, 0, 5, 1); s += cell(8, 18, 0); s += cell(8, 19, 0);
        box(21, 0, 4, 3); s += cell(8, 23, 3);
        s += cell(36, 27, 3);
        box(29, 0, 7, 5); box(30, 8, 5, 5);
        s += cell(289, 28, 0);
        s += cell(40, 38, 4); s += cell(40, 39, 4); s += cell(40, 40, 4);
        s += object(1705, 44 * 30, 20);
        s += cell(35, 47, 0);
        box(50, 0, 9, 7); s += cell(8, 54, 7);
        box(60, 4, 3, 1); box(65, 3, 1, 4);
        s += cell(291, 49, 0, ",4,1");
        s += cell(1, 68, 3, ",57,7"); s += cell(1, 69, 3, ",57,7");
        s += object(901, 60 * 30, 330, ",51,7,28,0,29,30,10,1");
        s += object(13, 75 * 30, 165);
        box(80, 0, 20, 3); box(80, 9, 20, 3);
        for (int c : {84, 90, 95}) s += cell(8, c, 3);
        for (int c : {87, 93}) s += cell(8, c, 8, ",5,1");
        box(88, 5, 3, 2);
        s += object(12, 105 * 30, 165);
        box(110, 0, 12, 4); box(112, 4, 8, 3); box(114, 7, 4, 2);
        s += cell(1764, 98, 6);
        s += cell(211, 13, 0, ",21,5,24,5");
        s += object(899, 400, 400, ",7,20,8,20,9,60,10,0.5,35,1,23,990");
        return s;
    }

    /// Everything that is not generated, exactly as it would be saved.
    std::vector<std::string> snapshot(LevelEditorLayer* layer) {
        std::vector<std::string> out;
        for (auto o : CCArrayExt<GameObject*>(layer->m_objects)) if (!editor::isGenerated(o)) out.push_back(o->getSaveString(layer));
        std::sort(out.begin(), out.end());
        return out;
    }

    void compare(std::vector<std::string> const& a, std::vector<std::string> const& b) {
        std::vector<std::string> gone, added;
        std::set_difference(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(gone));
        std::set_difference(b.begin(), b.end(), a.begin(), a.end(), std::back_inserter(added));
        for (size_t i = 0; i < std::min<size_t>(gone.size(), 3); ++i) note("    was " + gone[i]);
        for (size_t i = 0; i < std::min<size_t>(added.size(), 3); ++i) note("    now " + added[i]);
    }

    class Test : public CCNode {
        Ref<GJGameLevel> m_level;
        std::vector<std::string> m_before;
        size_t m_count = 0, m_placed = 0, m_channels = 0;
        int m_style = 0, m_repeat = 0, m_step = 0;
        Ref<DecoratorPopup> m_popup;
        ccColor3B m_background {};

        ccColor3B background() { /* m_color is garbage in a new level */ return editorLayer()->m_levelSettings->m_effectManager->getColorAction(1000)->m_fromColor; }
        bool checkbox(char const* id, bool expected) {
            auto toggler = typeinfo_cast<Toggler*>(m_popup->getChildByIDRecursive(id));
            return toggler && toggler->isToggled() == expected;
        }

        LevelEditorLayer* editorLayer() { return LevelEditorLayer::get(); }
        void later(SEL_SCHEDULE fn, float delay) { CCScheduler::get()->scheduleSelector(fn, this, delay, 0, 0.f, false); }

        void view(float x, float y, float scale) {
            auto layer = editorLayer();
            layer->m_objectLayer->setScale(scale);
            layer->m_objectLayer->setPosition({-x * scale, -y * scale + 30});
        }

        size_t channelsInUse() {
            size_t n = 0;
            for (auto action : editorLayer()->m_levelSettings->m_effectManager->m_colorActionVector) n += action != nullptr;
            return n;
        }

    public:
        static Test* get() { static Test* t = [] { auto t = new Test; t->init(); return t; }(); return t; }

        void begin(float) {
            s_out.open(devOut() + "/results.txt");
            m_level = GameLevelManager::get()->createNewLevel();
            m_level->m_levelName = "YFAD <Test> & co";
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(m_level, false));
            later(schedule_selector(Test::emptyLevel), 1.5f);
        }

        void emptyLevel(float) {
            GenerationJob::start(editorLayer(), currentConfig(), nullptr, [this](JobResult const& r) {
                check(!r.ok() && editorLayer()->m_objects->count() == 0, "empty level is refused: " + r.error);
                later(schedule_selector(Test::fillLevel), 0.1f);
            });
        }

        void fillLevel(float) {
            auto layer = editorLayer();
            layer->createObjectsFromString(testLevel(), true, true);
            m_count = layer->m_objects->count();
            m_before = snapshot(layer);
            note(fmt::format("test level: {} objects", m_count));
            check(static_cast<GameObject*>(layer->m_objects->objectAtIndex(0))->getPositionY() == 105, "ground offset is 90");
            auto a = LevelAnalyzer::analyze(editor::readLevel(layer));
            note(fmt::format("analysis: blocks {} platforms {} slopes {} hazards {} interactive {} deco {} trigger {} dynamic {} structures {} sections {}",
                a.blockCount, a.platformCount, a.slopeCount, a.hazardCount, a.interactiveCount, a.decorationCount, a.triggerCount, a.dynamicCount, a.structures.size(), a.sections.size()));
            check(a.dynamicCount == 2 && a.hazardCount == 10 && a.slopeCount == 2 && a.interactiveCount == 4 && a.triggerCount == 2, "real objects are classified correctly");
            later(schedule_selector(Test::plainShot), 0.2f);
        }
        void plainShot(float) {
            editorLayer()->m_editorUI->setVisible(false);
            view(300, 0, 0.5f);
            later(schedule_selector(Test::nextStyle), 0.2f);
        }

        void nextStyle(float) {
            if (m_style == 0) {
                m_background = background();
                devScreenshot("plain");
                // The game numbers objects (property 155) whenever it builds the level string, with or
                // without this mod, so the comparison starts after that.
                (void)editorLayer()->getLevelString();
                m_before = snapshot(editorLayer());
                (void)BackupManager::create(editorLayer());
                check(snapshot(editorLayer()) == m_before, "reading and backing up changes nothing");
            }
            if (m_style >= kBuiltinStyles) return later(schedule_selector(Test::undo), 0.1f);
            auto config = GenerationConfig::forStyle(m_style);
            config.seed = 77;
            config.levelColors = true;
            GenerationJob::start(editorLayer(), config, nullptr, [this](JobResult const& r) {
                auto const& key = builtinStyles()[m_style].key;
                check(r.ok() && r.placed > 100 && r.rejected == 0, fmt::format("{}: placed {} replaced {} rejected {} {}", key, r.placed, r.replaced, r.rejected, r.error));
                check(editor::findGenerated(editorLayer()).size() == r.placed, "  all generated objects are recognised");
                check(editorLayer()->m_objects->count() == m_count + r.placed, "  object count adds up");
                check(snapshot(editorLayer()) == m_before, "  original objects are untouched");
                if (m_style == 0) {
                    compare(m_before, snapshot(editorLayer()));
                    auto manager = editorLayer()->m_levelSettings->m_effectManager;
                    size_t set = 0;
                    for (auto a : manager->m_colorActionVector) set += a != nullptr;
                    note(fmt::format("  colour vector {} set {} dict {} layer manager same {}", manager->m_colorActionVector.size(), set, manager->m_colorActionDict->count(), manager == editorLayer()->m_effectManager));
                }
                m_placed = r.placed;
                later(schedule_selector(Test::styleShot), 0.3f);
            });
        }
        void styleShot(float) {
            devScreenshot("style_" + builtinStyles()[m_style].key + "_a");
            view(620, 30, 0.85f);
            later(schedule_selector(Test::styleShot2), 0.1f);
        }
        void styleShot2(float) {
            devScreenshot("style_" + builtinStyles()[m_style].key + "_b");
            view(2250, 0, 0.6f);
            later(schedule_selector(Test::styleShot3), 0.1f);
        }
        void styleShot3(float) {
            devScreenshot("style_" + builtinStyles()[m_style].key + "_c");
            view(300, 0, 0.5f);
            ++m_style;
            nextStyle(0);
        }

        void undo(float) {
            auto layer = editorLayer();
            auto r = editor::undoGeneration(layer);
            check(r.isOk(), "undo button works");
            check(editor::findGenerated(layer).size() > 0, "undo brings the previous generation back");
            layer->redoLastAction();
            layer->redoLastAction();
            check(editor::findGenerated(layer).size() == m_placed && layer->m_objects->count() == m_count + m_placed, fmt::format("redo restores {} objects, have {}", m_placed, editor::findGenerated(layer).size()));
            auto removed = editor::removeGenerated(layer);
            check(removed.removed == m_placed && layer->m_objects->count() == m_count, "remove deletes generated objects only");
            check(background() == m_background, "remove restores the background colour");
            layer->undoLastAction();
            check(layer->m_objects->count() == m_count + m_placed, "remove can be undone");
            layer->redoLastAction();
            check(snapshot(layer) == m_before, "original objects are untouched after undo and redo");
            check(editor::undoGeneration(layer).isErr(), "nothing left to undo is reported");

            auto config = GenerationConfig::forStyle(styleIndex("hell"));
            GenerationJob::start(layer, config, nullptr, [this](JobResult const& r) {
                auto layer = editorLayer();
                auto mine = layer->createObject(1, {3000, 600}, false);
                check(mine && editor::undoGeneration(layer).isErr(), "undo refuses after a manual change");
                layer->undoLastAction();
                check(editor::undoGeneration(layer).isOk() && layer->m_objects->count() == m_count, "undo works again after undoing that change");
                later(schedule_selector(Test::repeat), 0.1f);
            });
        }

        void repeat(float) {
            if (m_repeat == 3) m_channels = channelsInUse();
            if (m_repeat == 12) {
                check(channelsInUse() == m_channels, fmt::format("repeating does not use up colour channels ({} -> {})", m_channels, channelsInUse()));
                return later(schedule_selector(Test::saveLevel), 0.1f);
            }
            auto config = GenerationConfig::forStyle(m_repeat % kBuiltinStyles);
            config.seed = m_repeat++;
            GenerationJob::start(editorLayer(), config, nullptr, [this](JobResult const& r) {
                if (!r.ok() || editorLayer()->m_objects->count() != m_count + r.placed) check(false, "repeated generation " + r.error);
                m_placed = r.placed;
                later(schedule_selector(Test::repeat), 0.f);
            });
        }

        void saveLevel(float) {
            check(snapshot(editorLayer()) == m_before, "original objects are untouched after 12 generations");
            auto pause = EditorPauseLayer::create(editorLayer());
            pause->saveLevel();
            check(m_level->m_levelString.size() > 100, fmt::format("level saved, {} bytes", m_level->m_levelString.size()));
            // Like the game does: leave the editor before another one is opened.
            CCDirector::get()->replaceScene(MenuLayer::scene(false));
            later(schedule_selector(Test::reopen), 1.f);
        }
        void reopen(float) {
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(m_level, false));
            later(schedule_selector(Test::reopened), 1.5f);
        }
        void leave(float) {
            CCDirector::get()->replaceScene(MenuLayer::scene(false));
            later(schedule_selector(Test::reopen), 0.6f);
        }
        void reopened(float) {
            auto layer = editorLayer();
            // YFAD_REOPEN=n: open and close the decorated level n extra times.
            static int again = std::getenv("YFAD_REOPEN") ? std::atoi(std::getenv("YFAD_REOPEN")) : 0;
            if (again-- > 0) {
                note(fmt::format("reopened, {} to go", again + 1));
                return later(schedule_selector(Test::leave), 0.1f);
            }
            check(layer->m_objects->count() == m_count + m_placed, fmt::format("reopened level has {} objects, expected {}", layer->m_objects->count(), m_count + m_placed));
            check(editor::findGenerated(layer).size() == m_placed, "generated objects are recognised after reopening");
            check(snapshot(layer).size() == m_before.size(), "original objects survived saving");
            size_t bad = 0;
            for (auto o : editor::findGenerated(layer)) bad += o->m_objectType != GameObjectType::Decoration || !o->m_isNoTouch;
            check(bad == 0, "every generated object is still non-solid decoration");
            layer->m_editorUI->setVisible(false);
            view(300, 0, 0.5f);
            later(schedule_selector(Test::reopenedShot), 0.3f);
        }
        void reopenedShot(float) {
            devScreenshot("reopened");
            auto layer = editorLayer();
            layer->m_editorUI->setVisible(true);
            editor::removeGenerated(layer);
            layer->m_editorUI->zoomGameLayer(false);
            currentConfig() = GenerationConfig::forStyle(styleIndex("glow"));
            currentConfig().seed = 77;
            later(schedule_selector(Test::button), 0.4f);
        }

        void button(float) {
            devScreenshot("editor_button");
            auto button = typeinfo_cast<CCMenuItemSpriteExtra*>(editorLayer()->m_editorUI->querySelector("yf.auto-decorator/auto-decorator-button"));
            check(button, "editor button exists");
            if (button) button->activate();
            later(schedule_selector(Test::popup), 0.8f);
        }
        void popup(float) {
            devScreenshot("popup");
            m_popup = typeinfo_cast<DecoratorPopup*>(CCDirector::get()->getRunningScene()->getChildByIDRecursive("yf.auto-decorator/decorator-popup"));
            check(m_popup, "editor button opens the menu");
            check(checkbox("symmetry", true) && checkbox("recolor", true), "checkboxes show the settings");
            press("next-theme");
            check(checkbox("symmetry", true) && checkbox("recolor", true), "checkboxes stay the same after picking a style");
            typeinfo_cast<Toggler*>(m_popup->getChildByIDRecursive("recolor"))->activate();
            check(!currentConfig().levelColors && checkbox("recolor", false), "clicking a checkbox changes the setting");
            typeinfo_cast<Toggler*>(m_popup->getChildByIDRecursive("recolor"))->activate();
            check(currentConfig().levelColors && checkbox("recolor", true), "clicking again changes it back");
            press("preview");
            later(schedule_selector(Test::preview), 0.5f);
        }
        void press(char const* id) {
            auto item = m_popup ? typeinfo_cast<CCMenuItem*>(m_popup->getChildByIDRecursive(id)) : nullptr;
            check(item, std::string("menu has ") + id);
            if (item) item->activate();
        }
        void preview(float) {
            auto layer = editorLayer();
            check(PreviewSystem::isActive() && layer->m_objects->count() == m_count, "preview adds nothing to the level");
            view(300, 0, 0.5f);
            later(schedule_selector(Test::previewShot), 0.2f);
        }
        void previewShot(float) {
            devScreenshot("preview");
            m_popup = DecoratorPopup::open(editorLayer());
            check(!PreviewSystem::isActive(), "opening the menu clears the preview");
            press("analyze");
            later(schedule_selector(Test::analyzeShot), 0.6f);
        }
        void analyzeShot(float) {
            devScreenshot("analyze");
            closeAlerts();
            press("generate");
            later(schedule_selector(Test::generatedShot), 1.5f);
        }
        void closeAlerts() {
            std::vector<CCNode*> alerts;
            for (auto child : CCArrayExt<CCNode*>(CCDirector::get()->getRunningScene()->getChildren())) {
                if (typeinfo_cast<FLAlertLayer*>(child) && child != m_popup.data()) alerts.push_back(child);
            }
            for (auto a : alerts) a->removeFromParent();
        }
        void generatedShot(float) {
            devScreenshot("generated_popup");
            check(editor::findGenerated(editorLayer()).size() > 100, "Generate button places objects");
            auto before = editor::findGenerated(editorLayer()).size();
            press("generate");
            m_placed = before;
            later(schedule_selector(Test::buttons), 1.5f);
        }
        void buttons(float) {
            check(currentConfig().seed != 77 && editor::findGenerated(editorLayer()).size() > 100, "a second Only Decoration uses a new seed");
            press("undo");
            check(editor::findGenerated(editorLayer()).size() == m_placed, "Undo button restores the previous generation");
            press("remove");
            closeAlerts();
            press("save-preset");
            later(schedule_selector(Test::presetShot), 0.5f);
        }
        void presetShot(float) {
            devScreenshot("save_preset");
            closeAlerts();
            auto config = GenerationConfig::forStyle(2);
            config.name = "Self Test";
            config.custom = true;
            config.density = 33;
            config.disabledObjects = {51, 3636};
            config.palette.roles[2] = {1, 2, 3};
            check(presets::save(config).isOk(), "preset saved");
            auto list = presets::list();
            auto it = std::find_if(list.begin(), list.end(), [](auto& p) { return p.name == "Self Test"; });
            check(it != list.end() && it->density == 33 && it->disabledObjects == config.disabledObjects && it->palette.roles[2] == RGB {1, 2, 3} && it->style == 2, "preset loads with the same values");
            check(list.size() >= 3, "example presets are installed");
            presets::remove("Self Test");
            m_popup->getChildByIDRecursive("custom");
            press("presets");
            later(schedule_selector(Test::presetListShot), 0.5f);
        }
        void presetListShot(float) {
            devScreenshot("preset_list");
            closeAlerts();
            press("objects");
            later(schedule_selector(Test::objectsShot), 0.5f);
        }
        void objectsShot(float) {
            devScreenshot("objects");
            closeAlerts();
            m_popup->removeFromParent();
            m_popup = nullptr;

            // Playtest with decoration, to see it through the game camera.
            GenerationJob::start(editorLayer(), [] { auto c = GenerationConfig::forStyle(styleIndex("neon")); c.levelColors = true; return c; }(), nullptr, [this](JobResult const&) {
                editorLayer()->m_editorUI->onPlaytest(nullptr);
                later(schedule_selector(Test::playing), 0.6f);
            });
        }
        void playing(float) {
            devScreenshot(fmt::format("play_{}", m_step));
            auto player = editorLayer()->m_player1;
            note(fmt::format("  playtest x {:.1f} y {:.1f} dead {}", player->getPositionX(), player->getPositionY(), player->m_isDead));
            // A selector cannot reschedule itself from its own callback, hence the detour.
            if (m_step == 0) check(editor::isPlaytesting(editorLayer()) && DecoratorPopup::open(editorLayer()) == nullptr, "menu stays closed during a playtest");
            if (m_step++ < 2) return later(schedule_selector(Test::playOn), 0.25f);
            editorLayer()->m_editorUI->onStopPlaytest(nullptr);
            later(schedule_selector(Test::large), 0.5f);
        }

        void playOn(float) { later(schedule_selector(Test::playing), 0.25f); }

        void large(float) {
            auto layer = editorLayer();
            editor::removeGenerated(layer);
            std::string s;
            int const columns = std::getenv("YFAD_BIG") ? std::atoi(std::getenv("YFAD_BIG")) : 3500;
            for (int c = 150; c < 150 + columns; ++c) {
                for (int r = 0; r < 2 + (c / 9) % 7; ++r) s += cell(1, c, r);
                if (c % 9 == 4) s += cell(8, c, 2 + (c / 9) % 7);
            }
            layer->createObjectsFromString(s, true, true);
            m_count = layer->m_objects->count();
            (void)layer->getLevelString();
            m_before = snapshot(layer);
            auto config = GenerationConfig::forStyle(styleIndex("tech"));
            config.density = config.detail = config.background = 100;
            auto t0 = std::chrono::steady_clock::now();
            GenerationJob::start(layer, config, nullptr, [this, t0](JobResult const& r) {
                auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                check(r.ok() && r.placed > 5000 && !r.dropped, fmt::format("large level: {} objects + {} placed in {:.2f} s, {} dropped", m_count, r.placed, seconds, r.dropped));
                auto layer = editorLayer();
                check(editorLayer()->m_objects->count() == m_count + r.placed, "all objects are in the level");
                auto t2 = std::chrono::steady_clock::now();
                std::string const saved = layer->getLevelString();
                size_t const inSave = std::count(saved.begin(), saved.end(), ';');
                note(fmt::format("  saving took {:.2f} s, {} MB, {} parts", std::chrono::duration<double>(std::chrono::steady_clock::now() - t2).count(), saved.size() / 1000000, inSave));
                check(inSave >= m_count + r.placed, "all objects are saved");
                check(snapshot(layer) == m_before, "large level is untouched");
                compare(m_before, snapshot(layer));
                auto t1 = std::chrono::steady_clock::now();
                check(editor::undoGeneration(layer).isOk() && layer->m_objects->count() == m_count, "large generation can be undone");
                note(fmt::format("  undo took {:.2f} s", std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count()));
                later(schedule_selector(Test::end), 0.2f);
            });
        }

        void end(float) {
            size_t backups = 0;
            std::filesystem::path any;
            for (auto const& e : std::filesystem::directory_iterator(BackupManager::folder())) if (e.path().filename().string().starts_with("YFAD__Test_")) { ++backups; any = e.path(); }
            check(backups == 10, fmt::format("{} backups kept", backups));
            note("backup: " + any.string());
            note(fmt::format("DONE, {} failed", s_failed));
            std::ofstream(devOut() + "/done.txt") << "ok";
            later(schedule_selector(Test::quit), 0.5f);
        }
        void quit(float) { TerminateProcess(GetCurrentProcess(), 0); }
    };
}

void devSelfTest() { CCScheduler::get()->scheduleSelector(schedule_selector(Test::begin), Test::get(), 2.f, 0, 0.f, false); }
