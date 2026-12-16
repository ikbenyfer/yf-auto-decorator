#include "PartsPopup.hpp"
#include "BuildPopup.hpp"
#include "Textures.hpp"

using namespace geode::prelude;

namespace yfad {
namespace {
    struct Part { int id; char const* name; };
    constexpr int kColumns = 9;
    constexpr std::array<Part, 28> kParts {{
        {part::OrbYellow, "Yellow"}, {part::OrbPink, "Pink"}, {part::OrbRed, "Red"}, {part::OrbBlue, "Blue"}, {part::OrbGreen, "Green"},
        {part::OrbBlack, "Black"}, {part::OrbDash, "Dash"}, {part::OrbDashFlip, "Pink dash"}, {part::OrbSpider, "Spider"},
        {part::PadYellow, "Yellow pad"}, {part::PadPink, "Pink pad"}, {part::PadRed, "Red pad"}, {part::PadBlue, "Blue pad"}, {part::PadSpider, "Spider pad"},
        {part::GravityDown, "Gravity down"}, {part::GravityUp, "Gravity up"}, {part::GravityFlip, "Gravity flip"}, {part::Mini, "Mini"},
        {part::Dual, "Dual"}, {part::Mirror, "Mirror"}, {part::Teleport, "Teleport"}, {part::Slope, "Slopes"},
        {part::Speeds[4], "Slow"}, {part::Speeds[0], "1x speed"}, {part::Speeds[1], "2x speed"}, {part::Speeds[2], "3x speed"}, {part::Speeds[3], "4x speed"},
        {part::Coin, "Coins"},
    }};
}

    PartsPopup* PartsPopup::open() {
        auto popup = new PartsPopup;
        if (!popup->init()) {
            delete popup;
            return nullptr;
        }
        popup->autorelease();
        popup->show();
        return popup;
    }

    bool PartsPopup::init() {
        if (!Popup::init(430.f, 270.f)) return false;
        this->setID("parts-popup"_spr);
        this->setTitle("Orbs, Pads and Portals", "goldFont.fnt", 0.7f, 16.f);
        auto& off = buildOptions().off;
        for (int i = 0; i < static_cast<int>(kParts.size()); ++i) {
            auto const& p = kParts[i];
            float x = 31.f + (i % kColumns) * 46, y = 208.f - (i / kColumns) * 66;
            bool const last = i == kColumns * 3;  // the coins are next to the buttons
            if (last) x = 350, y = 12;
            auto icon = textures::frame(ObjectToolbox::sharedState()->intKeyToFrame(p.id));
            auto size = icon->getContentSize();
            icon->setScale(std::min({26.f / size.width, 28.f / size.height, 1.f}));
            icon->setPosition({x, y + 8});
            m_mainLayer->addChild(icon);
            auto name = CCLabelBMFont::create(p.name, "bigFont.fnt");
            name->setPosition(last ? CCPoint {x + 34, y + 14} : CCPoint {x, y - 13});
            name->limitLabelWidth(43, 0.26f, 0.05f);
            m_mainLayer->addChild(name);
            auto toggler = Toggler::createWithStandardSprites(0.45f, [&off, id = p.id](Toggler*, bool on) {
                if (on) off.erase(id);
                else off.insert(id);
            });
            toggler->setAnchorPoint({0.5f, 0.5f});
            toggler->setPosition(last ? CCPoint {x + 34, y + 1} : CCPoint {x, y - 27});
            toggler->setToggled(!off.contains(p.id));
            toggler->setID(fmt::format("part-{}", p.id));
            m_mainLayer->addChild(toggler);
            m_togglers.push_back(toggler);
        }
        for (int on : {1, 0}) {
            auto sprite = ButtonSprite::create(on ? "All on" : "All off", "bigFont.fnt", on ? "GJ_button_01.png" : "GJ_button_06.png", 0.6f);
            sprite->setScale(0.55f);
            auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(PartsPopup::onAll));
            button->setTag(on);
            button->setID(on ? "all-on" : "all-off");
            button->setPosition({on ? 170.f : 260.f, 20});
            m_buttonMenu->addChild(button);
        }
        return true;
    }

    void PartsPopup::onAll(CCObject* sender) {
        bool on = sender->getTag();
        auto& off = buildOptions().off;
        off.clear();
        if (!on) for (auto const& p : kParts) off.insert(p.id);
        for (auto toggler : m_togglers) toggler->setToggled(on);
    }
}
