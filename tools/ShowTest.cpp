// YFAD_DEV=show : a recording of how the mod is used, for a video. Developer tool, not in release builds.
// YFAD_SHOW=normal  : Build Level, a difficulty, the built and decorated level, and the bot playing it.
// YFAD_SHOW=platformer : the Platformer menu, Rooms, a difficulty and the built level.
// The video goes to YFAD_OUT/show_<kind>.mp4.
#include "Bot.hpp"
#include "../src/BuildPopup.hpp"
#include "../src/PlatformerPopup.hpp"
#include "../src/EditorIntegration.hpp"
#include "../src/DecoratorPopup.hpp"
#include "PlatformerPlayer.hpp"
#include "../src/MusicSelector.hpp"
#include "../src/Macro.hpp"
#include "../src/DecoBlock.hpp"
#include <fstream>
#include <map>

using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devRecordStart(std::string const& file, int frames);
void devRecordStop();
void devScreenshot(std::string const& name);

namespace {
    class Show : public CCNode {
        std::vector<std::pair<float, std::function<void()>>> m_steps;
        size_t m_at = 0;
        Ref<GJGameLevel> m_level;
        float m_pan = 0;
        int m_waited = 0, m_polls = 0;
        bool m_hold = false;
        std::string m_kind;

        static std::string env(char const* name, char const* other) { auto v = std::getenv(name); return v ? v : other; }
        Popup* top() {
            Popup* found = nullptr;
            for (auto node : CCArrayExt<CCNode*>(scene()->getChildren())) if (auto popup = typeinfo_cast<Popup*>(node)) found = popup;
            return found;
        }
        template <class T> static void collect(CCNode* node, std::vector<T*>& out) {
            for (auto child : CCArrayExt<CCNode*>(node->getChildren())) {
                if (!child->isVisible()) continue;
                if (auto hit = typeinfo_cast<T*>(child)) out.push_back(hit);
                else collect(child, out);
            }
        }
        /// Presses switch number `n` of the popup on top
        void flip(size_t n) {
            std::vector<Toggler*> all;
            if (auto popup = top()) collect(popup, all);
            if (n < all.size()) all[n]->toggle(true);
            log::info("show: switch {} of {}", n, all.size());
        }
        void slide(size_t n, float value) {
            std::vector<SliderNode*> all;
            if (auto popup = top()) collect(popup, all);
            if (n >= all.size()) return log::warn("show: {} sliders", all.size());
            all[n]->setValue(value * 100);
            if (auto label = typeinfo_cast<CCLabelBMFont*>(all[n]->getUserObject("value"_spr))) label->setString(fmt::format("{:.0f}%", value * 100).c_str());
        }
        void write(char const* id, std::string const& text) {
            if (auto input = typeinfo_cast<TextInput*>(scene()->getChildByIDRecursive(id))) input->setString(text, true);
            else log::warn("show: no field {}", id);
        }
        CCScene* scene() { return CCDirector::get()->getRunningScene(); }
        void press(char const* id) {
            if (auto item = typeinfo_cast<CCMenuItem*>(scene()->getChildByIDRecursive(id))) item->activate();
            else if (auto toggler = typeinfo_cast<Toggler*>(scene()->getChildByIDRecursive(id))) toggler->toggle(true);
            else if (auto button = typeinfo_cast<Button*>(scene()->getChildByIDRecursive(id))) button->activate();
            else log::warn("show: no button {}", id);
        }
        void closeTop() {
            auto children = scene()->getChildren();
            for (int i = static_cast<int>(children->count()) - 1; i >= 0; --i) {
                auto node = static_cast<CCNode*>(children->objectAtIndex(i));
                if (auto popup = typeinfo_cast<Popup*>(node)) { popup->onClose(nullptr); return; }
                if (auto alert = typeinfo_cast<FLAlertLayer*>(node)) { alert->keyBackClicked(); return; }
            }
        }
        void next(float) {
            if (m_at >= m_steps.size()) return;
            auto [wait, step] = m_steps[m_at++];
            log::info("show: step {} of {}", m_at, m_steps.size());
            step();
            if (m_hold) { m_hold = false; return; }  // waitBuilt goes on by itself
            if (m_at < m_steps.size()) later(m_steps[m_at].first);
        }
        // A selector that is firing can not schedule itself again, so two take turns.
        bool m_odd = false;
        void later(float t) { m_odd = !m_odd; CCScheduler::get()->scheduleSelector(m_odd ? schedule_selector(Show::next) : schedule_selector(Show::again), this, t, 0, 0.f, false); }
        void again(float t) { next(t); }
        void then(float wait, std::function<void()> f) { m_steps.push_back({wait, std::move(f)}); }
        void finish() {
            devRecordStop();
            std::ofstream(devOut() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        /// Moves the view of the editor slowly over the level
        void pan(float dt) {
            auto editor = LevelEditorLayer::get();
            if (!editor || m_pan <= 0) return;
            auto layer = editor->m_objectLayer;
            layer->setPosition(layer->getPosition() + CCPoint {-m_pan * dt, 0});
        }
        void waitBuilt(float) {
            // Built, and then decorated: the job has run and nothing runs any more for a second
            bool const placed = m_kind == "platformer" ? editor::lastPlatformer().has_value() : editor::lastPlaced().has_value();
            bool const busy = GenerationJob::isBusy();
            m_sawBusy |= busy;
            ++m_polls;
            m_waited = !placed || busy || (!m_sawBusy && m_kind != "platformer" && m_polls < 60) ? 0 : m_waited + 1;
            if (m_polls % 8 == 0) log::info("show: waiting, placed {} busy {} seen {}", placed, busy, m_sawBusy);
            if (m_waited < 4) { m_waitOdd = !m_waitOdd; return CCScheduler::get()->scheduleSelector(m_waitOdd ? schedule_selector(Show::waitBuilt) : schedule_selector(Show::waitAgain), this, 0.25f, 0, 0.f, false); }
            later(0.1f);
        }
        bool m_sawBusy = false;
        bool m_waitOdd = false;
        void waitAgain(float t) { waitBuilt(t); }

        void play() {
            auto editor = LevelEditorLayer::get();
            if (m_kind == "platformer") {
                static std::shared_ptr<dev::Player> player;
                player = std::make_shared<dev::Player>();
                player->level = *editor::lastPlatformer();
                BotRun run;
                run.level = editor->getLevelString();
                run.input = [](BotStep const& s) { player->step(s); return player->down; };
                run.walk = [](BotStep const&, GJBaseGameLayer*) { return player->way; };
                botPlay({run}, [](size_t, BotResult const& r) { log::info("show: played to {} completed {}", r.x, r.completed); }, [this] { this->finish(); });
                return;
            }
            auto const& built = *editor::lastPlaced();
            struct Case { BuildResult level; Simulator sim; Simulator::State state; size_t next = 0; bool down = false; };
            static std::unique_ptr<Case> c;
            c = std::make_unique<Case>(Case {built, Simulator(built.objects)});
            c->state.y = halfOf(c->state.mode, false);
            BotRun run;
            run.level = editor->getLevelString();
            run.until = std::getenv("YFAD_SHOW_UNTIL") ? static_cast<float>(std::atof(std::getenv("YFAD_SHOW_UNTIL"))) : 4600.f;
            run.input = [](BotStep const& s) {
                while (c->next < c->level.solution.size() && c->level.solution[c->next].x <= s.x + 0.6f * static_cast<float>(Simulator::stepX(c->state.speed))) c->down = c->level.solution[c->next++].down;
                c->sim.step(c->state, c->down);
                return c->down;
            };
            botPlay({run}, [](size_t, BotResult const& r) { log::info("show: played to {} completed {} died {}", r.x, r.completed, r.died); }, [this] { this->finish(); });
        }

    public:
        static Show* get() { static auto s = [] { auto n = new Show; n->init(); return n; }(); return s; }

        void begin(float) {
            m_kind = std::getenv("YFAD_SHOW") ? std::getenv("YFAD_SHOW") : "normal";
            m_level = GameLevelManager::get()->createNewLevel();
            m_level->m_levelName = "My Level";
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(m_level, false));
            CCScheduler::get()->scheduleSelector(schedule_selector(Show::pan), this, 0, false);
            if (m_kind == "level") {
                // Pictures of a level from a file, to study its style
                then(1.f, [this] {
                    std::ifstream f(std::getenv("YFAD_LEVEL"), std::ios::binary);
                    BotRun run;
                    run.level = {std::istreambuf_iterator<char>(f), {}};
                    run.shots = true;
                    run.until = 1e9f;
                    run.input = [](BotStep const& s) { return s.y < 160; };
                    botPlay({run}, [](size_t, BotResult const& r) { log::info("show: seen to {}", r.x); }, [this] { this->finish(); });
                });
                later(1.f);
                return;
            }
            if (m_kind == "custom") {
                // Every screen with choices, each in a recording of its own
                auto from = [this](std::string name) { then(0.9f, [name] { devRecordStart(devOut() + "/custom_" + name, 30 * 60); }); };
                auto stop = [this](float wait) { then(wait, [] { devRecordStop(); }); };
                auto flips = [this](std::vector<size_t> list) { for (auto n : list) then(0.35f, [this, n] { flip(n); }); };
                then(5.f, [this] { DecoratorPopup::open(LevelEditorLayer::get()); });
                from("themes");
                then(0.8f, [this] { press("next-theme"); });
                for (int i = 0; i < 4; ++i) then(0.5f, [this] { press("next-theme"); });
                then(0.5f, [this] { press("search-themes"); });
                then(1.6f, [this] { press("style-13"); });
                stop(1.2f);
                from("sliders");
                for (int n = 0; n < 5; ++n) for (int k = 0; k <= 12; ++k) then(k ? 0.033f : 0.25f, [this, n, k] { slide(n, n % 2 ? 0.9f - k * 0.055f : 0.15f + k * 0.065f); });
                then(0.5f, [this] { press("symmetry"); });
                then(0.5f, [this] { press("no-hitbox"); });
                then(0.5f, [this] { press("spikes"); });
                stop(1.2f);
                then(0.2f, [this] { press("build-level"); });
                from("build");
                then(0.5f, [this] { write("length", "90"); });
                then(0.6f, [this] { flip(1); });
                for (size_t n : {4, 6, 2}) then(0.4f, [this, n] { flip(n); });
                stop(1.2f);
                for (std::string id : {"parts", "effects", "extras"}) {
                    then(0.2f, [this, id] { press(id.c_str()); });
                    from(id);
                    if (id == "parts") for (char const* part : {"part-36", "part-1022", "part-35", "mode-2", "all-off", "part-1333", "part-84", "part-10", "mode-4"}) then(0.45f, [this, part] { press(part); });
                    else if (id == "extras") { then(0.5f, [this] { press("boss-2"); }); then(0.6f, [this] { press("boss-1"); }); flips({1, 2, 3}); }
                    else flips({1, 3, 4, 6, 8, 9, 2});
                    stop(0.9f);
                    then(0.2f, [this] { closeTop(); });
                }
                then(0.3f, [this] { press("game-song"); });
                from("songs");
                stop(2.5f);
                then(0.2f, [this] { closeTop(); });
                then(0.3f, [this] { press("beat"); });
                from("beat");
                then(0.8f, [this] { press("mode-1"); });
                then(0.8f, [this] { press("mode-2"); });
                stop(1.2f);
                then(0.2f, [this] { closeTop(); });
                then(0.3f, [this] { press("platformer"); });
                from("platformer");
                for (char const* kind : {"obby", "only-up", "boss", "ship-boss", "tower", "rooms"}) then(0.55f, [this, kind] { press(fmt::format("kind-{}", kind).c_str()); });
                then(0.6f, [this] { write("rooms-count", "25"); });
                then(0.6f, [this] { press("moving"); });
                then(0.6f, [this] { press("music-from"); });
                then(0.6f, [this] { write("seed", "12345"); });
                stop(1.2f);
                for (int i = 0; i < 3; ++i) then(0.4f, [this] { closeTop(); });
                // Deco Blocks in one level, every group with a style of its own
                then(0.5f, [] {
                    auto editor = LevelEditorLayer::get();
                    currentConfig() = GenerationConfig::forStyle(8);
                    currentConfig().seed = 4;
                    int group = 0;
                    for (int style : {13, 7, 14, 9}) {
                        decoblock::nextStyle() = style;
                        for (int c = 0; c < 6; ++c) for (int r = 0; r < (group % 2 ? 3 : 2); ++r) if (auto o = editor->createObject(211, {105.f + group * 225 + c * 30, 105.f + (group % 2 ? 60 : 0) + r * 30}, false)) decoblock::mark(editor, o);
                        ++group;
                    }
                    decoblock::nextStyle() = -1;
                    editor->m_editorUI->deselectAll();
                    editor->m_editorUI->setVisible(false);
                    editor->m_objectLayer->setScale(0.58f);
                    editor->m_objectLayer->setPosition({10, 70});
                });
                from("deco");
                then(1.6f, [this] { GenerationJob::start(LevelEditorLayer::get(), currentConfig(), [](size_t, size_t) {}, [](JobResult const&) {}); });
                stop(3.5f);
                then(0.5f, [this] { this->finish(); });
                later(1.f);
                return;
            }
            if (m_kind == "deco") {
                // One bare level that gets one theme after the other; every part is a recording of its own
                auto view = [this](float pan) {
                    auto editor = LevelEditorLayer::get();
                    editor->m_editorUI->setVisible(false);
                    editor->m_objectLayer->setScale(0.62f);
                    editor->m_objectLayer->setPosition({-620, 12});
                    m_pan = pan;
                };
                auto film = [this, view](std::string name) {
                    then(0.4f, [this] { closeTop(); });
                    then(0.5f, [view] { view(0); });
                    then(0.5f, [view, name] { devRecordStart(devOut() + "/deco_" + name, 30 * 6); view(85); });
                    then(5.f, [this] { devRecordStop(); m_pan = 0; });
                };
                auto theme = [this](int style) {
                    then(0.4f, [this, style] {
                        LevelEditorLayer::get()->m_editorUI->setVisible(true);
                        currentConfig().style = style, currentConfig().custom = false, currentConfig().palette = builtinStyles()[style].palette;
                        DecoratorPopup::open(LevelEditorLayer::get());
                    });
                };
                auto generate = [this] { then(0.3f, [this] { press("generate"); m_hold = true; m_waited = 0; this->waitBuilt(0); }); };
                then(5.f, [] { buildOptions().decorate = false; });
                then(0.5f, [this] { DecoratorPopup::open(LevelEditorLayer::get()); });
                then(1.f, [this] { press("build-level"); });
                then(1.f, [this] { press("difficulty-4"); });
                then(0.3f, [this] { m_hold = true; this->waitBuilt(0); });
                then(0.4f, [this] { closeTop(); });
                film("bare");
                theme(8);
                then(0.6f, [this] { devRecordStart(devOut() + "/deco_menu", 30 * 20); });
                then(1.5f, [this] { press("generate"); m_hold = true; m_waited = 0; this->waitBuilt(0); });
                then(0.1f, [this] { devRecordStop(); });
                film("space");
                std::string const only = std::getenv("YFAD_STYLES") ? std::getenv("YFAD_STYLES") : "";  // ",fire,ice,"
                for (int style = only.empty() ? 20 : 0; style < kBuiltinStyles; ++style) if (only.empty() || only.find("," + builtinStyles()[style].key + ",") != std::string::npos) { theme(style); generate(); film(builtinStyles()[style].key); }
                theme(15);
                then(0.6f, [this] { devRecordStart(devOut() + "/deco_remove", 30 * 8); });
                then(1.f, [this] { press("remove"); });
                then(1.2f, [this] {
                    for (auto node : CCArrayExt<CCNode*>(scene()->getChildren())) {
                        auto alert = typeinfo_cast<FLAlertLayer*>(node);
                        if (alert && !typeinfo_cast<Popup*>(node)) { if (alert->m_button2) static_cast<CCMenuItem*>(alert->m_button2->getParent())->activate(); break; }
                    }
                });
                then(1.2f, [this] { devRecordStop(); });
                film("bare2");
                theme(4); generate(); film("neon");
                then(0.5f, [this] { devRecordStart(devOut() + "/deco_play", 30 * 20); this->play(); });
                then(40.f, [this] { this->finish(); });
                later(1.f);
                return;
            }
            if (m_kind == "colors") {
                // What the sky and the ground are coloured like after every step
                auto tell = [](std::string what) {
                    auto manager = LevelEditorLayer::get()->m_levelSettings->m_effectManager;
                    std::string line = what;
                    for (int id : {1000, 1001, 1009}) {
                        auto a = manager->getColorAction(id);
                        line += a ? fmt::format("  {}: {},{},{}", id, a->m_fromColor.r, a->m_fromColor.g, a->m_fromColor.b) : fmt::format("  {}: none", id);
                    }
                    std::ofstream(devOut() + "/colors.txt", std::ios::app) << line << std::endl;
                };
                auto generate = [this, tell](int style) {
                    then(0.5f, [this, style] {
                        closeTop();
                        currentConfig().style = style, currentConfig().custom = false, currentConfig().palette = builtinStyles()[style].palette;
                        DecoratorPopup::open(LevelEditorLayer::get());
                    });
                    then(0.4f, [this] { press("generate"); m_hold = true; m_waited = 0; this->waitBuilt(0); });
                    then(0.2f, [tell, style] { tell("after " + builtinStyles()[style].name); });
                };
                auto remove = [this, tell] {
                    then(0.4f, [this] { closeTop(); });
                    then(0.4f, [tell] { editor::removeGenerated(LevelEditorLayer::get()); tell("after remove"); });
                };
                then(3.f, [tell] { std::ofstream(devOut() + "/colors.txt") << ""; tell("new level"); buildOptions().decorate = false; });
                then(0.5f, [this] { DecoratorPopup::open(LevelEditorLayer::get()); });
                then(1.f, [this] { press("build-level"); });
                then(1.f, [this] { press("difficulty-4"); });
                then(0.3f, [this] { m_hold = true; this->waitBuilt(0); });
                then(0.2f, [tell] { tell("built"); });
                generate(8); remove();
                generate(8); generate(13); generate(6); remove();
                then(0.2f, [this] { this->finish(); });
                later(1.f);
                return;
            }
            if (m_kind == "playmacro") {
                // Build Level, Macro, Play Macro: the level opens and the mod plays it
                then(5.f, [] {});
                if (std::getenv("YFAD_LIKE")) then(0.1f, [] {  // the options of a player whose macro crashed
                    auto& o = buildOptions();
                    o.boss = 1, o.space = 0, o.smooth = true, o.firework = false, o.seconds = 40;
                    for (auto& off : o.off) off = {45, 286, 1329, 1330};
                });
                then(0.5f, [this] { currentConfig() = GenerationConfig::forStyle(std::getenv("YFAD_STYLE") ? styleIndex(std::getenv("YFAD_STYLE")) : 8); DecoratorPopup::open(LevelEditorLayer::get()); });
                then(1.f, [this] { press("build-level"); });
                then(1.f, [this] { press(std::getenv("YFAD_MACRO_HARD") ? std::getenv("YFAD_MACRO_HARD") : "difficulty-4"); });
                then(0.3f, [this] { m_hold = true; this->waitBuilt(0); });
                then(0.5f, [this] { press("build-level"); });
                then(1.f, [this] { if (std::getenv("YFAD_SHOW_FILM")) devRecordStart(devOut() + "/show_playmacro", 30 * 60); });
                if (std::getenv("YFAD_TUNE")) {
                    then(1.f, [this] { devScreenshot("tune_build"), press("tune"); });
                    for (int i = 0; i < 3; ++i) then(i ? 6.f : 1.f, [this] { press(std::getenv("YFAD_TUNE")); });
                    then(6.f, [this] { devScreenshot("tune_done"); });
                    then(0.3f, [this] { closeTop(); m_hold = true; this->waitBuilt(0); });
                    then(1.f, [this] { devScreenshot("tune_after"), press("build-level"); });
                    then(1.f, [] {});
                }
                then(1.f, [this] { press("macro"); });
                then(1.f, [this] { devScreenshot("macro_popup"); });
                then(0.5f, [this] { press(std::getenv("YFAD_SAVE") ? "save-macro" : "play-macro"); });
                for (int i = 0; i < 100; ++i) then(1.f, [this, i] {
                    auto play = PlayLayer::get();
                    std::ofstream f(devOut() + "/playmacro.txt", std::ios::app);
                    if (!play) {
                        auto sc = scene();
                        f << i << " no PlayLayer, scene " << (sc ? typeid(*sc).name() : "none") << " children " << (sc ? sc->getChildrenCount() : 0);
                        if (sc && sc->getChildrenCount()) f << " first " << typeid(*static_cast<CCNode*>(sc->getChildren()->objectAtIndex(0))).name();
                        f << "\n";
                        if (i == 2) devScreenshot("macro_noplay");
                        return;
                    }
                    f << i << " x " << play->m_player1->getPositionX() << " attempts " << play->m_attempts << " coins " << play->countCollectedUserCoins() << " end " << play->m_levelEndAnimationStarted << "\n";
                    if (i == 6 || i == 14 || i == 22) devScreenshot("macro_playing" + std::to_string(i));
                    if (std::getenv("YFAD_SHOW_FILM") && i == 32) { f.close(); this->finish(); }
                    static int ended = 0;
                    ended += play->m_levelEndAnimationStarted;
                    if (ended == 6) devScreenshot("macro_end");
                    if (ended > 7 || play->m_attempts > 12) { f.close(); this->finish(); }
                });
                then(0.5f, [this] { this->finish(); });
                later(1.f);
                return;
            }
            if (m_kind == "macro") {
                // Builds a level, saves its macro, and plays the level with nothing but the frames of the macro
                then(5.f, [] {});
                then(0.5f, [this] { DecoratorPopup::open(LevelEditorLayer::get()); });
                then(1.f, [this] { press("build-level"); });
                then(1.f, [this] { press(std::getenv("YFAD_MACRO_HARD") ? std::getenv("YFAD_MACRO_HARD") : "difficulty-7"); });
                then(0.3f, [this] { m_hold = true; this->waitBuilt(0); });
                then(0.5f, [this] {
                    uint32_t length = 0;
                    auto clicks = macro::pressesOf(*editor::lastPlaced(), *editor::lastConfig(), length);
                    auto saved = macro::save(clicks, length, "Macro Test", 0);
                    std::ofstream(devOut() + "/macro_saved.txt") << (saved.isOk() ? saved.unwrap().string() : saved.unwrapErr()) << "\n";
                });
                then(1.f, [this] {
                    uint32_t frames = 0;
                    static int coins = 0;
                    static auto presses = macro::pressesOf(*editor::lastPlaced(), *editor::lastConfig(), frames, std::getenv("YFAD_MACRO_COINS") ? &coins : nullptr);
                    std::ofstream(devOut() + "/macro_coins.txt") << coins << " of " << editor::lastPlaced()->detours.size() << " coins\n";
                    std::ofstream(devOut() + "/macro_presses.txt") << presses.size() << " presses, " << frames << " frames\n";
                    static size_t at = 0;
                    static bool down = false;
                    BotRun run;
                    run.level = LevelEditorLayer::get()->getLevelString();
                    // The .gdr2 file itself, read back like a bot does: frames are the counter of the game / 2
                    static std::vector<std::pair<uint32_t, bool>> two;
                    {
                        auto data = macro::gdr2(presses, "Macro Test", frames, coins);
                        size_t i = 3;
                        auto varint = [&] { uint64_t v = 0; int sh = 0; while (true) { uint8_t c = data[i++]; v |= uint64_t(c & 0x7f) << sh; sh += 7; if (!(c & 0x80)) return v; } };
                        auto str = [&] { auto n = varint(); i += n; };
                        varint(); str(); str(); str(); i += 4; varint(); i += 8; varint(); varint(); i += 2; str(); varint(); varint(); str(); i += varint();
                        auto deaths = varint(); for (uint64_t d = 0; d < deaths; ++d) varint();
                        auto n = varint(); varint();
                        uint32_t f = 0;
                        for (uint64_t k = 0; k < n; ++k) { auto v = varint(); f += static_cast<uint32_t>(v >> 1); two.push_back({f, (v & 1) != 0}); }
                        std::ofstream(devOut() + "/macro_gdr2.txt") << n << " inputs, " << data.size() << " bytes, first " << (two.empty() ? 0 : two[0].first) << "\n";
                    }
                    run.input = [](BotStep const& s) {
                        while (at < two.size() && two[at].first <= s.frame / 2) down = two[at++].second;
                        return down;
                    };
                    // First the bot that follows the simulator, which is known to finish: on which frames does it click?
                    struct Case { BuildResult level; Simulator sim; Simulator::State state; size_t next = 0; bool down = false; };
                    static std::unique_ptr<Case> c;
                    auto const& cfg = *editor::lastConfig();
                    c = std::make_unique<Case>(Case {*editor::lastPlaced(), Simulator(editor::lastPlaced()->objects)});
                    c->state.mode = cfg.startMode, c->state.speed = cfg.startSpeed, c->state.mini = cfg.startMini, c->state.y = halfOf(c->state.mode, c->state.mini);
                    BotRun sim;
                    sim.level = run.level;
                    sim.input = [](BotStep const& s) {
                        while (c->next < c->level.solution.size() && c->level.solution[c->next].x <= s.x + 0.6f * static_cast<float>(Simulator::stepX(c->state.speed))) c->down = c->level.solution[c->next++].down;
                        c->sim.step(c->state, c->down);
                        return c->down;
                    };
                    botPlay({sim, run}, [](size_t i, BotResult const& r) {
                        std::ofstream f(devOut() + "/macro_play.txt", std::ios::app);
                        f << (i ? "macro: " : "simulator: ");
                        f << (r.completed ? "COMPLETED" : "DIED") << " at x " << r.x << " killer " << r.killer << " steps " << r.steps.size() << " coins " << r.coins << std::endl;
                    }, [this] { this->finish(); });
                });
                later(1.f);
                return;
            }
            if (m_kind == "ngbuild") {
                // Build Level six times with songs of Newgrounds: which song does every level get?
                auto& o = buildOptions();
                o.music = true, o.newgrounds = true, o.songID = 0, o.track = -1, o.decorate = false;
                static std::ofstream f;
                f.open(devOut() + "/ngbuild.txt");
                then(5.f, [] {});  // the editor opens first
                for (int i = 0; i < 6; ++i) {
                    then(0.5f, [this] {
                        editor::removeBuilt(LevelEditorLayer::get());
                        editor::lastPlaced().reset();
                        DecoratorPopup::open(LevelEditorLayer::get());
                    });
                    then(1.f, [this] { press("build-level"); });
                    then(1.f, [this, i] { press(fmt::format("difficulty-{}", i % 2 ? 7 : 2).c_str()); });
                    then(0.3f, [this] { m_hold = true; this->waitBuilt(0); });
                    then(0.5f, [this] { f << "song " << LevelEditorLayer::get()->m_level->m_songID << " track " << LevelEditorLayer::get()->m_level->m_audioTrack << std::endl; closeTop(); });
                    then(0.4f, [this] { closeTop(); });
                }
                then(0.5f, [this] { f.close(); this->finish(); });
                later(1.f);
                return;
            }
            if (m_kind == "ngcheck") {
                // Can every song of Newgrounds that the mod picks be downloaded?
                for (int id : music::newgroundsTracks()) {
                    auto manager = MusicDownloadManager::sharedState();
                    if (manager->getSongInfoObject(id)) manager->downloadSong(id);
                    else manager->getSongInfo(id, true);
                }
                then(4.f, [] {
                    for (int id : music::newgroundsTracks()) {
                        auto manager = MusicDownloadManager::sharedState();
                        if (manager->getSongInfoObject(id) && !manager->isSongDownloaded(id)) manager->downloadSong(id);
                    }
                });
                then(40.f, [this] {
                    std::ofstream f(devOut() + "/ngcheck.txt");
                    for (int id : music::newgroundsTracks()) {
                        auto manager = MusicDownloadManager::sharedState();
                        f << id << " info " << (manager->getSongInfoObject(id) != nullptr) << " downloaded " << manager->isSongDownloaded(id) << " " << music::titleOf(id) << "\n";
                    }
                    f.close();
                    this->finish();
                });
                later(1.f);
                return;
            }
            then(1.5f, [this] { if (!std::getenv("YFAD_STILLS")) devRecordStart(devOut() + "/show_" + m_kind + env("YFAD_KIND", ""), 30 * 120); });
            bool const plat = m_kind == "platformer";
            then(0.8f, [this, plat] {
                currentConfig().style = plat ? 9 : 8, currentConfig().custom = false;  // Nature, Space
                DecoratorPopup::open(LevelEditorLayer::get());
            });
            then(2.0f, [this] { press("build-level"); });
            if (plat) {
                then(1.6f, [this] { press("platformer"); });
                then(1.6f, [this] { press(("kind-" + env("YFAD_KIND", "rooms")).c_str()); });
                then(1.4f, [this] { press(("difficulty-" + env("YFAD_LEVEL_NO", "2")).c_str()); });
            } else {
                then(2.0f, [this] { press("difficulty-4"); });
            }
            then(0.3f, [this] { m_hold = true; this->waitBuilt(0); });
            if (std::getenv("YFAD_STILLS")) {
                then(2.0f, [this] { closeTop(); });
                then(0.4f, [this] { closeTop(); });
                for (int i = 0; i < 24; ++i) then(i ? 0.3f : 1.0f, [this, i] {
                    auto editor = LevelEditorLayer::get();
                    editor->m_editorUI->setVisible(false);
                    auto layer = editor->m_objectLayer;
                    layer->setScale(1.f);
                    layer->setPosition({-600.f * i, -30});
                    devScreenshot(fmt::format("still_{:02d}", i));
                });
                then(0.5f, [this] { this->finish(); });
            }
            if (std::getenv("YFAD_LEFTOVER")) then(1.0f, [this] {
                // What is still there after Remove Level, in an empty level
                auto layer = LevelEditorLayer::get();
                auto removed = editor::removeBuilt(layer);
                std::map<int, int> left;
                for (auto o : CCArrayExt<GameObject*>(layer->m_objects)) ++left[o->m_objectID];
                std::ofstream f(devOut() + "/leftover.txt");
                f << "removed " << (removed.isOk() ? removed.unwrap() : 0) << ", left " << layer->m_objects->count() << "\n";
                for (auto [id, n] : left) f << id << " " << n << "\n";
                f.close();
                this->finish();
            });
            then(2.0f, [this] { closeTop(); });
            then(0.4f, [this] { closeTop(); });
            then(0.6f, [this, plat] {
                auto editor = LevelEditorLayer::get();
                editor->m_editorUI->setVisible(false);
                auto layer = editor->m_objectLayer;
                layer->setScale(plat ? 0.42f : 0.45f);
                layer->setPosition({30, plat ? -10.f : 10.f});
                m_pan = plat ? 160 : 220;
            });
            then(5.5f, [this] { m_pan = 0; this->play(); });
            if (plat) then(22.f, [this] { this->finish(); });
            later(m_steps[0].first + 1.f);
        }
    };
}

void devShow() { CCScheduler::get()->scheduleSelector(schedule_selector(Show::begin), Show::get(), 2.f, 0, 0.f, false); }
