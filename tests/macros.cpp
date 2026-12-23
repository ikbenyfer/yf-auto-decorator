// macros.exe [seeds] [first difficulty] [last] : the macro in buffed levels, in a game that is a bit different from the simulator
#include "Pilot.hpp"
#include "Tune.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace yfad;
int main(int argc, char** argv) {
    int const seeds = argc > 1 ? std::atoi(argv[1]) : 2, first = argc > 2 ? std::atoi(argv[2]) : 0, last = argc > 3 ? std::atoi(argv[3]) : 9;
    for (int d = first; d <= last; ++d) {
        int runs = 0, atOnce[2] {}, in12[2] {};
        double slowest = 0, spent = 0; long steps = 0;
        for (int seed = 1; seed <= seeds; ++seed) {
            BuildConfig c;
            c.everything = c.smooth = true, c.seed = seed * 77 + d, c.difficulty = static_cast<Difficulty>(d), c.seconds = 40;
            c.modes.fill(true);
            if (std::getenv("YFAD_LIKE")) c.off.insert({45, 286, 1330}), c.space = 0, c.firework = false, c.seconds = 50;
            auto level = LevelBuilder::build(c);
            for (int i = 0; i < 3; ++i) { auto r = retune(level, c, true, seed * 10 + i); if (r.level.verified) level = r.level; }
            // the clicks
            std::vector<macro::Press> presses;
            Simulator const sim(level.objects);
            auto fresh = [&] { Simulator::State s; s.mode = c.startMode, s.y = halfOf(s.mode, false); return s; };
            auto s = fresh();
            bool down = false;
            for (size_t next = 0; s.x < level.endX && !s.dead;) {
                bool const was = down;
                while (next < level.solution.size() && level.solution[next].x <= s.x + 0.01f) down = level.solution[next++].down;
                if (down != was) presses.push_back({0, 1, down, s.x});
                sim.step(s, down);
            }
            for (int game = 0; game < 3; ++game) for (int blind = 0; blind < 2; ++blind) {
                macro::Clicker clicker;
                clicker.blind = blind;
                clicker.start(presses, level, c);
                uint64_t dice = game * 7919 + seed;
                auto roll = [&] { dice = dice * 6364136223846793005ull + 1442695040888963407ull; return (dice >> 40) / double(1 << 24); };
                int tries = 0;
                bool done = false;
                for (; tries < 12 && !done; ++tries) {
                    s = fresh(), s.x = roll() * 1.2;
                    while (s.x < level.endX && !s.dead) {
                        auto const t = std::chrono::steady_clock::now();
                        bool const want = clicker.want({s.x, s.y, s.v, s.ground, s.flipped});
                        double const ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
                        if (!blind) spent += ms, ++steps, slowest = std::max(slowest, ms);
                        bool const was = s.ground;
                        sim.step(s, want);
                        if (s.dead) break;
                        if (s.ground && !was && s.y > 20) s.x += roll();             // the game moves a cube that lands
                        if (flies(s.mode) && s.mode != Mode::Wave) s.v += (roll() - 0.5) * 0.02;  // and rounds
                    }
                    done = !s.dead;
                    if (!done) clicker.again(s.x);
                }
                if (!blind) ++runs;
                atOnce[blind] += done && tries == 1, in12[blind] += done;
            }
        }
        std::printf("%-13s of %d: new %d at once, %d in 12 tries; old %d at once, %d in 12; %.3f ms a step, slowest %.1f\n", kDifficultyNames[d], runs, atOnce[0], in12[0], atOnce[1], in12[1], spent / steps, slowest);
        std::fflush(stdout);
    }
}
