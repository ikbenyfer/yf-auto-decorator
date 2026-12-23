#include "MacroPlayer.hpp"
#include "EditorIntegration.hpp"
#include "Language.hpp"
#include "Fit.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace yfad::macro {
    namespace {
        struct Player {
            Clicker clicker;
            std::vector<Press> done;  // the clicks of this attempt, on the frames of the game
            std::string saveAs;
            bool armed = false;    // waits for the next level that is played
            bool active = false;   // that level is being played
            bool down = false;
        };
        Player& player() { static Player p; return p; }
    }

    void playNext(std::vector<Press> presses, BuildResult const& level, BuildConfig const& config, std::string saveAs) {
        auto& p = player();
        p = {};
#ifdef YFAD_DEVTOOLS
        p.clicker.blind = std::getenv("YFAD_BLIND") != nullptr;
#endif
        p.clicker.start(std::move(presses), level, config);
        p.saveAs = std::move(saveAs);
        p.armed = true;
    }

    bool playing() { return player().active; }

    // ---- the popup ----

    MacroPopup* MacroPopup::open(LevelEditorLayer* editor, Status status) {
        auto popup = new MacroPopup;
        if (!popup->init(editor, std::move(status))) {
            delete popup;
            return nullptr;
        }
        popup->autorelease();
        popup->show();
        return popup;
    }

    bool MacroPopup::init(LevelEditorLayer* editor, Status status) {
        if (!Popup::init(300.f, 170.f)) return false;
        m_editor = editor;
        m_status = std::move(status);
        yfad::lang::attach(this);
        yfad::fitToScreen(this);
        this->setID("macro-popup"_spr);
        this->setTitle("Macro", "goldFont.fnt", 0.7f, 14.f);

        m_info = CCLabelBMFont::create("Play: the game opens your level and the mod plays it for you.\nSave: the same, and at the end you get a .gdr and .gdr2 file\nfor xdBot, Eclipse or Mega Hack.", "chatFont.fnt");
        m_info->setScale(0.6f);
        m_info->setAlignment(kCCTextAlignmentCenter);
        m_info->setPosition({150, 115});
        m_info->limitLabelWidth(270, 0.6f, 0.1f);
        m_mainLayer->addChild(m_info);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);
        auto button = [&](char const* name, char const* bg, SEL_MenuHandler handler, CCPoint at, char const* id) {
            auto sprite = ButtonSprite::create(name, "bigFont.fnt", bg, 0.7f);
            sprite->setScale(0.6f);
            auto item = CCMenuItemSpriteExtra::create(sprite, this, handler);
            item->setPosition(at);
            item->setID(id);
            menu->addChild(item);
        };
        button("Play Macro", "GJ_button_01.png", menu_selector(MacroPopup::onPlay), {85, 72}, "play-macro");
        button("Save .gdr", "GJ_button_02.png", menu_selector(MacroPopup::onSave), {215, 72}, "save-macro");

        auto toggle = CCMenuItemToggler::createWithStandardSprites(this, menu_selector(MacroPopup::onCoins), 0.6f);
        toggle->toggle(m_coins);
        toggle->setPosition({110, 30});
        toggle->setID("macro-coins");
        menu->addChild(toggle);
        auto label = CCLabelBMFont::create("Take the coins", "bigFont.fnt");
        label->setScale(0.4f);
        label->setAnchorPoint({0, 0.5f});
        label->setPosition({126, 30});
        m_mainLayer->addChild(label);
        return true;
    }

    void MacroPopup::onCoins(CCObject*) { m_coins = !m_coins; }

    namespace {
        /// The level built last, when it is still the level in the editor
        bool ready(LevelEditorLayer* editor) {
            return editor::lastPlaced() && editor::lastConfig() && editor::lastLevel() == editor->m_level && !editor::findBuilt(editor).empty();
        }
    }

    void MacroPopup::onSave(CCObject*) { this->play(true); }
    void MacroPopup::onPlay(CCObject*) { this->play(false); }

    void MacroPopup::play(bool save) {
        if (!ready(m_editor)) return m_status("Build a level first; then it can be played by the macro.", {255, 190, 90}), this->onClose(nullptr);
        if (editor::lastPlaced()->solution.empty()) return m_status("This level has no known way through it.", {255, 110, 110}), this->onClose(nullptr);
        uint32_t frames = 0;
        int got = 0;
        auto presses = pressesOf(*editor::lastPlaced(), *editor::lastConfig(), frames, m_coins ? &got : nullptr);
        log::info("Play macro: {} clicks, {} coins", presses.size(), got);
        std::string name = m_editor->m_level->m_levelName;
        if (name.empty()) name = "Autobuild level";
        playNext(std::move(presses), *editor::lastPlaced(), *editor::lastConfig(), save ? name : "");
        // The same as Save and Play in the pause menu of the editor
        Ref<LevelEditorLayer> editor = m_editor;
        this->onClose(nullptr);
        // Close the popups of the mod, open the pause menu of the editor and press its Save and Play
        auto scene = CCDirector::get()->getRunningScene();
        for (int i = static_cast<int>(scene->getChildrenCount()) - 1; i >= 0; --i) {
            if (auto popup = typeinfo_cast<geode::Popup*>(scene->getChildren()->objectAtIndex(i))) static_cast<FLAlertLayer*>(popup)->keyBackClicked();
        }
        if (!editor->m_editorUI) return;
        editor->m_editorUI->onPause(nullptr);
        if (auto pause = scene->getChildByType<EditorPauseLayer>(0)) pause->onSaveAndPlay(nullptr);
        else log::warn("Play macro: no pause menu");
    }
}

