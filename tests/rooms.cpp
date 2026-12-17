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
int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    auto const kind = static_cast<Kind>(argc > 1 ? std::atoi(argv[1]) : 0);
    int const seeds = argc > 2 ? std::atoi(argv[2]) : 6, rooms = argc > 3 ? std::atoi(argv[3]) : 12;
    if (auto draw = std::getenv("YFAD_DRAW")) {
        Config c;
        c.kind = kind, c.difficulty = static_cast<Difficulty>(std::atoi(draw)), c.seed = seeds, c.rooms = rooms, c.moving = !std::getenv("YFAD_STILL");
        auto const l = build(c);
        std::printf("%d %.0f %.0f\n", l.verified, l.endX, l.endY);
        for (auto const& p : l.pieces) std::printf("p %d %.1f %.1f %d %.1f %.1f\n", p.id, p.x, p.y, p.flipY, p.mover < 0 ? 0 : l.movers[p.mover].dx, p.mover < 0 ? 0 : l.movers[p.mover].dy);
        Walker const w(l.pieces, l.movers);
        for (auto const& r : l.rooms) {
            std::printf("r %.0f %.0f %s %d\n", r.x, r.y, r.name, r.jumps);
            auto part = r;
            for (int i = 4; i <= r.steps; i += 4) part.steps = i, [&] { auto s = play(w, part); std::printf("s %.1f %.1f\n", s.x, s.y); }();
        }
        return 0;
    }
    std::vector<std::string> lines(kDifficultyCount);
    std::vector<std::thread> threads;
    int bad = 0;
    for (int d = 0; d < kDifficultyCount; ++d) threads.emplace_back([&, d] {
        int failed = 0, jumps = 0, steps = 0, count = 0, objects = 0;
        double slowest = 0;
        std::map<std::string, int> names, broken;
        for (int seed = 1; seed <= seeds; ++seed) {
            Config c;
            c.kind = kind, c.difficulty = static_cast<Difficulty>(d), c.seed = seed * 977, c.rooms = rooms, c.moving = !std::getenv("YFAD_STILL");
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
