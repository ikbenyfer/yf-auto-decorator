// rooms.exe <kind> <seeds> [rooms] : builds platformer levels of every difficulty, or draws one with YFAD_DRAW=<difficulty>
#include "Platformer.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <thread>
using namespace yfad;
using namespace yfad::platformer;
/// Plays a fight with a ship from the start to the end, with the buttons after each other. Returns the room it went wrong in.
static int fight(Level const& l) {
    Walker::State s;
    for (size_t i = 0; i < l.rooms.size(); ++i) {
        auto const& r = l.rooms[i];
        Walker const w(l.during(r), l.movers, true);
        int way = 0;
        bool down = false;
        size_t next = 0;
        for (int t = 0; t < r.steps; ++t) {
            while (next < r.inputs.size() && r.inputs[next].step <= t) way = r.inputs[next].way, down = r.inputs[next].down, ++next;
            if (std::getenv("YFAD_TRACE") && t % 10 == 0 && i < 2) std::printf("%zu %d %.2f %.2f v %.2f %.2f %d %d\n", i, t, s.x, s.y, s.vx, s.vy, way, down);
            w.step(s, way, down);
            if (i && i <= l.fight.size()) for (auto const& h : l.fight[i - 1].hazards) if (t + 1 >= h.from && t + 1 < h.to && h.at(t + 1).hits(s.x, s.y, 0)) s.dead = true;
            if (s.dead) { std::printf("dead in %zu %s at step %d of %d, %.2f %.2f\n", i, r.name, t, r.steps, s.x, s.y); return static_cast<int>(i); }
        }
        if (std::abs(s.x - r.toX) > 30 || std::abs(s.y - r.toY) > 30) { std::printf("not at the end of %zu: %.1f %.1f\n", i, s.x - r.toX, s.y - r.toY); return static_cast<int>(i); }
    }
    return -1;
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    auto const kind = static_cast<Kind>(argc > 1 ? std::atoi(argv[1]) : 0);
    int const seeds = argc > 2 ? std::atoi(argv[2]) : 6, rooms = argc > 3 ? std::atoi(argv[3]) : 12;
    if (auto draw = std::getenv("YFAD_DRAW")) {
        Config c;
        c.kind = kind, c.difficulty = static_cast<Difficulty>(std::atoi(draw)), c.seed = seeds, c.rooms = rooms, c.moving = !std::getenv("YFAD_STILL");
        auto const l = build(c);
        std::printf("%d %.0f %.0f\n", l.verified, l.endX, l.endY);
        if (kind == Kind::ShipBoss) return std::printf("fight %d\n", fight(l)), 0;
        for (auto const& p : l.pieces) std::printf("p %d %.1f %.1f %d %.1f %.1f\n", p.id, p.x, p.y, p.flipY, p.mover < 0 ? 0 : l.movers[p.mover].dx, p.mover < 0 ? 0 : l.movers[p.mover].dy);
        for (auto const& r : l.rooms) {
            Walker const w(l.during(r), l.movers, r.ship);
            std::printf("r %.0f %.0f %s %d\n", r.x, r.y, r.name, r.jumps);
            auto part = r;
            for (int i = 4; i <= r.steps; i += 4) part.steps = i, [&] { auto s = play(w, part); std::printf("s %.1f %.1f\n", s.x, s.y); }();
        }
        return 0;
    }
    std::vector<std::string> lines(kDifficultyCount);
    std::vector<std::thread> threads;
    int bad = 0;
    char const* only = std::getenv("YFAD_LEVEL");
    for (int d = 0; d < kDifficultyCount; ++d) if (!only || std::atoi(only) == d) threads.emplace_back([&, d] {
        int failed = 0, jumps = 0, steps = 0, count = 0, objects = 0;
        double slowest = 0;
        std::map<std::string, int> names, broken;
        for (int seed = 1; seed <= seeds; ++seed) {
            Config c;
            c.kind = kind, c.difficulty = static_cast<Difficulty>(d), c.seed = seed * 977, c.rooms = rooms, c.moving = !std::getenv("YFAD_STILL");
            if (auto off = std::getenv("YFAD_OFF")) for (char const* p = off; *p;) { c.off.push_back(std::atoi(p)); while (*p && *p != ',') ++p; if (*p) ++p; }
            auto const start = std::chrono::steady_clock::now();
            auto const l = build(c);
            slowest = std::max(slowest, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            if (!l.verified) ++failed, ++broken[l.broken + std::string(" after ") + std::to_string(l.rooms.size())];
            for (auto const& r : l.rooms) jumps += r.jumps, steps += r.steps, ++count, ++names[r.name];
            objects += static_cast<int>(l.pieces.size());
        }
        char text[300];
        std::snprintf(text, sizeof text, "%-14s failed %d/%d slowest %.1fs  %.1f jumps and %.1f s in a room, %d objects  ", kDifficultyNames[d], failed, seeds, slowest, jumps / std::max(1.0, 1.0 * count), steps / 240.0 / std::max(1, count), objects / seeds);
        lines[d] = text;
        for (auto const& [n, k] : names) lines[d] += n + " " + std::to_string(k) + ", ";
        for (auto const& [n, k] : broken) lines[d] += "  BROKEN " + n + " x" + std::to_string(k);
        bad += failed;
    });
    for (auto& t : threads) t.join();
    for (auto const& l : lines) std::puts(l.c_str());
    std::printf("%d failed\n", bad);
}
