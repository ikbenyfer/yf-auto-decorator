#include "LevelBuilder.hpp"
#include <chrono>
#include <cstdio>
using namespace yfad;
int main() {
    for (int d : {8, 9}) for (int seed = 1; seed <= 8; ++seed) {
        BuildConfig c;
        c.everything = true, c.seed = seed * 104729, c.difficulty = static_cast<Difficulty>(d), c.seconds = 90;
        c.modes.fill(true), c.smooth = true;
        c.beat.period = 60.0 / (128 + seed * 7);
        auto t = std::chrono::steady_clock::now();
        auto l = LevelBuilder::build(c);
        double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
        std::printf("difficulty %d seed %d: %s, %d parts, %d clicks, window %.0f ms, %.1f s to build\n", d, seed, l.verified ? "ok" : "FAILED", l.sections, l.clicks, l.window * 1000, took);
        if (d != 9) continue;
        auto f = std::fopen(("ours" + std::to_string(seed) + ".txt").c_str(), "w");
        std::fprintf(f, "kA4,0,kA2,0;");
        for (auto const& o : l.objects) if (true) std::fprintf(f, "1,%d,2,%.1f,3,%.1f,4,%d,5,%d,6,%.0f,121,%d,129,%.3f,135,%d;", o.id, o.x, o.y, o.flipX, o.flipY, o.rot, int(o.look), o.tall, int(o.hidden));
        std::fclose(f);
        auto p = std::fopen(("ourspath" + std::to_string(seed) + ".csv").c_str(), "w");
        Simulator sim(l.objects);
        Simulator::State s;
        size_t next = 0;
        bool down = false;
        for (int i = 0; s.x < l.endX && !s.dead; ++i) {
            while (next < l.solution.size() && l.solution[next].x <= s.x + 0.01f) down = l.solution[next++].down;
            sim.step(s, down);
            if (i % 6 == 0) std::fprintf(p, "%.1f,%.1f,%d,%d\n", s.x, s.y, int(s.mode), int(down));
        }
        std::fclose(p);
    }
}
