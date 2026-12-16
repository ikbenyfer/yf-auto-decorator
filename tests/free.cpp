#include "LevelBuilder.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
using namespace yfad;

// free.exe [seeds] : builds levels with everything in them and tells what is used
static bool isExtra(int id) {
    for (int other : {36, 141, 1333, 84, 1022, 1330, 1704, 1751, 3004, 35, 140, 1332, 67, 3005}) if (id == other) return true;
    return false;
}
int main(int argc, char** argv) {
    int seeds = argc > 1 ? std::atoi(argv[1]) : 10, bad = 0;
    std::map<int, int> all;
    std::map<int, std::map<int, int>> where;
    int turned = 0, stuck = 0;
    for (int d = 0; d < kDifficultyCount; ++d) {
        std::array<int, 3> wanted {}, made {};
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
            constexpr std::array switches {36, 141, 1333, 84, 1022, 1330, 1704, 1751, 3004, 35, 140, 1332, 67, 3005, 10, 11, 2926, 101, 286, 45, 747, 289, 200, 201, 202, 203, 1334};
            Rng pick(seed * 31 + d);
            if (seed % 3 == 0) for (int id : switches) if (seed == 9 || pick.chance(0.5f)) c.off.insert(id);
            c.space = seed % 5 == 3 ? 0.f : seed % 4 == 1 ? 0.5f : seed % 4 == 2 ? 3.f : 1.f;
            if (seed % 2 == 0) c.perfect = {2, 1, 1};
            if (seed == 7) c.perfect = {10, 5, 5};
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
            for (int i = 0; i < 3; ++i) wanted[i] += c.perfect[i], made[i] += l.perfect[i];
            std::set<int> kinds;
            for (auto const& o : l.objects) {
                kinds.insert(o.id), ++all[o.id];
                if (c.off.contains(o.id) || (o.id == 291 && c.off.contains(289))) std::printf("  seed %d: object %d is switched off\n", seed, o.id), ++bad;
                if (o.y < 0 || o.y > 361) std::printf("  object %d at height %.0f\n", o.id, o.y), ++bad;
                if (!c.modes[0] && o.id == 12) std::printf("  a cube portal without the cube\n"), ++bad;
            }
            int const coins = static_cast<int>(std::count_if(l.objects.begin(), l.objects.end(), [](auto const& o) { return o.id == part::Coin; }));
            if (coins != (c.off.contains(part::Coin) ? 0 : 3)) std::printf("  seed %d: %d coins\n", seed, coins), ++bad;
            if (d == 5 && seed <= 2) for (int i = 0; i < kModeCount; ++i) std::printf("%d", int(kinds.count(part::Modes[i])));
            kindCount += kinds.size();
            window += l.window, clicks += l.clicks, objects += l.objects.size(), seconds += static_cast<int>(l.seconds);
            Simulator sim(l.objects);
            // What is used where, and whether somebody who is upside down still gets through the portals
            {
                Simulator::State p;
                p.mode = c.modes[seed % kModeCount] ? c.startMode : Mode::Ball, p.speed = c.startSpeed, p.mini = c.startMini, p.y = halfOf(p.mode, p.mini);
                auto sorted = l.objects;
                std::stable_sort(sorted.begin(), sorted.end(), [](auto const& a, auto const& b) { return a.x < b.x; });
                size_t next = 0, click = 0;
                std::map<int, int> column;
                for (auto const& o : sorted) if (o.id == part::GravityDown) ++column[static_cast<int>(o.x)];
                bool down = false;
                while (p.x < l.endX && !p.dead) {
                    while (click < l.solution.size() && l.solution[click].x <= p.x + 0.01f) down = l.solution[click++].down;
                    for (; next < sorted.size() && sorted[next].x < p.x; ++next) if (isExtra(sorted[next].id)) ++where[static_cast<int>(p.mode)][sorted[next].id];
                    auto it = column.upper_bound(static_cast<int>(p.x + 40));
                    if (it != column.end() && it->first < p.x + 42 && it->second >= 3 && !p.dual) {
                        auto wrong = p;
                        wrong.flipped = true, wrong.y = ceilingOf(p.mode, false) - halfOf(p.mode, p.mini), wrong.v = 0, wrong.ground = true, wrong.down = false;
                        int goal = -1;
                        float at = 0;
                        for (size_t i = next; i < sorted.size() && goal < 0; ++i) for (int m = 0; m < kModeCount; ++m) if (sorted[i].id == part::Modes[m]) goal = m, at = sorted[i].x + 20;
                        while (wrong.x < at && !wrong.dead) sim.step(wrong, false);
                        ++turned;
                        if (wrong.dead || static_cast<int>(wrong.mode) != goal || wrong.flipped) ++stuck, std::printf("  upside down in form %d at %.0f: %s form %d, wanted %d\n", int(p.mode), wrong.x, wrong.dead ? "dead" : "alive", int(wrong.mode), goal);
                    }
                    sim.step(p, down);
                }
            }
            Simulator::State s;
            s.mode = c.modes[seed % kModeCount] ? c.startMode : Mode::Ball, s.speed = c.startSpeed, s.mini = c.startMini, s.y = halfOf(s.mode, s.mini);
            while (s.x < l.endX && !s.dead) sim.step(s, false);
            idle += !s.dead;
        }
        bad += failed;
        std::printf("%-14s failed %d/%d idle %d  slowest %.1fs mean %.1fs  window %.0f ms  clicks %d objects %zu kinds %zu seconds %d\n", kDifficultyNames[d], failed, seeds, idle, slowest,
            total / seeds, window / seeds * 1000, clicks / seeds, objects / seeds, kindCount / seeds, seconds / seeds);
        std::printf("               frame perfect: %d of %d at 60, %d of %d at 120, %d of %d at 240\n", made[0], wanted[0], made[1], wanted[1], made[2], wanted[2]);
        std::fflush(stdout);
    }
    for (auto [id, n] : all) std::printf("%d:%d ", id, n);
    for (auto const& [mode, ids] : where) {
        std::printf("\nform %d: ", mode);
        for (auto [id, n] : ids) std::printf("%d:%d ", id, n);
    }
    std::printf("\nupside down at the portals: %d times, %d stuck", turned, stuck);
    bad += stuck;
    std::printf("\n%d wrong\n", bad);
    return bad != 0;
}
