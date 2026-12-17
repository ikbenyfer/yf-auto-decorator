#include "Song.hpp"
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
static Simulator::State startAt(BuildResult const& l, Simulator::State s, int steps) {
    Simulator sim(l.objects);
    size_t next = 0;
    bool down = false;
    for (int i = 0; i < steps; ++i) {
        while (next < l.solution.size() && l.solution[next].x <= s.x + 0.01f) down = l.solution[next++].down;
        sim.step(s, down);
    }
    return s;
}
int main(int argc, char** argv) {
    int seeds = argc > 1 ? std::atoi(argv[1]) : 10, bad = 0;
    std::map<int, int> all;
    std::map<int, std::map<int, int>> where;
    int turned = 0, stuck = 0, shipOrbs = 0, uselessOrbs = 0;
    std::array<float, kDifficultyCount> chainSlip {}, tunnelSlip {};
    std::array<int, kDifficultyCount> chains {}, tunnels {};
    std::map<int, int> plainCoins;
    int coinCount = 0, detourCount = 0;
    std::array<int, kModeCount> detourModes {};
    float dull = 0, shortest = 1e9f, longest = 0;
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
            if (seed % 4 == 3) for (auto& off : c.offIn) for (int id : switches) if (pick.chance(0.3f)) off.insert(id);
            c.firework = seed % 2 == 1;
            c.rising = seed % 6 == 4;
            c.space = seed % 5 == 3 ? 0.f : seed % 4 == 1 ? 0.5f : seed % 4 == 2 ? 3.f : 1.f;
            c.smooth = seed / 2 % 2 == 0;
            if (seed % 2 == 0) c.perfect = {2, 1, 1};
            if (seed == 7) c.perfect = {10, 5, 5};
            c.beat.period = 60.0 / (110 + seed * 37 % 90);
            c.beat.offset = seed % 7 * 0.1;
        if (seed % 2) addSong(c, seed);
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
                if (o.y < 0 || o.y > 455) std::printf("  object %d at height %.0f\n", o.id, o.y), ++bad;
                // The game lays the floor this far below the portal; higher than the ground, the ceiling is off too.
                for (int m = 0; m < kModeCount; ++m) {
                    if (o.id == part::Modes[m] && !o.look && o.y > ceilingOf(static_cast<Mode>(m), true) / 2) std::printf("  seed %d: portal %d at %.0f lifts the ceiling\n", seed, o.id, o.y), ++bad;
                }
                if (!c.modes[0] && o.id == 12) std::printf("  a cube portal without the cube\n"), ++bad;
            }
            float lastThing = 0;
            for (auto const& o : l.objects) if (o.x < l.endX - 1) lastThing = std::max(lastThing, o.x);
            dull = std::max(dull, (l.endX - lastThing) / l.endX * l.seconds);
            shortest = std::min(shortest, l.seconds), longest = std::max(longest, l.seconds);
            int const coins = static_cast<int>(std::count_if(l.objects.begin(), l.objects.end(), [](auto const& o) { return o.id == part::Coin; }));
            if (coins != static_cast<int>(l.detours.size()) || coins > 3 || (c.off.contains(part::Coin) && coins)) std::printf("  seed %d: %d coins\n", seed, coins), ++bad;
            // Every coin beside the normal way can be taken, and nobody gets it by accident
            coinCount += coins, detourCount += static_cast<int>(l.detours.size());
            plainCoins[seed] += 3 - coins;
            for (auto const& way : l.detours) {
                Simulator play(l.objects);
                Simulator::State p;
                p.mode = c.modes[seed % kModeCount] ? c.startMode : Mode::Ball;
                if (!c.modes[static_cast<int>(p.mode)]) for (int i = kModeCount; i-- > 0;) if (c.modes[i]) p.mode = static_cast<Mode>(i);
                p.speed = c.startSpeed, p.mini = c.startMini, p.y = halfOf(p.mode, p.mini);
                auto touch = [&](Simulator::State const& s) { float half = halfOf(s.mode, s.mini); return std::abs(s.x - way.x) < 20 + half && std::abs(s.y - way.y) < 20 + half; };
                // How much the first click and everything after it may be off
                {
                    Simulator::State a = startAt(l, p, way.from);
                    int good = 0;
                    for (int late = -30; late <= 30; ++late) {
                        auto s = a;
                        bool took = false;
                        for (int i = 0; i < static_cast<int>(way.downs.size()) && !s.dead && !took; ++i) play.step(s, way.downs[std::clamp(i - late, 0, static_cast<int>(way.downs.size()) - 1)]), took = touch(s);
                        good += took;
                    }
                    (way.joins ? chainSlip : tunnelSlip)[d] += good / 240.f * 500, ++(way.joins ? chains : tunnels)[d];
                }
                size_t click = 0;
                bool down = false, normal = false, got = false;
                Simulator::State q;
                int const end = way.from + static_cast<int>(way.downs.size());
                for (int i = 0; p.x < l.endX && !p.dead; ++i) {
                    while (click < l.solution.size() && l.solution[click].x <= p.x + 0.01f) down = l.solution[click++].down;
                    if (i == way.from) q = p, ++detourModes[static_cast<int>(p.mode)];
                    if (i >= way.from && i < end) play.step(q, way.downs[i - way.from]), got |= touch(q);
                    play.step(p, down);
                    normal |= touch(p);
                    if (i == end - 1 && (q.dead || std::abs(q.y - p.y) > (way.joins ? 0.001 : 20))) std::printf("  seed %d: detour at %.0f goes wrong\n", seed, way.x), ++bad;
                }
                if (p.dead || normal || !got) std::printf("  seed %d: coin at %.0f: normal way %s, taken there %d, on the detour %d\n", seed, way.x, p.dead ? "broken" : "fine", normal, got), ++bad;
            }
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
                std::vector<Simulator::State> trail;
                std::map<int, int> column;
                for (auto const& o : sorted) if (o.id == part::GravityDown) ++column[static_cast<int>(o.x)];
                bool down = false;
                while (p.x < l.endX && !p.dead) {
                    while (click < l.solution.size() && l.solution[click].x <= p.x + 0.01f) down = l.solution[click++].down;
                    for (; next < sorted.size() && sorted[next].x < p.x; ++next) {
                        int const id = sorted[next].id;
                        if (isExtra(id) && c.offIn[static_cast<int>(p.mode)].contains(id)) std::printf("  seed %d: %d is switched off in form %d\n", seed, id, int(p.mode)), ++bad;
                        if (isExtra(id)) ++where[static_cast<int>(p.mode)][id];
                        if (!isExtra(id) || c.firework || p.mode != Mode::Ship) continue;
                        // Somebody who flies in any other way, but does not click this orb
                        ++shipOrbs;
                        auto rest = sorted;
                        std::erase_if(rest, [&](auto const& o) { return std::abs(o.x - sorted[next].x) < 0.5f && isExtra(o.id); });
                        std::erase_if(rest, [&](auto const& o) { return std::abs(o.x - sorted[next].x) > 900; });
                        Simulator without(rest);
                        Rng dice(seed);
                        int through = 0;
                        for (int player = 0; player < 400; ++player) {
                            // Where the player really was just before the orb
                            auto t = p;
                            for (size_t i = trail.size(); i-- > 0 && t.x > p.x - 60;) t = trail[i];
                            t.y += dice.range(-12, 12), t.v += dice.range(-2, 2), t.down = false;  // what is possible in the tunnel
                            float const chance = dice.unit();
                            int const every = 6 + dice.below(40);
                            bool hold = dice.chance(chance);
                            for (int i = 0; !t.dead && t.x < sorted[next].x + 330; ++i) {
                                if (i % every == 0) hold = dice.chance(chance);
                                without.step(t, hold);
                            }
                            through += !t.dead;
                        }
                        if (through) ++uselessOrbs, std::printf("  seed %d: %d of 400 get past orb %d at %.0f without it\n", seed, through, id, sorted[next].x);
                    }
                    auto it = column.upper_bound(static_cast<int>(p.x + 40));
                    if (it != column.end() && it->first < p.x + 42 && it->second >= 3 && !p.dual) {
                        auto wrong = p;
                        wrong.flipped = true, wrong.y = ceilingOf(p.mode, false) - halfOf(p.mode, p.mini), wrong.v = 0, wrong.ground = true, wrong.down = false;
                        int goal = -1;
                        float at = 0;
                        for (size_t i = next; i < sorted.size() && goal < 0; ++i) for (int m = 0; m < kModeCount; ++m) if (sorted[i].id == part::Modes[m]) goal = m, at = sorted[i].x + 20;
                        sim.step(wrong, false);
                        bool const spiked = wrong.dead;  // nobody can be there: the ceiling has spikes
                        while (wrong.x < at && !wrong.dead) sim.step(wrong, false);
                        turned += !spiked;
                        if (!spiked && (wrong.dead || static_cast<int>(wrong.mode) != goal || wrong.flipped)) ++stuck, std::printf("  upside down in form %d at %.0f: %s form %d, wanted %d\n", int(p.mode), wrong.x, wrong.dead ? "dead" : "alive", int(wrong.mode), goal);
                    }
                    trail.push_back(p);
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
    std::printf("\nlevels of 60 s: %.1f to %.1f s, at most %.1f s empty at the end", shortest, longest, dull);
    std::printf("\norbs the ship needs: %d, %d not needed", shipOrbs, uselessOrbs);
    std::printf("\ncoins on a detour: %d of %d, per form", detourCount, coinCount);
    std::printf("\ncoins without a place per seed:");
    for (auto [seed, n] : plainCoins) std::printf(" %d:%d", seed, n);
    for (int d = 0; d < kDifficultyCount; ++d) std::printf("\ncoin %-14s chain %d, off by %.0f ms; tunnel %d, off by %.0f ms", kDifficultyNames[d], chains[d], chainSlip[d] / std::max(1, chains[d]), tunnels[d], tunnelSlip[d] / std::max(1, tunnels[d]));
    std::printf("\nforms");
    for (int n : detourModes) std::printf(" %d", n);
    bad += stuck + uselessOrbs;
    std::printf("\n%d wrong\n", bad);
    return bad != 0;
}
