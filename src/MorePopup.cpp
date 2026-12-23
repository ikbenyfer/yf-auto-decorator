#include "MorePopup.hpp"
#include "BuildPopup.hpp"
#include "Compat.hpp"
#include "DecoratorPopup.hpp"
#include "Fit.hpp"
#include "Language.hpp"
#include "Stepper.hpp"
#include "ThemePopup.hpp"

using namespace geode::prelude;

namespace yfad {
namespace {
    CCLabelBMFont* text(CCNode* parent, std::string const& value, CCPoint at, float scale, float width, char const* font = "bigFont.fnt", CCPoint anchor = {0, 0.5f}) {
        auto label = CCLabelBMFont::create(value.c_str(), font);
        label->setAnchorPoint(anchor);
        label->setPosition(at);
        label->limitLabelWidth(width, scale, 0.1f);
        parent->addChild(label);
        return label;
    }

    CCMenuItemSpriteExtra* button(CCNode* target, SEL_MenuHandler callback, CCMenu* menu, char const* label, char const* back, CCPoint at, int width, char const* id) {
        auto sprite = ButtonSprite::create(label, static_cast<int>(width / 0.6f), true, "goldFont.fnt", back, 28.f, 0.7f);
        sprite->setScale(0.6f);
        auto item = CCMenuItemSpriteExtra::create(sprite, target, callback);
        item->setPosition(at);
        item->setID(id);
        menu->addChild(item);
        return item;
    }

    template <class T, class... Args>
    T* make(Args&&... args) {
        auto popup = new T;
        if (!popup->start(std::forward<Args>(args)...)) {
            delete popup;
            return nullptr;
        }
        popup->autorelease();
        popup->show();
        return popup;
    }

    // -------------------------------------------------------------------- a code of a friend
    class CodePopup : public Popup {
        TextInput* m_input = nullptr;
        CCLabelBMFont* m_note = nullptr;
        std::function<void(GenerationConfig)> m_done;
    public:
        bool start(std::function<void(GenerationConfig)> done) {
            if (!Popup::init(360.f, 140.f)) return false;
            lang::attach(this);
            fitToScreen(this);
            m_done = std::move(done);
            this->setID("code-popup"_spr);
            this->setTitle("Enter a theme code");
            m_input = TextInput::create(320.f, "AB1...", "chatFont.fnt");
            m_input->setCommonFilter(CommonFilter::Any);
            m_input->setMaxCharCount(200);
            m_input->setPosition({180, 86});
            m_input->setID("code");
            m_mainLayer->addChild(m_input);
            m_note = text(m_mainLayer, "Paste the code you got from a friend.", {180, 59}, 0.6f, 330, "chatFont.fnt", {0.5f, 0.5f});
            button(this, menu_selector(CodePopup::onPaste), m_buttonMenu, "Paste", "GJ_button_04.png", {120, 28}, 80, "paste");
            button(this, menu_selector(CodePopup::onUse), m_buttonMenu, "Use", "GJ_button_01.png", {240, 28}, 80, "use");
            return true;
        }
        void onPaste(CCObject*) { m_input->setString(utils::clipboard::read()); }
        void onUse(CCObject*) {
            auto theme = themeFromCode(m_input->getString());
            if (!theme) {
                m_note->setString("This code is not right. Copy all of it, it starts with AB1.");
                m_note->limitLabelWidth(330, 0.6f, 0.1f);
                m_note->setColor({255, 110, 110});
                return;
            }
            auto done = std::move(m_done);
            this->onClose(nullptr);
            done(*theme);
        }
    };

    // -------------------------------------------------------------------- a description
    class DescribePopup : public Popup {
        TextInput* m_input = nullptr;
        CCLabelBMFont* m_found = nullptr;
        std::function<void(Described const&, int)> m_done;  // 0 = only the settings, 1 = decorate, 2 = build

