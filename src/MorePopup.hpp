#pragma once
#include "StylePresets.hpp"
#include "ThemeTools.hpp"
#include <Geode/Geode.hpp>

namespace yfad {
    /// The extra options of the menu: 3D blocks, a light version, drops, theme parts, codes, descriptions, ...
    class MorePopup : public geode::Popup {
    public:
        struct Actions {
            std::function<void(std::string const&, bool good)> changed;  // the settings changed; a message for the player
            std::function<void()> selection;                             // decorate the selected part again
        };
        static MorePopup* open(Actions actions);
        /// Its own screen: 0 = only the settings, 1 = decorate, 2 = build. The settings are changed already.
        static void describe(std::function<void(Described const&, int what)> done);
    protected:
        bool init(Actions actions);
    private:
        void onParts(cocos2d::CCObject* sender);
        void onCopyStyle(cocos2d::CCObject* sender);
        void onSelection(cocos2d::CCObject* sender);
        void onShare(cocos2d::CCObject* sender);
        void onEnter(cocos2d::CCObject* sender);
        void close(std::string const& message, bool good = true);
        Actions m_do;
    };
}
