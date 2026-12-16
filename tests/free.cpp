#include "LevelBuilder.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
using namespace yfad;

// free.exe [seeds] : builds levels with everything in them and tells what is used
int main(int argc, char** argv) {
    int seeds = argc > 1 ? std::atoi(argv[1]) : 10, bad = 0;
    std::map<int, int> all;
    for (int d = 0; d < kDifficultyCount; ++d) {
        double slowest = 0, total = 0;
        float window = 0;
        int failed = 0, clicks = 0, seconds = 0, idle = 0;
        size_t objects = 0, kindCount = 0;
        for (int seed = 1; seed <= seeds; ++seed) {
            BuildConfig c;
            c.everything = true;
            c.seed = seed * 7919;
            c.difficulty = static_cast<Difficulty>(d);
            c.seconds = 60;
            c.modes.fill(true);
            if (seed % 6 == 5) c.modes = {false, false, true, false, false, true, false, false};  // without the cube
            c.beat.period = 60.0 / (110 + seed * 37 % 90);
            c.beat.offset = seed % 7 * 0.1;
            c.startMode = static_cast<Mode>(seed % kModeCount);
            c.startSpeed = seed % 5;
            c.startMini = seed % 11 == 0 && c.startMode != Mode::Wave;
            auto t = std::chrono::steady_clock::now();
            auto l = LevelBuilder::build(c);
            double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
            slowest = std::max(slowest, took);
            total += took;
            if (!l.verified) ++failed, std::printf("  seed %d start %d fails at %.0f of %.0f\n", seed, seed % kModeCount, l.failedAt, l.endX);
            std::set<int> kinds;
            for (auto const& o : l.objects) {
                kinds.insert(o.id), ++all[o.id];
                if (o.y < 0 || o.y > 361) std::printf("  object %d at height %.0f\n", o.id, o.y), ++bad;
                if (!c.modes[0] && o.id == 12) std::printf("  a cube portal without the cube\n"), ++bad;
            }
            if (d == 5 && seed <= 2) for (int i = 0; i < kModeCount; ++i) std::printf("%d", int(kinds.count(part::Modes[i])));
            kindCount += kinds.size();
            window += l.window, clicks += l.clicks, objects += l.objects.size(), seconds += static_cast<int>(l.seconds);
            Simulator sim(l.objects);
            Simulator::State s;
            s.mode = c.modes[seed % kModeCount] ? c.startMode : Mode::Ball, s.speed = c.startSpeed, s.mini = c.startMini, s.y = halfOf(s.mode, s.mini);
            while (s.x < l.endX && !s.dead) sim.step(s, false);
            idle += !s.dead;
        }
        bad += failed;
        std::printf("%-14s failed %d/%d idle %d  slowest %.1fs mean %.1fs  window %.0f ms  clicks %d objects %zu kinds %zu seconds %d\n", kDifficultyNames[d], failed, seeds, idle, slowest,
            total / seeds, window / seeds * 1000, clicks / seeds, objects / seeds, kindCount / seeds, seconds / seeds);
        std::fflush(stdout);
    }
    for (auto [id, n] : all) std::printf("%d:%d ", id, n);
    std::printf("\n%d wrong\n", bad);
    return bad != 0;
}
