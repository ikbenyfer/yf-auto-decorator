// YFAD_DEV=ui : opens every screen of the mod in the editor and takes a screenshot of it (YFAD_OUT/ui_*.ppm).
// Needs YFAD_RANK=beta. Also opens the saved songs of the game from Build Level, to see the USE buttons.
#include "../src/MusicSelector.hpp"
#include "../src/BuildPopup.hpp"
#include "../src/DecoratorPopup.hpp"
#include "../src/ModMenu.hpp"
#include "../src/Language.hpp"
#include "../src/PlatformerPopup.hpp"
#include <fstream>

using namespace geode::prelude;
using namespace yfad;
std::string devOut();
void devScreenshot(std::string const& name);
void devScreen();

namespace {
    class UiTest : public CCNode {
        std::ofstream m_out;
        size_t m_step = 0;
        bool m_odd = false;
        std::vector<std::function<void()>> m_steps;
        Ref<GJGameLevel> m_level;

        void later(float t) { m_odd = !m_odd; CCScheduler::get()->scheduleSelector(m_odd ? schedule_selector(UiTest::next) : schedule_selector(UiTest::again), this, t, 0, 0.f, false); }
        void again(float t) { next(t); }
        void next(float) {
            if (m_step < m_steps.size()) { m_steps[m_step++](); return later(0.9f); }
            m_out << "DONE" << std::endl;
            std::ofstream(devOut() + "/done.txt") << "ok";
            TerminateProcess(GetCurrentProcess(), 0);
        }
        CCScene* scene() { return CCDirector::get()->getRunningScene(); }
        void press(char const* id) {
            auto item = typeinfo_cast<CCMenuItem*>(scene()->getChildByIDRecursive(id));
            m_out << (item ? "ok    " : "FAIL  ") << "button " << id << std::endl;
            if (item) item->activate();
        }
        /// Closes the popup on top
        void closeTop() {
            auto children = scene()->getChildren();
            for (int i = static_cast<int>(children->count()) - 1; i >= 0; --i) {
                auto node = static_cast<CCNode*>(children->objectAtIndex(i));
                if (auto popup = typeinfo_cast<Popup*>(node)) { popup->onClose(nullptr); return; }
                if (auto browser = typeinfo_cast<GJDropDownLayer*>(node)) { browser->exitLayer(nullptr); return; }
                if (auto alert = typeinfo_cast<FLAlertLayer*>(node)) { alert->keyBackClicked(); return; }
            }
        }
        void sizes(std::string const& name) {
            auto win = CCDirector::get()->getWinSize();
            for (auto node : CCArrayExt<CCNode*>(scene()->getChildren())) if (auto popup = typeinfo_cast<Popup*>(node)) {
                auto size = popup->m_mainLayer->getContentSize() * popup->m_mainLayer->getScale();
                m_out << name << ": " << size.width << " x " << size.height << " on " << win.width << " x " << win.height << " (scale " << popup->m_mainLayer->getScale() << ")" << std::endl;
            }
        }
        void shot(std::string const& name) { sizes(name); devScreenshot("ui_" + name); }

    public:
        static UiTest* get() { static auto t = [] { auto n = new UiTest; n->init(); return n; }(); return t; }