        static std::string about(Described const& d) {
            if (d.understood.empty()) return lang::tr("Type words like: dark, ice, fast, red, ship and wave, easy demon, 90 seconds");
            auto out = fmt::format("{}: {}", lang::tr("Theme"), d.config.styleDef().name);
            if (d.difficulty >= 0) out += fmt::format(", {}", lang::tr(kDifficultyNames[static_cast<size_t>(d.difficulty)]));
            if (d.modes) {
                constexpr std::array names {"Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Swing"};
                std::vector<std::string> list;
                for (int i = 0; i < kModeCount; ++i) if (d.modes >> i & 1) list.push_back(names[i]);
                out += fmt::format(", {}", d.modes == (1 << kModeCount) - 1 ? std::string(lang::tr("all gamemodes")) : fmt::format("{}", fmt::join(list, " + ")));
            }
            if (d.boss == 1) out += fmt::format(", {}", lang::tr("boss at the end"));
            if (d.seconds) out += fmt::format(", {} s", d.seconds);
            return out + fmt::format("  ({})", fmt::join(d.understood, ", "));
        }
        void update() {
            m_found->setString(about(describe(m_input->getString(), currentConfig())).c_str());
            m_found->limitLabelWidth(370, 0.6f, 0.1f);
        }
    public:
        bool start(std::function<void(Described const&, int)> done) {
            if (!Popup::init(400.f, 160.f)) return false;
            lang::attach(this);
            fitToScreen(this);
            m_done = std::move(done);
            this->setID("describe-popup"_spr);
            this->setTitle("Describe your level");
            m_input = TextInput::create(360.f, "dark, ice, ship and wave", "chatFont.fnt");
            m_input->setCommonFilter(CommonFilter::Any);
            m_input->setMaxCharCount(120);
            m_input->setPosition({200, 104});
            m_input->setID("description");
            m_input->setCallback([this](std::string const&) { this->update(); });
            m_mainLayer->addChild(m_input);
            m_found = text(m_mainLayer, "", {200, 72}, 0.6f, 370, "chatFont.fnt", {0.5f, 0.5f});
            char const* names[] {"Only Settings", "Decorate", "Build Level"};
            char const* ids[] {"describe-set", "describe-decorate", "describe-build"};
            for (int i = 0; i < 3; ++i) button(this, menu_selector(DescribePopup::onUse), m_buttonMenu, names[i], i ? "GJ_button_01.png" : "GJ_button_04.png", {78.f + i * 122, 32}, 108, ids[i])->setTag(i);
            this->update();
            return true;
        }
        void onUse(CCObject* sender) {
            auto found = describe(m_input->getString(), currentConfig());
            if (found.understood.empty()) {
                m_found->setColor({255, 190, 90});
                return;
            }
            int const what = sender->getTag();
            auto done = std::move(m_done);
            this->onClose(nullptr);
            done(found, what);
        }
    };

    // -------------------------------------------------------------------- a theme for every part
    class PartsPopup : public Popup {
        static constexpr int kRows = 3;
        CCMenu* m_themes = nullptr;
        std::array<GenerationConfig::Part, kRows> m_parts;
        std::function<void()> m_done;

