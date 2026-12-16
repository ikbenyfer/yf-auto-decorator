#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Toggler.hpp>

namespace yfad {
    /// A switch for every orb, pad and portal the level builder may use.
    class PartsPopup : public geode::Popup {
    public:
        static PartsPopup* open();
    protected:
        bool init() override;
    private:
        void onAll(cocos2d::CCObject* sender);
        std::vector<geode::Toggler*> m_togglers;
    };
}
