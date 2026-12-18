#pragma once
// Plays a built platformer level with the buttons its search found. Developer tool.
#include "Bot.hpp"
#include "Platformer.hpp"
#include <Geode/Geode.hpp>
#include <cmath>
#include <cstdlib>
#include <string>

namespace yfad::dev {
    /// Plays the rooms the way the search found them: walks to the start of each, waits for what moves, and repeats the buttons.
    struct Player {
        platformer::Level level;
        size_t room = 0, next = 0;
        int time = 0, at = -1, way = 0, waited = 0;
        bool down = false;
        double drift = 0;
        std::string log;
        void step(BotStep s) {
            ++time;
            if (level.rooms[0].ship) {
                if (s.x < 600) { way = 0, down = false; return; }
                s.x -= platformer::kFightAway;
            }
            float const y = s.y - 90;
            if (room >= level.rooms.size()) { way = level.rooms[0].ship ? 0 : 1, down = false; return; }  // to the exit
            auto const& r = level.rooms[room];
            // Lets go in the third room, to see what happens after dying there
            if (std::getenv("YFAD_RESPAWN") && room == 3 && at >= 30) { way = r.ship || time % 480 < 60 ? 0 : 1, down = false; return; }
            if (at < 0) {
                // Through the portal, or still where it started
                bool const through = room && level.rooms[room - 1].warp && std::abs(s.x - level.rooms[room - 1].toX) < 80 && std::abs(y - level.rooms[room - 1].toY) < 200;
                if (through) { way = 1, down = false; return; }
                if (!room && r.warp && s.x < 100) { way = 0, down = false; return; }
            }
            if (at < 0 && r.ship && room) at = 0, next = 0;
            if (at < 0) {
                down = false;
                platformer::Walker::State now;
                now.x = s.x, now.vx = s.vx;
                way = platformer::settle(now, r.x);
                ++waited;
                if (way || !s.ground || (r.ship && (y > 15.001f || s.vy != 0 || waited < 30)) || std::abs(s.vx) > 0.01 || std::abs(s.x - r.x) > 1.2) return;
                if (r.timed && time % level.cycle) return;
                at = 0, next = 0, way = 0;
            }
            while (next < r.inputs.size() && r.inputs[next].step <= at) way = r.inputs[next].way, down = r.inputs[next].down, ++next;
            if (at % 4 == 0 && room < 1 && std::getenv("YFAD_TRACE")) log += fmt::format("{} {} {:.2f} {:.2f} v {:.2f} {:.2f} {} {}\n", room, at, s.x, y, s.vx, s.vy, way, static_cast<int>(down));
            if (++at > r.steps - (r.ship ? 1 : 0)) {
                log += fmt::format("    room {} {}: waited {}, ended {:.1f} {:.1f} from the middle of its end\n", room, r.name, waited, s.x - r.toX, y - r.toY);
                ++room, at = -1, waited = 0;
                if (!r.ship) way = 0, down = false;
            }
        }
    };

}