        void update() {
            m_themes->removeAllChildren();
            for (int i = 0; i < kRows; ++i) {
                int const style = m_parts[i].style;
                auto item = button(this, menu_selector(PartsPopup::onTheme), m_themes, style < 0 ? "No theme" : builtinStyles()[style].name.c_str(), style < 0 ? "GJ_button_04.png" : "GJ_button_01.png", {110, 138.f - i * 34}, 150, "part");
                item->setTag(i);
                item->setID(fmt::format("part-{}", i + 1));
            }
            auto& parts = currentConfig().parts;
            parts.clear();
            for (auto const& p : m_parts) if (p.style >= 0) parts.push_back(p);
        }
        void onTheme(CCObject* sender) {
            int const i = sender->getTag();
            ThemePopup::open({"Theme of this part", "The colors go over in each other around the change.", "No theme", m_parts[i].style}, [self = Ref<PartsPopup>(this), i](int style) {
                self->m_parts[i].style = style;
                self->update();
            });
        }
    public:
        bool start(std::function<void()> done) {
            if (!Popup::init(360.f, 210.f)) return false;
            lang::attach(this);
            fitToScreen(this);
            m_done = std::move(done);
            this->setID("parts-popup"_spr);
            this->setTitle("Theme Parts");
            auto const& c = currentConfig();
            text(m_mainLayer, fmt::format("The level starts with {}.", c.name), {180, 171}, 0.65f, 330, "chatFont.fnt", {0.5f, 0.5f});
            for (int i = 0; i < kRows; ++i) {
                m_parts[i] = i < static_cast<int>(c.parts.size()) ? c.parts[i] : GenerationConfig::Part {-1, 25.f * (i + 1)};
                float const y = 138.f - i * 34;
                text(m_mainLayer, "from", {198, y}, 0.35f, 40);
                auto input = TextInput::create(56.f, "%", "bigFont.fnt");
                input->setCommonFilter(CommonFilter::Uint);
                input->setMaxCharCount(2);
                input->setScale(0.75f);
                input->setPosition({275, y});
                input->setID(fmt::format("from-{}", i + 1));
                input->setString(fmt::format("{:.0f}", m_parts[i].from));
                input->setCallback([this, i](std::string const& value) { m_parts[i].from = static_cast<float>(std::clamp(std::atoi(value.c_str()), 1, 95)), this->update(); });
                m_mainLayer->addChild(input);
                addSteps(m_mainLayer, input, 5, 5, 95);
                text(m_mainLayer, "%", {318, y}, 0.4f, 30);
            }
            text(m_mainLayer, "Press Only Decoration to see it. Very short parts are left out.", {180, 33}, 0.55f, 330, "chatFont.fnt", {0.5f, 0.5f});
            m_themes = CCMenu::create();
            m_themes->setPosition({0, 0});
            m_mainLayer->addChild(m_themes);
            this->update();
            return true;
        }
        void onClose(CCObject* sender) override {
            auto done = std::move(m_done);
            Popup::onClose(sender);
            if (done) done();
        }
    };

    // -------------------------------------------------------------------- the style of another level
    class LevelsPopup : public Popup {
        std::vector<Ref<GJGameLevel>> m_levels, m_shown;
        CCNode* m_list = nullptr;
        CCLabelBMFont* m_note = nullptr;
        std::function<void(GenerationConfig, std::string)> m_done;

