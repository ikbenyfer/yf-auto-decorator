// YFAD_DEV=deco : tries the Deco Block, Only Background, blocks without hitbox, the layer and song ids in the
// real editor. Needs YFAD_RANK=beta. Results go to YFAD_OUT/deco.txt, screenshots to YFAD_OUT/deco_*.ppm
#include "../src/BuildPopup.hpp"
#include "../src/PartsPopup.hpp"
#include "../src/ExtrasPopup.hpp"
#include "../src/Online.hpp"
#include "../src/MusicSelector.hpp"
#include "../src/DecoBlock.hpp"
#include "../src/DecoratorPopup.hpp"
#include "../src/EditorIntegration.hpp"
#include "../src/Effects.hpp"
#include <fstream>

using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devScreenshot(std::string const& name);

namespace {
    class DecoTest : public CCNode {
        std::ofstream m_out;
        int m_failed = 0;
        size_t m_step = 0;
        bool m_odd = false;
        float m_waited = 0;
        std::vector<std::function<void()>> m_steps;
        Ref<GJGameLevel> m_level;
        Ref<DecoratorPopup> m_popup;
        Ref<BuildPopup> m_build;
        Ref<PartsPopup> m_parts;
        std::string m_decoString, m_song;
        unsigned int m_count = 0;
        bool m_built = false;

