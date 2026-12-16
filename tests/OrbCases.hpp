#pragma once
#include "LevelBuilder.hpp"
#include <string>
#include <utility>
#include <vector>

// Every orb and pad in every way of playing that is not the cube. Played in the real game by
// YFAD_DEV=orbs, and compared with the simulator by tests/orbs.cpp.
namespace yfad {
    struct OrbCase {
        std::string name;
        std::vector<BuildObject> objects;
        std::vector<std::pair<float, float>> holds;
        bool held(double x) const { for (auto [a, b] : holds) if (x >= a && x < b) return true; return false; }
    };
    inline std::vector<OrbCase> orbCases() {
        constexpr std::array modes {"cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing"};
        constexpr std::array orbs {part::OrbYellow, part::OrbPink, part::OrbRed, part::OrbBlue, part::OrbGreen, part::OrbBlack, part::OrbDash, part::OrbDashFlip, part::OrbSpider};
        constexpr std::array pads {part::PadYellow, part::PadPink, part::PadRed, part::PadBlue, part::PadSpider};
        std::vector<OrbCase> out;
        for (int m = 1; m < kModeCount; ++m) for (int variant = 0; variant < 3; ++variant) {
            auto mode = static_cast<Mode>(m);
            std::vector<BuildObject> start;
            if (variant == 1) start.push_back({part::Mini, 120, 45});
            if (variant == 2) start.push_back({part::Speeds[2], 120, 30});
            // The spider is only in the air when another form jumped into its portal.
            bool const spider = mode == Mode::Spider;
            start.push_back({part::Modes[m], spider ? 560.f : 220.f, 45});
            if (mode == Mode::Robot) for (int c = 20; c < 45; ++c) start.push_back({part::Block, c * 30 + 15.f, 255});
            std::vector<std::pair<float, float>> holds;
            if (spider) holds = {{505.f, 510.f}};
            else if (mode == Mode::Ship || mode == Mode::Wave || mode == Mode::Robot) holds = {{540.f, 590.f}};
            else holds = {{560.f, 565.f}};
            float press = mode == Mode::Ball ? 600.f : spider ? 605.f : 630.f;
            std::string tag = std::string(modes[m]) + "_" + "nmf"[variant];
            // Where it is at that moment
            Simulator sim(start);
            Simulator::State s;
            while (s.x < press && !s.dead) { bool down = false; for (auto [a, b] : holds) down |= s.x >= a && s.x < b; sim.step(s, down); }
            auto air = holds;
            air.push_back({press, press + 5});
            out.push_back({tag + "_none", start, air});
            for (int id : orbs) {
                if (variant == 1 && id != part::OrbPink && id != part::OrbRed && id != part::OrbBlack) continue;
                if (variant == 2 && (mode == Mode::Wave || id != part::OrbYellow)) continue;
                auto objects = start;
                auto clicks = holds;
                bool dash = id == part::OrbDash || id == part::OrbDashFlip;
                clicks.push_back({press, press + (dash ? 90.f : 5.f)});
                objects.push_back({id, press + 4, static_cast<float>(s.y), false, false, dash ? -20.f : 0.f});
                out.push_back({tag + (spider ? "_b" : "_o") + std::to_string(id), objects, clicks});
            }
            for (int id : pads) {
                if (variant == 1 && id != part::PadPink && id != part::PadRed) continue;
                if (variant == 2 && (mode == Mode::Wave || id != part::PadYellow)) continue;
                auto objects = start;
                if (spider) objects.back().x = 220;
                objects.push_back({id, 615, hitbox(id).h / 2});
                out.push_back({tag + "_p" + std::to_string(id), objects, {}});
            }
        }
        // Upside down: the ball is on the ceiling, or on its way
        std::vector<BuildObject> const ball {{part::Modes[2], 220, 45}};
        out.push_back({"turn_orb", {ball[0], {part::OrbSpider, 604, 52, false, false, 180}}, {{560.f, 565.f}, {600.f, 605.f}}});
        // A dash that is held for too long, and the block that has to end it
        for (int m : {0, 1, 2}) for (bool stop : {false, true}) {
            std::vector<BuildObject> objects;
            if (m) objects.push_back({part::Modes[m], 220, 45});
            objects.push_back({part::PadYellow, 500, 2});
            objects.push_back({part::OrbDash, 560, 75});
            if (stop) for (float y : {45.f, 75.f, 105.f}) objects.push_back({part::DashStop, 760, y});
            out.push_back({std::string(modes[m]) + (stop ? "_dashstop" : "_dashlong"), objects, {{545.f, 1100.f}}});
        }
        for (int id : pads) out.push_back({"ceiling_p" + std::to_string(id), {ball[0], {id, 900, 240 - hitbox(id).h / 2, true}}, {{560.f, 565.f}}});
        return out;
    }
}
