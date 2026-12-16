#include "DecoratorPopup.hpp"
#include "ModMenu.hpp"
#include "PresetStorage.hpp"
#include "PreviewSystem.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    yfad::presets::installExamples();
    yfad::presets::loadObjectExtensions();
    yfad::loadCurrentConfig();
}

// The object list of the game exists once the main menu is shown.
class $modify(DecoratorMenuLayer, MenuLayer) {
    // After Geode, so this button comes next to its button.
    static void onModify(auto& self) {
        (void)self.setHookPriorityAfterPost("MenuLayer::init", "geode.loader");
    }

    bool init() {
        if (!MenuLayer::init()) return false;
        static bool verified = false;
        if (!std::exchange(verified, true)) {
            auto const& keys = ObjectToolbox::sharedState()->m_allKeys;
            auto& database = yfad::DecorationDatabase::get();
            auto removed = database.verify([&](int id) { return keys.contains(id); });
            log::info("Object database: {} entries, {} unknown ids removed", database.all().size(), removed);

            // Ranks, features and updates are read once every time the game starts.
            yfad::online::refresh([](auto result) {
                if (result.isErr()) log::warn("{}", result.unwrapErr());
                // After the rank is known: it decides which versions this player gets.
                yfad::online::checkUpdate([](auto result) {
                    if (result.isErr()) return log::warn("{}", result.unwrapErr());
                    if (auto update = result.unwrap()) {
                        Notification::create("YF Auto Decorator " + update->version + " is available", NotificationIcon::Info, 3.f)->show();
                    }
                });
            });
        }

        auto sprite = CCSprite::create("menu-button.png"_spr);
        auto menu = this->getChildByID("bottom-menu");
        if (!sprite || !menu) return true;
        auto neighbour = menu->getChildByID("geode.loader/geode-button");
        float height = neighbour ? neighbour->getScaledContentSize().height : 46.f;
        sprite->setScale(height / sprite->getContentSize().height);
        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(DecoratorMenuLayer::onDecoratorMenu));
        button->setID("menu-button"_spr);
        if (neighbour) menu->insertAfter(button, neighbour);
        else menu->addChild(button);
        menu->updateLayout();
        return true;
    }

    void onDecoratorMenu(CCObject*) { yfad::ModMenu::open(); }
};

class $modify(DecoratorEditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;
        yfad::editor::resetSession();

        auto icon = CCSprite::createWithSpriteFrameName("d_spiral_01_001.png");
        auto sprite = CircleButtonSprite::create(icon, CircleBaseColor::Cyan, CircleBaseSize::Small);
        sprite->setScale(0.8f);
        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(DecoratorEditorUI::onAutoDecorator));
        button->setID("auto-decorator-button"_spr);

        if (auto menu = this->getChildByID("undo-menu")) {
            menu->addChild(button);
            menu->updateLayout();
        } else {
            auto own = CCMenu::create();
            own->setPosition({160, CCDirector::get()->getWinSize().height - 20});
            own->setID("auto-decorator-menu"_spr);
            own->addChild(button);
            this->addChild(own);
        }
        return true;
    }

    void onAutoDecorator(CCObject*) { yfad::DecoratorPopup::open(m_editorLayer); }
};

class $modify(LevelEditorLayer) {
    void onPlaytest() {
        // A preview is not part of the level and would only be in the way.
        yfad::PreviewBar::hide();
        yfad::PreviewSystem::clear();
        LevelEditorLayer::onPlaytest();
    }
};
