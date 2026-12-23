#pragma once
// Plays a built level: knows when to click, and looks ahead from where the player really is.
#include "LevelBuilder.hpp"
#include <cstdint>
#include <memory>
#include <vector>

namespace yfad::macro {
    struct Press { uint32_t frame; int button; bool down; double x = 0; };  // x: where the player is then

    /// The player as the game has it; y counts from the ground
    struct Seen { double x = 0, y = 0, v = 0; bool ground = false, flipped = false; };

    /// Clicks by the place of the player. Frames alone are not enough: the game moves a cube that jumps from block
    /// to block a little forward, and after a minute a macro on frames would be several steps late.
    /// Just before every click it tries out a few moments in the simulator, from where the player is in the game,
    /// and takes the one with the most room around it. Buffed levels leave only a few milliseconds.
    class Clicker {
    public:
        void start(std::vector<Press> presses, BuildResult const& level, BuildConfig const& config);
        bool want(Seen const& now);   // called every physics step: hold the button?
        void again(double diedAt);    // a new attempt; the clicks just before the place of the crash move a bit
        void again();                 // a new attempt without a crash
        bool blind = false;           // only the places, for the tests
    private:
        struct End { int steps; bool dead; float off; };
        End ahead(std::vector<float> const& lead) const;  // plays on from here
        void plan();
        double heightAt(double x) const;
        float dice();
        std::vector<Press> m_presses;
        std::vector<float> m_lead, m_bias, m_best;  // how many steps early
        std::shared_ptr<Simulator> m_sim;
        Simulator::State m_begin, m_state;
        std::vector<std::pair<float, float>> m_way;  // where the player should be
        double m_last = 0, m_far = -1, m_step = 1.3;
        size_t m_at = 0;
        int m_tries = 0, m_wait = 0;
        bool m_down = false;
        uint64_t m_dice = 1;
    };
}
