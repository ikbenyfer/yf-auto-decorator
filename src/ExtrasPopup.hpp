#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

namespace yfad {
    /// Small extra options of Build Level.
    class ExtrasPopup : public geode::Popup {
    public:
        static ExtrasPopup* open();
        /// Is there anything in it for this player?
        static bool any();

    protected:
        bool init();
    };
}