        void fill(std::string wanted) {
            if (m_list) m_list->removeFromParent();
            string::toLowerIP(wanted);
            string::trimIP(wanted);
            m_shown.clear();
            for (auto const& level : m_levels) {
                if (string::toLower(std::string(level->m_levelName) + " " + std::string(level->m_creatorName)).find(wanted) == std::string::npos) continue;
                m_shown.push_back(level);
                if (m_shown.size() == 60) break;  // searching finds the rest
            }
            auto scroll = ScrollLayer::create({330, 150});
            scroll->ignoreAnchorPointForPosition(false);
            scroll->setAnchorPoint({0, 0});
            scroll->setPosition({15, 32});
            m_list = scroll;
            m_mainLayer->addChild(scroll);
            constexpr float row = 28;
            float const height = std::max(150.f, m_shown.size() * row);
            scroll->m_contentLayer->setContentSize({330, height});
            auto menu = CCMenu::create();
            menu->setPosition({0, 0});
            menu->setContentSize({330, height});
            scroll->m_contentLayer->addChild(menu);
            if (m_shown.empty()) text(menu, "No level found. Download a level first.", {165, height / 2}, 0.6f, 310, "chatFont.fnt", {0.5f, 0.5f});
            for (size_t i = 0; i < m_shown.size(); ++i) {
                float const y = height - (i + 0.5f) * row;
                std::string const maker = m_shown[i]->m_creatorName;
                text(menu, m_shown[i]->m_levelName, {8, y + 4}, 0.42f, 235);
                text(menu, m_shown[i]->m_levelType == GJLevelType::Editor || maker.empty() ? std::string(lang::tr("Your own level")) : maker, {8, y - 8}, 0.5f, 235, "chatFont.fnt")->setOpacity(150);
                auto item = button(this, menu_selector(LevelsPopup::onLevel), menu, "Copy", "GJ_button_01.png", {290, y}, 56, "copy");
                item->setTag(static_cast<int>(i));
                item->setID(fmt::format("copy-{}", i + 1));
            }
            scroll->moveToTop();
        }
        void onLevel(CCObject* sender) {
            auto level = m_shown.at(sender->getTag());
            std::string data = level->m_levelString;
            if (!data.starts_with("kS") && !data.starts_with("kA")) data = ZipUtils::decompressString(data, false, 0);
            auto style = styleOfLevel(data, currentConfig());
            if (!style) {
                m_note->setString("This level has too few colors to copy.");
                m_note->setColor({255, 190, 90});
                return;
            }
            style->name = std::string(level->m_levelName).substr(0, 24);
            auto done = std::move(m_done);
            std::string const name = level->m_levelName;
            this->onClose(nullptr);
            done(*style, name);
        }
    public:
        bool start(std::function<void(GenerationConfig, std::string)> done) {
            if (!Popup::init(360.f, 250.f)) return false;
            lang::attach(this);
            fitToScreen(this);
            m_done = std::move(done);
            this->setID("levels-popup"_spr);
            this->setTitle("Copy the style of a level");
            auto add = [&](CCArray* list) {
                if (list) for (auto level : CCArrayExt<GJGameLevel*>(list)) if (level && !std::string(level->m_levelString).empty()) m_levels.push_back(level);
            };
            add(GameLevelManager::get()->getSavedLevels(false, 0));
            add(LocalLevelManager::get()->m_localLevels);
            auto input = TextInput::create(280.f, "Search a level", "chatFont.fnt");
            input->setCommonFilter(CommonFilter::Any);
            input->setMaxCharCount(24);
            input->setPosition({180, 202});
            input->setScale(0.8f);
            input->setID("search");
            input->setCallback([this](std::string const& value) { this->fill(value); });
            m_mainLayer->addChild(input);
            m_note = text(m_mainLayer, "Takes the colors and the mood. The level itself does not change.", {180, 18}, 0.55f, 330, "chatFont.fnt", {0.5f, 0.5f});
            this->fill("");
            return true;
        }
    };

    struct Option { char const* id; char const* name; char const* about; bool GenerationConfig::* value; };
    constexpr Option kOptions[] {
        {"blocks-3d", "3D blocks", "Blocks get a side and a top.", &GenerationConfig::blocks3D},
        {"low-detail", "Low detail", "Far fewer objects, for slow phones.", &GenerationConfig::lowDetail},
        {"drops", "Drop effects", "Flashes and new colors at the drop of the song.", &GenerationConfig::drops},
        {"intro", "Intro and ending", "The level name at the start and light at the end.", &GenerationConfig::intro},
    };
    struct Action { char const* id; char const* name; char const* about; SEL_MenuHandler callback; };
}

    MorePopup* MorePopup::open(Actions actions) {
        auto popup = new MorePopup;
        if (!popup->init(std::move(actions))) {
            delete popup;
            return nullptr;
        }
        popup->autorelease();
        popup->show();
        return popup;
    }

