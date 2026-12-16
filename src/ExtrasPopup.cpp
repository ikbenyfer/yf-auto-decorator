#include "ExtrasPopup.hpp"
#include "BuildPopup.hpp"
#include "Online.hpp"
#include <Geode/ui/Toggler.hpp>

using namespace geode::prelude;

namespace yfad {
    namespace {
        struct Extra { online::Feature feature; char const* id; char const* name; char const* about; bool BuildOptions::* value; };
        constexpr std::array kExtras {
            Extra {online::Feature::Route, "route", "Show route", "Dots show a way through the level. Big dot = click, thick line = hold.", &BuildOptions::route},
            Extra {online::Feature::GetsHarder, "gets-harder", "Gets harder", "The level starts easier and ends at the difficulty you click.", &BuildOptions::rising},
            Extra {online::Feature::RandomName, "random-name", "Random name", "A level that is still called Unnamed gets a name.", &BuildOptions::naming},
        };
    }

    bool ExtrasPopup::any() {
        return std::any_of(kExtras.begin(), kExtras.end(), [](Extra const& e) { return online::allowed(e.feature); });
    }

    ExtrasPopup* ExtrasPopup::open() {
        auto popup = new ExtrasPopup;
        if (!popup->init()) {
            delete popup;
            return nullptr;
        }
        popup->autorelease();
        popup->show();
        return popup;
    }

    bool ExtrasPopup::init() {
        if (!Popup::init(320.f, 170.f)) return false;
        this->setID("extras-popup"_spr);
        this->setTitle("Extras", "goldFont.fnt", 0.65f, 14.f);
        float y = 120;
        for (auto const& e : kExtras) {
            if (!online::allowed(e.feature)) continue;
            auto toggler = Toggler::createWithStandardSprites(0.65f, [&e](Toggler*, bool on) { buildOptions().*e.value = on; });
            toggler->setAnchorPoint({0.5f, 0.5f});
            toggler->setPosition({30, y});
            toggler->setToggled(buildOptions().*e.value);
            toggler->setID(e.id);
            m_mainLayer->addChild(toggler);
            auto name = CCLabelBMFont::create(e.name, "bigFont.fnt");
            name->setAnchorPoint({0, 0.5f});
            name->setScale(0.42f);
            name->setPosition({50, y + 7});
            m_mainLayer->addChild(name);
            auto about = CCLabelBMFont::create(e.about, "chatFont.fnt");
            about->setAnchorPoint({0, 0.5f});
            about->setPosition({50, y - 8});
            about->limitLabelWidth(256, 0.6f, 0.1f);
            m_mainLayer->addChild(about);
            y -= 40;
        }
        return true;
    }
}
