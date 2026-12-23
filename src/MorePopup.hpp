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
            std::function<void(Described const&, bool build)> described; // decorate or build right away
        };
        static MorePopup* open(Actions actions);
    protected:
        bool init(Actions actions);
    private:
        void onDescribe(cocos2d::CCObject* sender);
        void onParts(cocos2d::CCObject* sender);
        void onCopyStyle(cocos2d::CCObject* sender);
        void onSelection(cocos2d::CCObject* sender);
        void onShare(cocos2d::CCObject* sender);
        void onEnter(cocos2d::CCObject* sender);
        void close(std::string const& message, bool good = true);
        Actions m_do;
    };
}
