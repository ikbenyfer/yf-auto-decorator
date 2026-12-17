#pragma once
// Builds platformer levels: rooms that are each solved by a search, so every one of them can be finished.
#include "LevelBuilder.hpp"
#include "Core.hpp"
#include <optional>

namespace yfad::platformer {
    enum class Kind : uint8_t { Obby, Rooms, OnlyUp, Boss, Tower, Count };  // Tower is not ready for players yet
    constexpr int kKinds = static_cast<int>(Kind::Count);

    /// Something that goes from where it is to dx, dy further and back again, for ever. All of them start together.
    struct Mover {
        float dx = 0, dy = 0;
        int half = 480;  // steps for one way
    };

    /// One object of the level; the ground is y = 0.
    struct Piece {
        int id = 0;
        float x = 0, y = 0;
        bool flipY = false;
        float rot = 0;
        int mover = -1;       // moves along with this one
        int group = 0;        // 1 + a group of the boss
        bool look = false;    // cannot be touched
        bool hidden = false;  // cannot be seen while playing
    };

    /// What a search asks on top of the game: how far to stay away from spikes, walls and the edges of a platform,
    /// and how much of a jump is left. With a side of 0 it is the game itself.
    struct Margin { double side = 0, jump = 1; };

    /// Physics of the cube in platformer mode at normal speed, at 240 steps per second. Measured in 2.2091.
    class Walker {
    public:
        struct State {
            double x = 0, y = 15, vx = 0, vy = 0;
            bool ground = true, dead = false, down = false;
            bool edge = false;  // stands on the last bit of a platform
            int time = 0;    // steps since the level started
            int rides = -1;  // the mover it stands on
            int ramp = 0;    // steps since it let go of left and right
        };
        Walker(std::vector<Piece> const& pieces, std::vector<Mover> const& movers);
        void step(State& s, int way, bool down, Margin const& margin = {}) const;
        /// How far a mover is at this time, from 0 to 1
        static double phase(Mover const& m, int time);
        bool empty() const { return m_columns.empty(); }
    private:
        struct Shape { float x, y, hw, hh; int mover; bool solid, flipY; int id; };
        std::vector<std::vector<Shape>> m_columns;
        std::vector<Mover> m_movers;
        int m_first = 0;
    };

    /// From this step of its room on
    struct Input { int step; int8_t way; bool down; };

    struct Room {
        float x = 0, y = 0;    // where it starts, standing still
        float toX = 0, toY = 0;
        bool timed = false;    // has movers, so it has to start when they do
        std::vector<Input> inputs;
        int steps = 0;
        int jumps = 0;
        bool checkpoint = false;
        char const* name = "";
    };

    struct Config {
        Kind kind = Kind::Obby;
        Difficulty difficulty = Difficulty::Easy;
        uint64_t seed = 1;
        int rooms = 12;
        bool checkpoints = true, moving = true;
        std::shared_ptr<std::atomic<bool>> stop;
        bool stopped() const { return stop && *stop; }
    };

    struct Level {
        std::vector<Piece> pieces;
        std::vector<Mover> movers;
        std::vector<Room> rooms;
        float startX = 0, startY = 0;
        float endX = 0, endY = 0;
        float top = 0;
        int cycle = 0;         // steps in which every mover is back where it was
        bool verified = false;
        char const* broken = "";  // the room that went wrong, for the tests
    };

    /// Which way to walk to come to a stop at x; 0 when there. For between two rooms.
    int settle(Walker::State const& s, double x);

    Level build(Config const& config);
    /// Plays a room from a place next to where it starts. Returns the state at the end.
    Walker::State play(Walker const& walker, Room const& room, double off = 0, Margin const& margin = {});
}