using namespace yfad::macro;

class $modify(MacroPlayLayer, PlayLayer) {
    void resetLevel() {
        auto& p = player();
        bool const was = p.active && p.down;
        bool const died = m_player1 && m_player1->m_isDead;
        double const x = m_player1 ? m_player1->getPositionX() : 0;
        double const y = m_player1 ? m_player1->getPositionY() - 90 : 0;
        PlayLayer::resetLevel();
        if (!p.active) return;
        if (died) p.clicker.again(x), log::info("Macro: crashed at {} {}, again with other clicks", x, y);
        else p.clicker.again();
        p.done.clear();
        p.down = false;
        if (was) this->handleButton(false, 1, true);
    }
    void levelComplete() {
        auto& p = player();
        if (p.active && !p.saveAs.empty()) {
            uint32_t const frame = static_cast<uint32_t>(m_gameState.m_currentProgress);
            if (p.down) p.done.push_back({frame, 1, false});
            auto saved = save(p.done, frame + 480, p.saveAs, this->countCollectedUserCoins());
            if (saved.isOk()) Notification::create(fmt::format(fmt::runtime(yfad::lang::tr("Saved {}")), saved.unwrap().extension().string() + " + .gdr2"), NotificationIcon::Success, 3.f)->show();
            else Notification::create(saved.unwrapErr(), NotificationIcon::Error, 3.f)->show();
            p.saveAs.clear();
        }
        PlayLayer::levelComplete();
    }
    void onQuit() {
        player().active = player().armed = false;
        PlayLayer::onQuit();
    }
};

class $modify(MacroGameLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool half, bool last) {
        GJBaseGameLayer::processCommands(dt, half, last);
        auto& p = player();
        if (!p.armed && !p.active) return;
        auto play = typeinfo_cast<PlayLayer*>(static_cast<GJBaseGameLayer*>(this));
        if (!play || !m_player1) return;
        if (p.armed) {
            // The first step of the level that was opened by Play Macro
            p.armed = false;
            p.active = true;
            auto label = CCLabelBMFont::create(yfad::lang::tr("Autobuild macro is playing").c_str(), "bigFont.fnt");
            label->setScale(0.35f);
            label->setOpacity(160);
            label->setAnchorPoint({0, 0});
            label->setPosition({6, 4});
            label->setID("macro-label"_spr);
            play->addChild(label, 1000);
        }
        if (m_player1->m_isDead) return;
        bool const want = p.clicker.want({m_player1->getPositionX(), m_player1->getPositionY() - 90, m_player1->m_yVelocity, m_player1->m_isOnGround, m_player1->m_isUpsideDown});
        if (want != p.down) {
            p.down = want;
            p.done.push_back({static_cast<uint32_t>(m_gameState.m_currentProgress), 1, want});
            this->handleButton(want, 1, true);
        }
    }
};