    bool MorePopup::init(Actions actions) {
        if (!Popup::init(440.f, 262.f)) return false;
        lang::attach(this);
        fitToScreen(this);
        m_do = std::move(actions);
        this->setID("more-popup"_spr);
        this->setTitle("More Options", "goldFont.fnt", 0.65f, 14.f);
        for (size_t i = 0; i < std::size(kOptions); ++i) {
            auto const& o = kOptions[i];
            float const x = i % 2 ? 236.f : 26.f, y = 214.f - (i / 2) * 36;
            auto toggler = Toggler::createWithStandardSprites(0.6f, [value = o.value](Toggler*, bool on) { currentConfig().*value = on; });
            toggler->setAnchorPoint({0.5f, 0.5f});
            toggler->setPosition({x, y});
            toggler->setToggled(currentConfig().*o.value);
            toggler->setID(o.id);
            m_mainLayer->addChild(toggler);
            text(m_mainLayer, o.name, {x + 17, y + 7}, 0.4f, 165);
            text(m_mainLayer, o.about, {x + 17, y - 7}, 0.55f, 172, "chatFont.fnt");
        }
        Action const actionsList[] {
            {"theme-parts", "Theme Parts", "Another theme further in the level.", menu_selector(MorePopup::onParts)},
            {"redo-selection", "Selected Part", "Decorates only where you selected objects.", menu_selector(MorePopup::onSelection)},
            {"copy-style", "Copy Style", "The colors and mood of a level you like.", menu_selector(MorePopup::onCopyStyle)},
            {"share-code", "Share Theme", "Copies a short code of your theme.", menu_selector(MorePopup::onShare)},
            {"enter-code", "Enter Code", "Use the theme of a friend.", menu_selector(MorePopup::onEnter)},
        };
        for (size_t i = 0; i < std::size(actionsList); ++i) {
            auto const& a = actionsList[i];
            float const x = i == 4 ? 220.f : i % 2 ? 325.f : 115.f, y = 138.f - (i / 2) * 44;
            button(this, a.callback, m_buttonMenu, a.name, i < 3 ? "GJ_button_01.png" : "GJ_button_02.png", {x, y}, 150, a.id);
            text(m_mainLayer, a.about, {x, y - 18}, 0.5f, 200, "chatFont.fnt", {0.5f, 0.5f});
        }
        return true;
    }

    void MorePopup::close(std::string const& message, bool good) {
        auto changed = m_do.changed;
        this->onClose(nullptr);
        if (changed) changed(message, good);
    }

    /// Only the look; the seed, the layers and the limit are of the player.
    static void useLook(GenerationConfig const& look) {
        auto& c = currentConfig();
        c.style = look.style, c.palette = look.palette, c.name = look.name, c.custom = look.custom;
        c.density = look.density, c.detail = look.detail, c.glow = look.glow, c.background = look.background, c.randomness = look.randomness;
        c.symmetry = look.symmetry, c.levelColors = look.levelColors, c.spikes = look.spikes, c.particles = look.particles, c.blocks3D = look.blocks3D, c.lowDetail = look.lowDetail;
        c.disabledObjects.clear();
    }

    void MorePopup::describe(std::function<void(Described const&, int)> done) {
        make<DescribePopup>([done = std::move(done)](Described const& found, int what) {
            useLook(found.config);
            if (what != 1) {  // also for the next level when nothing is built now
                auto& o = buildOptions();
                if (found.seconds) o.seconds = found.seconds;
                if (found.modes) for (int i = 0; i < kModeCount; ++i) o.modes[i] = found.modes >> i & 1;
                if (found.boss >= 0) o.boss = found.boss;
            }
            done(found, what);
        });
    }
    void MorePopup::onParts(CCObject*) {
        make<PartsPopup>([self = Ref<MorePopup>(this)] { if (self->m_do.changed) self->m_do.changed("", true); });
    }
    void MorePopup::onCopyStyle(CCObject*) {
        make<LevelsPopup>([self = Ref<MorePopup>(this)](GenerationConfig const& style, std::string const& name) {
            useLook(style);
            self->close("Copied the colors of " + name + ".");
        });
    }
    void MorePopup::onSelection(CCObject*) {
        auto selection = m_do.selection;
        this->onClose(nullptr);
        if (selection) selection();
    }
    void MorePopup::onShare(CCObject*) {
        utils::clipboard::write(themeToCode(currentConfig()));
        Notification::create(lang::tr("Theme code copied. Paste it in a chat."), NotificationIcon::Success)->show();
    }
    void MorePopup::onEnter(CCObject*) {
        make<CodePopup>([self = Ref<MorePopup>(this)](GenerationConfig const& theme) {
            useLook(theme);
            self->close("Theme: " + currentConfig().name + ".");
        });
    }
}