        void check(bool ok, std::string const& text) { m_out << (ok ? "ok    " : "FAIL  ") << text << std::endl; if (!ok) ++m_failed; }
        void later(float t) { m_odd = !m_odd; CCScheduler::get()->scheduleSelector(m_odd ? schedule_selector(DecoTest::next) : schedule_selector(DecoTest::again), this, t, 0, 0.f, false); }
        void again(float t) { next(t); }
        void next(float) {
            if (m_step < m_steps.size()) return m_steps[m_step++]();
            m_out << "DONE, " << m_failed << " failed" << std::endl;
            std::ofstream(devOut() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        LevelEditorLayer* layer() { return LevelEditorLayer::get(); }
        CCNode* find(char const* id) { return CCDirector::get()->getRunningScene()->getChildByIDRecursive(id); }
        void press(CCNode* in, char const* id) {
            auto item = in ? typeinfo_cast<CCMenuItem*>(in->getChildByIDRecursive(id)) : nullptr;
            check(item, std::string("button ") + id);
            if (item) item->activate();
        }
        void view(float x, float y, float scale) {
            layer()->m_objectLayer->setScale(scale);
            layer()->m_objectLayer->setPosition({-x * scale, -y * scale + 30});
        }
        void shot(std::string const& name) {
            layer()->m_editorUI->setVisible(false);
            devScreenshot(name);
        }
        /// Waits until the popup is done.
        void whenIdle(std::function<void()> then) {
            m_steps.insert(m_steps.begin() + m_step, [this, then] {
                if (GenerationJob::isBusy()) return whenIdle(then);
                then();
                later(0.3f);
            });
            later(0.2f);
        }
        /// Generated objects in front of the background within an area, in cells
        size_t front(float c0, float r0, float c1, float r1) {
            size_t n = 0;
            for (auto o : editor::findGenerated(layer())) {
                auto p = o->getPosition();
                float c = p.x / 30, r = (p.y - editor::kGroundY) / 30;
                n += static_cast<int>(o->m_zLayer) >= ZT1 && c >= c0 && c <= c1 && r >= r0 && r <= r1;
            }
            return n;
        }

    public:
        static DecoTest* get() { static auto t = [] { auto n = new DecoTest; n->init(); return n; }(); return t; }

        void begin(float) {
            m_out.open(devOut() + "/deco.txt");
            // YFAD_ROWS="12,3": the size of the build menu in the settings of the game
            if (auto v = std::getenv("YFAD_ROWS")) {
                int columns = 6, rows = 2;
                std::sscanf(v, "%d,%d", &columns, &rows);
                GameManager::sharedState()->setIntGameVariable("0049", columns);
                GameManager::sharedState()->setIntGameVariable("0050", rows);
            }
            m_level = GameLevelManager::get()->createNewLevel();
            m_level->m_levelName = "YFAD Deco";
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(m_level, false));
            m_steps = {
                [this] {  // place one with the button, the way a player does
                    devScreenshot("deco_menu");
                    auto ui = layer()->m_editorUI;
                    auto button = ui->getChildByIDRecursive("yf.auto-decorator/deco-211");
                    check(button, "the Deco Block is in the build menu");
                    if (!button) return later(0.1f);
                    static_cast<CCMenuItem*>(button)->activate();
                    check(ui->m_selectedObjectIndex == 211, "it can be chosen");
                    auto object = ui->onCreateObject(ui->m_selectedObjectIndex);
                    check(object && decoblock::is(object), "it is placed as a Deco Block");
                    if (object) m_decoString = object->getSaveString(layer());
                    m_out << m_decoString << std::endl;
                    check(m_decoString.find(",135,1") != std::string::npos, "hidden while playing");
                    later(0.4f);
                },
                [this] {
                    devScreenshot("deco_placed");
                    auto ui = layer()->m_editorUI;
                    // The plain square must stay plain
                    auto plain = ui->getCreateBtn(211, 4);
                    ui->deselectAll();
                    ui->onCreateButton(plain);
                    // The game does not put the same object in the same place twice.
                    layer()->removeObject(static_cast<GameObject*>(layer()->m_objects->objectAtIndex(0)), true);
                    auto object = ui->onCreateObject(211);
                    m_out << "plain: " << (object ? std::string(object->getSaveString(layer())) : "nothing") << " selected " << ui->m_selectedObjectIndex << std::endl;
                    check(object && !decoblock::is(object), "the plain square is not a Deco Block");
                    ui->deselectAll();
                    while (layer()->m_objects->count()) layer()->removeObject(static_cast<GameObject*>(layer()->m_objects->objectAtIndex(0)), true);

                    std::string s;
                    auto cell = [&](int id, int c, int r, std::string extra = "") { s += fmt::format("1,{},2,{},3,{}{};", id, c * 30 + 15, r * 30 + 15, extra); };
                    for (int c = 5; c < 11; ++c) for (int r = 0; r < 3; ++r) cell(1, c, r);       // real blocks
                    for (int c = 14; c < 19; ++c) for (int r = 2; r < 5; ++r) cell(211, c, r);    // squares without hitbox
                    for (int c = 22; c < 27; ++c) for (int r = 0; r < 3; ++r) cell(1, c, r, ",121,1");  // blocks with the hitbox off
                    for (int c = 30; c < 35; ++c) for (int r = 1; r < 4; ++r) cell(211, c, r, ",57,9957.9958,135,1,121,1");  // Deco Blocks
                    for (int c = 38; c < 44; ++c) for (int r = 0; r < 3; ++r) cell(1, c, r);
                    for (int r = 0; r < 3; ++r) cell(211, 40, r, ",57,9957.9958,135,1,121,1");    // on top of real blocks
                    std::string mark = ",57,9957.9958,135,1,121,1";
                    cell(693, 47, 0, mark); cell(211, 48, 0, mark); cell(693, 48, 1, mark); cell(211, 49, 0, mark); cell(211, 49, 1, mark);
                    cell(693, 50, 1, mark + ",4,1"); cell(40, 50, 3, mark); cell(40, 51, 3, mark);
                    s += "1,694,2,1560,3,15,4,1" + mark + ";";
                    cell(191, 54, 0, mark); cell(191, 55, 0, mark); s += "1,198,2,1695,3,6.75" + mark + ";";
                    cell(8, 58, 0); cell(8, 59, 0, ",6,180"); cell(8, 60, 1, ",6,90"); s += "1,39,2,1845,3,6.75;1,103,2,1875,3,9.5;"; cell(8, 63, 0, ",6,30"); cell(8, 64, 0, ",5,1");
                    layer()->createObjectsFromString(s, true, true);
                    check(decoblock::count(layer()) == 30, fmt::format("{} Deco Blocks are recognised after loading", decoblock::count(layer())));
                    view(130, 0, 0.4f);
                    later(0.8f);
                },
                [this] {
                    shot("deco_before");
                    currentConfig() = GenerationConfig::forStyle(5);
                    // The slopes get Neon through the menu
                    auto some = CCArray::create();
                    for (auto o : CCArrayExt<GameObject*>(layer()->m_objects)) if (decoblock::is(o) && o->getPositionX() > 1400) some->addObject(o);
                    layer()->m_editorUI->selectObjects(some, true);
                    m_popup = DecoratorPopup::open(layer());
                    later(0.5f);
                },
                [this] {
                    layer()->m_editorUI->setVisible(true);
                    devScreenshot("deco_popup");
                    press(m_popup, "next-theme");
                    check(currentConfig().style == 6, "the arrow goes to the next theme");
                    press(m_popup, "search-themes");
                    later(0.5f);
                },
                [this] {
                    devScreenshot("deco_themes");
                    auto popup = find("yf.auto-decorator/theme-popup");
                    auto input = popup ? typeinfo_cast<TextInput*>(popup->getChildByIDRecursive("search")) : nullptr;
                    check(input, "there is a field to search");
                    if (input) input->setString("WATER", true);
                    later(0.3f);
                },
                [this] {
                    devScreenshot("deco_search");
                    auto popup = find("yf.auto-decorator/theme-popup");
                    check(popup && popup->getChildByIDRecursive("themes")->getChildrenCount() == 1, "searching water finds one theme");
                    press(popup, "style-12");
                    check(currentConfig().style == 12 && currentConfig().name == "Aqua", "and that is Aqua");
                    later(0.4f);
                },
                [this] {
                    devScreenshot("deco_aqua");
                    currentConfig() = GenerationConfig::forStyle(5);
                    press(m_popup, "deco-style");
                    later(0.5f);
                },
                [this] {
                    devScreenshot("deco_style");
                    press(find("yf.auto-decorator/theme-popup"), "style-4");
                    int styled = 0;
                    for (auto o : CCArrayExt<GameObject*>(layer()->m_objects)) styled += decoblock::is(o) && decoblock::styleOf(o) == 4 && std::string(o->getSaveString(layer())).find("9944") != std::string::npos;
                    check(styled == 12, fmt::format("{} Deco Blocks have a style of their own", styled));
                    layer()->m_editorUI->deselectAll();
                    press(m_popup, "only-background");
                    whenIdle([this] {
                        auto all = editor::findGenerated(layer()).size();
                        check(all > 100, fmt::format("only background: {} objects", all));
                        check(front(29, 0, 36, 5) > 5, "Deco Blocks are decorated");
                        check(front(47, 0, 53, 2) > 5 && front(50, 3, 52, 4) > 2, fmt::format("Deco Slopes and Half Blocks are decorated ({}, {})", front(47, 0, 53, 2), front(50, 3, 52, 4)));
                        check(front(54, 0, 57, 1) > 5 && !front(58, 0, 65, 2), fmt::format("Deco Spikes are decorated, other spikes are not ({}, {})", front(54, 0, 57, 1), front(58, 0, 65, 2)));
                        check(front(40, 0, 41, 3) > 0, "a Deco Block on a real block decorates it");
                        check(!front(4, 0, 11.5f, 5) && !front(13, 0, 28, 6), fmt::format("other blocks are left alone ({}, {})", front(4, 0, 11.5f, 5), front(13, 0, 28, 6)));
                        m_popup->setVisible(false);
                    });
                },
                [this] {
                    shot("deco_background");
                    currentConfig().noHitbox = false;
                    currentConfig().editorLayer = currentConfig().backgroundLayer = 0;
                    press(m_popup, "generate");
                    whenIdle([this] {
                        check(front(58, 0, 65, 2) > 20, "generate decorates spikes");
                        check(front(5, 0, 11, 3) > 5, "generate decorates real blocks again");
                        check(!front(15, 2, 18, 4.5f), "squares without hitbox are left alone without the option");
                        currentConfig().noHitbox = true;
                        currentConfig().editorLayer = 7;
                        currentConfig().backgroundLayer = 9;
                        layer()->m_currentLayer = 3;  // the layer that is open makes no difference
                        currentConfig().detail = 100;
                        press(m_popup, "generate");
                    });
                },
                [this] {
                    whenIdle([this] {
                        check(front(14, 2, 19, 5) > 5, "squares without hitbox are decorated with the option");
                        check(front(22, 0, 27, 3) > 5, "blocks with the hitbox off are decorated with the option");
                        auto objects = editor::findGenerated(layer());
                        check(!objects.empty() && std::all_of(objects.begin(), objects.end(), [](auto o) { return o->m_editorLayer == 7 || o->m_editorLayer == 9; }) && std::any_of(objects.begin(), objects.end(), [](auto o) { return o->m_editorLayer == 7; }) && std::any_of(objects.begin(), objects.end(), [](auto o) { return o->m_editorLayer == 9; }), "decoration is on layer 7, the background on layer 9");
                        check(decoblock::count(layer()) == 30, "the Deco Blocks are still there");
                        layer()->m_currentLayer = -1;
                        currentConfig().detail = 60;
                    });
                },
                [this] {
                    view(1600, 0, 1.f);
                    layer()->m_editorUI->setVisible(false);
                    later(0.4f);
                },
                [this] {
                    shot("deco_spikes");
                    view(130, 0, 0.4f);
                    layer()->m_editorUI->setVisible(true);
                    layer()->m_editorUI->onPlaytest(nullptr);
                    later(0.6f);
                },
                [this] {
                    devScreenshot("deco_play");
                    layer()->m_editorUI->onStopPlaytest(nullptr);
                    // An empty level for the songs
                    currentConfig().editorLayer = currentConfig().backgroundLayer = 0;
                    m_popup->removeFromParent();
                    m_popup = nullptr;
                    editor::removeGenerated(layer());
                    while (layer()->m_objects->count()) layer()->removeObject(static_cast<GameObject*>(layer()->m_objects->objectAtIndex(0)), true);
                    buildOptions().songID = 999999999;
                    // The level starts as a ship at double speed, and the cube is off.
                    layer()->m_levelSettings->m_startMode = 1;
                    layer()->m_levelSettings->m_startSpeed = Speed::Fast;
                    buildOptions().modes.fill(true);
                    buildOptions().modes[0] = false;
                    buildOptions().seconds = 30;
                    m_build = BuildPopup::open(layer(), [this](bool, std::string const& song) { m_built = true; m_song = song; });
                    later(0.4f);
                },
                [this] { m_build->build(Difficulty::Hard); later(8.f); },
                [this] {
                    devScreenshot("deco_wrong_song");
                    check(!m_built && layer()->m_objects->count() == 0, "a song that does not exist builds nothing");
                    buildOptions().songID = 467339;
                    m_build->build(Difficulty::Hard);
                    later(0.6f);
                },
                [this] { devScreenshot("deco_song"); waitForBuild(); },
                [this] {
                    check(m_built && m_level->m_songID == 467339 && editor::findBuilt(layer()).size() > 50, "a level is built on a song id: " + m_song);
                    auto built = editor::findBuilt(layer());
                    check(std::none_of(built.begin(), built.end(), [](auto o) { return o->m_objectID == 12; }), "no cube portals without the cube");
                    check(layer()->m_levelSettings->m_startMode == 1 && layer()->m_levelSettings->m_startSpeed == Speed::Fast, "the start stays as it was");
                    view(900, 0, 0.35f);
                    check(m_song.find("BPM") != std::string::npos, "its beat was found");
                    later(0.6f);
                },
                [this] { devScreenshot("deco_built"); layer()->m_editorUI->onPlaytest(nullptr); later(0.5f); },
                [this] { check(layer()->m_player1->m_isShip, "it starts as a ship"); devScreenshot("deco_start"); layer()->m_editorUI->onStopPlaytest(nullptr); later(0.2f); },
                // The game makes a second portal for a teleport portal.
                [this] {
                    BuildConfig config;
                    config.everything = true;
                    config.modes = {true};
                    for (config.seed = 1; config.seed < 60; ++config.seed) {
                        auto level = LevelBuilder::build(config);
                        if (std::any_of(level.objects.begin(), level.objects.end(), [](auto const& o) { return o.id == part::Teleport; })) break;
                    }
                    check(editor::buildLevel(layer(), config).isOk(), fmt::format("a level with a teleport portal, seed {}", config.seed));
                    auto built = editor::findBuilt(layer());
                    m_out << "portals 747: " << std::count_if(built.begin(), built.end(), [](auto o) { return o->m_objectID == 747; }) << " 749: " << std::count_if(built.begin(), built.end(), [](auto o) { return o->m_objectID == 749; }) << std::endl;
                    later(0.3f);
                },
                [this] { m_count = layer()->m_objects->count(); check(editor::removeBuilt(layer()).isOk(), "it is removed"); later(0.2f); },
                [this] { check(layer()->m_objects->count() == 0, fmt::format("nothing is left: {}", layer()->m_objects->count())); layer()->undoLastAction(); later(0.2f); },
                [this] { check(layer()->m_objects->count() == m_count, fmt::format("undo brings back {} of {}", layer()->m_objects->count(), m_count)); editor::removeBuilt(layer()); later(0.2f); },
                // A song of the main levels
                [this] {
                    m_built = false;
                    buildOptions().songID = 0;
                    buildOptions().seconds = 30;
                    m_build = BuildPopup::open(layer(), [this](bool, std::string const& song) { m_built = true; m_song = song; });
                    static_cast<CCMenuItem*>(m_build->getChildByIDRecursive("game-song"))->activate();
                    later(1.f);
                },
                [this] {
                    devScreenshot("deco_songs");
                    for (int i = 0; i < music::kMainSongs; ++i) m_out << i << " " << music::trackTitle(i) << " " << music::lengthOfTrack(i) << std::endl;
                    static_cast<CCMenuItem*>(CCScene::get()->getChildByIDRecursive("track-4"))->activate();
                    check(buildOptions().track == 4, "a main song is chosen");
                    later(0.6f);
                },
                [this] { devScreenshot("deco_song_chosen"); m_build->build(Difficulty::Hard); later(0.3f); },
                [this] { waitForBuild(); },
                [this] {
                    check(m_built && m_level->m_songID == 0 && m_level->m_audioTrack == 4, "the level has that song: " + m_song);
                    check(m_song.find("BPM") != std::string::npos, "and follows its beat");
                    buildOptions().track = -1;
                    editor::removeBuilt(layer());
                    later(0.2f);
                },
                // A NONG of Jukebox on Back On Track: choosing that song is enough. Expects the mod Jukebox and a manifest.
                [this] {
                    if (!std::getenv("YFAD_NONG")) return later(0.1f);
                    m_level->m_songID = 0, m_level->m_audioTrack = 1;
                    auto own = music::beatOfGame(1), used = music::beatOf(m_level, 0);
                    m_out << "jukebox: " << own.bpm() << " bpm without, " << used.bpm() << " bpm with a NONG, " << music::lengthOfTrack(1) << " s" << std::endl;
                    check(music::isReplaced(1) && !music::isReplaced(2), "only the song with a NONG is marked");
                    check(std::abs(own.bpm() - used.bpm()) > 1, "the level follows the NONG");
                    check(std::abs(music::lengthOf(m_level) - music::lengthOfTrack(1)) < 0.01f, "the list shows the length of the NONG");
                    buildOptions().songID = 0, buildOptions().track = 1;
                    m_built = false, m_waited = 0;
                    m_build = BuildPopup::open(layer(), [this](bool, std::string const& song) { m_built = true; m_song = song; });
                    later(0.1f);
                },
                [this] { if (!std::getenv("YFAD_NONG")) return later(0.1f); press(m_build, "game-song"); later(1.2f); },
                [this] {
                    if (!std::getenv("YFAD_NONG")) return later(0.1f);
                    devScreenshot("deco_nong");
                    press(CCDirector::get()->getRunningScene(), "track-1");
                    m_build->build(Difficulty::Hard);
                    later(0.3f);
                },
                [this] { if (std::getenv("YFAD_NONG")) waitForBuild(); else later(0.1f); },
                [this] {
                    if (!std::getenv("YFAD_NONG")) return later(0.1f);
                    check(m_built && m_level->m_audioTrack == 1 && m_level->m_songID == 0 && m_song.find("BPM") != std::string::npos, "built on the NONG: " + m_song);
                    buildOptions().track = -1;
                    (void)editor::removeBuilt(layer());
                    later(0.2f);
                },
                // The boss in Extras
                [this] { ExtrasPopup::open(); later(1.2f); },
                [this] {
                    auto scene = CCDirector::get()->getRunningScene();
                    if (online::allowed(online::Feature::BossFight)) {
                        press(scene, "boss-1");
                        check(buildOptions().boss == 1, "Boss fight at the end can be chosen");
                    }
                    devScreenshot("deco_boss_menu");
                    buildOptions().boss = 0;
                    if (auto popup = scene->getChildByIDRecursive("extras-popup"_spr)) popup->removeFromParent();
                    later(0.2f);
                },
                // Remove Level in the middle of a generation made the game crash.
                [this] { removeHalfway(0); },
                [this] {
                    m_built = false;
                    buildOptions().songID = 0;
                    buildOptions().modes.fill(true);
                    buildOptions().seconds = 300;
                    buildOptions().perfect = {3, 2, 1};
                    m_build = BuildPopup::open(layer(), [this](bool, std::string const& song) { m_built = true; m_song = song; });
                    later(0.4f);
                },
                [this] {
                    devScreenshot("deco_options");
                    press(m_build, "effects");
                    later(1.5f);
                },
                [this] {
                    devScreenshot("deco_effects");
                    auto popup = find("yf.auto-decorator/effects-popup");
                    check(popup, "the trigger effects can be chosen");
                    if (popup) popup->removeFromParent();
                    auto count = [this] {
                        auto built = editor::findBuilt(layer());
                        return std::count_if(built.begin(), built.end(), [](auto o) { return o->m_isTrigger; });
                    };
                    BuildConfig config;
                    config.everything = true;
                    config.modes.fill(true);
                    config.seconds = 30;
                    config.seed = 11;
                    check(editor::buildLevel(layer(), config).isOk(), "a level without triggers");
                    auto const without = count();
                    auto const plain = editor::findBuilt(layer()).size() - without;
                    (void)editor::removeBuilt(layer());
                    config.effects = kAllEffects;
                    check(editor::buildLevel(layer(), config).isOk(), "a level with triggers");
                    auto const with = count();
                    check(without == 0 && with > 40, fmt::format("triggers: {} with the switch off, {} with it on", without, with));
                    check(editor::findBuilt(layer()).size() - with == plain, "the level itself is the same");
                    (void)editor::removeBuilt(layer());
                    check(layer()->m_objects->count() == 0, "Remove Level also removes the triggers");
                    config.effects = 0;
                    config.modes.fill(false);
                    config.modes[static_cast<size_t>(Mode::Wave)] = true;
                    config.difficulty = Difficulty::Harder;
                    check(editor::buildLevel(layer(), config).isOk(), "a level for the wave");
                    for (auto o : editor::findBuilt(layer())) if (o->m_objectID == part::SlopeWide) { view(o->getPositionX() - 200, 0, 0.6f); break; }
                    m_build->setVisible(false);
                    later(0.5f);
                },
                [this] {
                    devScreenshot("deco_wave");
                    currentConfig() = GenerationConfig::forStyle(12);
                    GenerationJob::start(layer(), currentConfig(), [](size_t, size_t) {}, [](JobResult const&) {});
                    whenIdle([this] { shot("deco_wave_aqua"); });
                },
                [this] {
                    devScreenshot("deco_wave_aqua");
                    layer()->m_editorUI->setVisible(true);
                    m_build->setVisible(true);
                    editor::removeGenerated(layer());
                    (void)editor::removeBuilt(layer());
                    m_parts = PartsPopup::open();
                    later(1.2f);
                },
                [this] {
                    devScreenshot("deco_parts");
                    press(m_parts, "mode-1");
                    auto& off = buildOptions().off;
                    off = {};
                    static_cast<CCMenuItem*>(m_parts->getChildByIDRecursive("all-off"))->activate();
                    check(off[1].contains(part::OrbYellow) && !off[0].contains(part::OrbYellow), "orbs are switched off for the ship only");
                    later(0.5f);
                },
                [this] {
                    devScreenshot("deco_parts_ship");
                    static_cast<CCMenuItem*>(m_parts->getChildByIDRecursive("all-on"))->activate();
                    check(buildOptions().off[1].empty(), "and on again");
                    buildOptions().endAtSong = false;
                    m_parts->removeFromParent();
                    m_build->build(Difficulty::ExtremeDemon);
                    later(2.5f);
                },
                [this] {  // five minutes is longer than every song of the game
                    devScreenshot("deco_song");
                    auto alert = CCScene::get()->getChildByType<FLAlertLayer>(-1);
                    check(alert && alert->m_button1 && alert != m_build, "a song that is too short gives a choice");
                    if (alert && alert != m_build) static_cast<CCMenuItem*>(alert->m_button2->getParent())->activate();
                    later(0.4f);
                },
                [this] {
                    check(!m_built && layer()->m_levelSettings->m_songOffset == 0, "cancelled");
                    buildOptions().endAtSong = true;
                    buildOptions().songOffset = 5; m_build->build(Difficulty::ExtremeDemon); later(1.f); },
                [this] { devScreenshot("deco_building"); m_build->stop(); later(0.2f); },
                [this] {
                    check(!m_built && editor::findBuilt(layer()).empty(), "Remove Level stops the building");
                    check(layer()->m_levelSettings->m_songOffset == 0, "the song is as it was");
                    buildOptions().seconds = 60;
                    m_waited = 0;
                    m_build->build(Difficulty::Insane);
                    later(0.5f);
                },
                [this] { waitForBuild(); },
                [this] {
                    check(m_built && editor::findBuilt(layer()).size() > 50, "a level is built after stopping one");
                    float end = 0;
                    for (auto o : editor::findBuilt(layer())) end = std::max(end, o->getPositionX());
                    auto song = music::lengthOf(layer()->m_level);
                    // Through all speed portals, from the speed the level starts with
                    std::map<float, float> speeds;
                    auto perSecond = [](int id) { return id == 200 ? 251.16f : id == 202 ? 387.42f : id == 203 ? 468.f : id == 1334 ? 576.f : 311.58f; };
                    constexpr std::array starts {201, 200, 202, 203, 1334};  // in the order of the game
                    speeds[0] = perSecond(starts[static_cast<size_t>(layer()->m_levelSettings->m_startSpeed)]);
                    for (auto o : editor::findBuilt(layer())) if (o->m_objectID >= 200 && o->m_objectID <= 203 || o->m_objectID == 1334) speeds[o->getPositionX()] = perSecond(o->m_objectID);
                    float time = 0;
                    for (auto it = speeds.begin(); it != speeds.end(); ++it) time += ((std::next(it) == speeds.end() ? end : std::next(it)->first) - it->first) / it->second;
                    check(song > 30 && time + 5 <= song && time + 5 > song - 25, fmt::format("the level ends with the song: {:.1f} + 5 of {:.1f} s", time, song));
                    check(layer()->m_levelSettings->m_songOffset == 5, "the song starts later");
                    buildOptions().endAtSong = false;
                    view(1500, 0, 0.35f);
                    later(0.6f);
                },
                [this] {
                    devScreenshot("deco_perfect");
                    auto built = editor::findBuilt(layer());
                    auto coins = std::count_if(built.begin(), built.end(), [](auto o) { return o->m_objectID == part::Coin; });
                    check(coins == 3, fmt::format("{} coins", coins));
                    for (auto o : built) if (o->m_objectID == part::Coin) { view(o->getPositionX() - 250, 0, 0.8f); break; }
                    (void)editor::removeBuilt(layer());
                    layer()->undoLastAction();
                    later(0.5f);
                },
                [this] {
                    devScreenshot("deco_coin");
                    (void)editor::removeBuilt(layer());
                    m_built = false;
                    m_waited = 0;
                    auto before = buildOptions().modes;
                    m_build = BuildPopup::open(layer(), [this](bool, std::string const& song) { m_built = true; m_song = song; });
                    press(m_build, "surprise");
                    check(buildOptions().modes == before && buildOptions().seconds == 60, "the options stay the same");
                    later(0.5f);
                },
                [this] { waitForBuild(); },
                [this] { check(m_built && editor::findBuilt(layer()).size() > 50, "Surprise Me builds a level"); later(0.2f); },
                [this] {
                    (void)editor::removeBuilt(layer());
                    m_built = false;
                    m_waited = 0;
                    auto& o = buildOptions();
                    o.route = o.rising = o.naming = true, o.seconds = 60, o.modes.fill(true), o.decorate = false;
                    m_level->m_levelName = "Unnamed 7";
                    m_build = BuildPopup::open(layer(), [this](bool, std::string const& song) { m_built = true; m_song = song; });
                    later(0.6f);
                },
                [this] { devScreenshot("deco_extras_menu"); press(m_build, "extras"); later(0.9f); },
                [this] {
                    devScreenshot("deco_extras");
                    if (auto extras = CCScene::get()->getChildByID("extras-popup"_spr)) extras->removeFromParent();
                    else check(false, "the extras open");
                    m_build->build(Difficulty::ExtremeDemon);
                    later(0.5f);
                },
                [this] { waitForBuild(); },
                [this] {
                    auto built = editor::findBuilt(layer());
                    auto dots = std::count_if(built.begin(), built.end(), [](auto o) { return o->m_objectID == 1764; });
                    check(dots > 500, fmt::format("{} dots show the way", dots));
                    check(!std::string(m_level->m_levelName).starts_with("Unnamed"), "the level has a name: " + std::string(m_level->m_levelName));
                    view(1500, 0, 0.5f);
                    later(0.5f);
                },
                [this] { for (auto o : editor::findBuilt(layer())) if (o->m_objectID == 13) view(o->getPositionX() + 60, 0, 0.6f); later(0.5f); },
                [this] { devScreenshot("deco_route1"); later(0.1f); },
                [this] { for (auto o : editor::findBuilt(layer())) if (o->m_objectID == 660) view(o->getPositionX() + 60, 0, 0.6f); later(0.5f); },
                
                [this] { devScreenshot("deco_route2"); later(0.1f); },
                [this] { for (auto o : editor::findBuilt(layer())) if (o->m_objectID == 12) view(o->getPositionX() + 60, 0, 0.6f); later(0.5f); },
                
                [this] { devScreenshot("deco_route3"); later(0.1f); },
                [this] { for (auto o : editor::findBuilt(layer())) if (o->m_objectID == 111) view(o->getPositionX() + 60, 0, 0.6f); later(0.5f); },
                
                [this] {
                    devScreenshot("deco_route4");
                    (void)editor::removeBuilt(layer());
                    check(editor::findBuilt(layer()).empty(), "Remove Level takes the dots away too");
                    auto& o = buildOptions();
                    o.route = o.rising = o.naming = false, o.decorate = true;
                    later(0.2f);
                },
            };
            later(2.f);
        }
        void removeHalfway(int round) {
            if (round == 6) return later(0.1f);
            if (editor::findBuilt(layer()).empty()) {
                BuildConfig config;
                config.everything = true;
                config.seconds = 30;
                config.modes.fill(true);
                config.seed = round + 5;
                check(editor::buildLevel(layer(), config).isOk(), "a level to remove");
            }
            auto job = GenerationJob::start(layer(), currentConfig(), [](size_t, size_t) {}, [this](JobResult const& r) { m_out << "generation: " << r.placed << " " << r.error << std::endl; });
            check(job != nullptr, "the generation started");
            m_steps.insert(m_steps.begin() + m_step, [this, round] {
                check(GenerationJob::isBusy(), "it is still running");
                check(editor::removeBuilt(layer()).isOk() && !GenerationJob::isBusy(), "Remove Level stops the generation");
                check(editor::findBuilt(layer()).empty() && editor::findGenerated(layer()).empty(), "and everything is gone");
                removeHalfway(round + 1);
            });
            later(0.05f + 0.03f * round);
        }
        void waitForBuild() {
            if (m_built || (m_waited += 0.5f) > 60) return later(0.1f);
            m_steps.insert(m_steps.begin() + m_step, [this] { waitForBuild(); });
            later(0.5f);
        }
    };
}

void devDecoTest() { CCScheduler::get()->scheduleSelector(schedule_selector(DecoTest::begin), DecoTest::get(), 2.f, 0, 0.f, false); }