        void begin(float) {
            devScreen();
            m_out.open(devOut() + "/ui.txt");
            m_level = GameLevelManager::get()->createNewLevel();
            m_level->m_levelName = "YFAD UI";
            CCDirector::get()->replaceScene(LevelEditorLayer::scene(m_level, false));
            auto editor = [] { return LevelEditorLayer::get(); };
            // Something for the list of downloaded songs
            MusicDownloadManager::sharedState()->downloadSong(621134);
            MusicDownloadManager::sharedState()->downloadSong(467339);
            MusicDownloadManager::sharedState()->getSongInfo(621134, true);
            MusicDownloadManager::sharedState()->getSongInfo(467339, true);
            m_steps = {
                [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {},
                [=] { m_out << "downloaded: " << MusicDownloadManager::sharedState()->isSongDownloaded(621134) << " " << MusicDownloadManager::sharedState()->isSongDownloaded(467339) << std::endl; },
                [=] { BuildPopup::open(editor(), [](bool, std::string const&) {}); },
                [=] { shot("build"); press("saved-songs"); },
                [=] {
                    shot("saved");
                    // The USE button of the game, then the list closes
                    CustomSongWidget* widget = nullptr;
                    std::function<void(CCNode*)> look = [&](CCNode* node) {
                        if (auto w = typeinfo_cast<CustomSongWidget*>(node)) { if (!widget) widget = w; return; }
                        for (auto child : CCArrayExt<CCNode*>(node->getChildren())) look(child);
                    };
                    look(scene());
                    auto use = widget ? widget->m_buttonMenu->getChildByID("yf.auto-decorator/use") : nullptr;
                    m_out << "use button: " << (use ? "ours" : widget && widget->m_selectSongBtn && widget->m_selectSongBtn->isVisible() ? "of the game" : "none") << std::endl;
                    if (use) static_cast<CCMenuItem*>(use)->activate();
                    else if (widget && widget->m_selectSongBtn) widget->m_selectSongBtn->activate();
                },
                [=] { closeTop(); },
                [=] { m_out << "song after USE: " << buildOptions().songID << std::endl; shot("after_use"); press("saved-songs"); },
                [=] {
                    // Like another mod that hides the USE button of the game
                    std::function<void(CCNode*)> hide = [&](CCNode* node) {
                        if (auto w = typeinfo_cast<CustomSongWidget*>(node)) { if (w->m_selectSongBtn) w->m_selectSongBtn->setVisible(false); if (w->m_deleteBtn) w->m_deleteBtn->setVisible(true); return; }
                        for (auto child : CCArrayExt<CCNode*>(node->getChildren())) hide(child);
                    };
                    hide(scene());
                },
                [=] { shot("saved_ours"); press("yf.auto-decorator/use"); },
                [=] { m_out << "song after our USE: " << buildOptions().songID << std::endl; },
                [=] { press("beat"); },
                [=] { shot("beat"); press("mode-1"); },
                [=] { shot("beat_bpm"); press("mode-2"); },
                [=] { shot("beat_lines"); closeTop(); },
                [=] { shot("build_after_beat"); press("auto-music-source"); },
                [=] {
                    shot("build_auto_source");
                    m_out << "auto source after tap: " << (buildOptions().songID == 0 && buildOptions().track < 0 ? "automatic" : "own song") << ", newgrounds " << buildOptions().newgrounds << std::endl;
                    if (!buildOptions().newgrounds) press("auto-music-source");
                },
                [=] {
                    m_out << "newgrounds on: " << buildOptions().newgrounds << std::endl;
                    shot("build_newgrounds");
                    buildOptions().seconds = 30, buildOptions().beatMode = 0;
                    press("difficulty-3");
                },
                [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {}, [=] {},
                [=] {
                    auto level = editor()->m_level;
                    m_out << "built with song " << level->m_songID << " (" << (level->m_songID ? music::titleOf(level->m_songID) : std::string("game track")) << "), downloaded " << MusicDownloadManager::sharedState()->isSongDownloaded(level->m_songID) << ", objects " << editor()->m_objects->count() << std::endl;
                    shot("built_newgrounds");
                    if (auto p = scene()->getChildByIDRecursive("yf.auto-decorator/build-popup")) closeTop();
                },
                [=] { DecoratorPopup::open(editor()); },
                [=] { shot("decorator"); closeTop(); },
                [=] { PlatformerPopup::open(editor(), [](std::optional<GenerationConfig>) {}, [] {}); },
                [=] { shot("platformer"); press("music-from"); },
                [=] { m_out << "platformer music from: " << platformerOptions().musicFrom << std::endl; shot("platformer_music_from"); press("orbs-and-pads"); },
                [=] { shot("platformer_parts"); closeTop(); },
                [=] { closeTop(); },
                [=] { ModMenu::open(); },
                [=] { shot("modmenu"); press("changelog"); },
                [=] { shot("changelog"); closeTop(); },
                [=] { press("language"); },
                [=] {}, [=] { m_out << "dutch: " << yfad::lang::dutch() << std::endl; shot("modmenu_nl"); press("changelog"); },
                [=] { shot("changelog_nl"); closeTop(); },
                [=] { closeTop(); },
                [=] { BuildPopup::open(editor(), [](bool, std::string const&) {}); },
                [=] {}, [=] { shot("build_nl"); closeTop(); },
                [=] { PlatformerPopup::open(editor(), [](std::optional<GenerationConfig>) {}, [] {}); },
                [=] {}, [=] { shot("platformer_nl"); closeTop(); },
                [=] { DecoratorPopup::open(editor()); },
                [=] {}, [=] { shot("decorator_nl"); closeTop(); yfad::lang::setDutch(false); },
            };
            later(3.f);
        }
    };
}

void devUiTest() { CCScheduler::get()->scheduleSelector(schedule_selector(UiTest::begin), UiTest::get(), 2.f, 0, 0.f, false); }
