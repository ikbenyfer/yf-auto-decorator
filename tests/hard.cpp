// hard.exe [seeds] : how hard is every difficulty, per way of playing
#include "Song.hpp"
#include "LevelBuilder.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace yfad;
struct Sum { double time = 0, clicks = 0, gap = 0, gaps = 0, window = 0, windows = 0, speed = 0, idle = 0; };
int main(int argc, char** argv) {
    int const seeds = argc > 1 ? std::atoi(argv[1]) : 6, firstHard = argc > 2 ? std::atoi(argv[2]) : 0;
    char const* names[] {"cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing"};
    std::vector<std::array<Sum, kModeCount>> all(kDifficultyCount);
    std::vector<int> failed(kDifficultyCount);
    std::vector<double> slow(kDifficultyCount);
    std::vector<std::thread> threads;
    for (int d = firstHard; d < kDifficultyCount; ++d) threads.emplace_back([&, d] {
        for (int seed = 1; seed <= seeds; ++seed) {
            BuildConfig c;
            c.everything = true, c.seed = seed * 7919, c.difficulty = static_cast<Difficulty>(d), c.seconds = 60, c.firework = seed % 2;
            c.modes.fill(true);
            c.beat.period = 60.0 / (110 + seed * 37 % 90);
        if (std::getenv("YFAD_SONG")) addSong(c, seed);
            auto begin = std::chrono::steady_clock::now();
            auto l = LevelBuilder::build(c);
            slow[d] = std::max(slow[d], std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
            failed[d] += !l.verified;
            Simulator sim(l.objects);
            Simulator::State s;
            s.y = 15;
            size_t next = 0;
            bool down = false;
            int since = 0;
            for (int step = 0; s.x < l.endX && !s.dead; ++step) {
                auto before = s;
                bool const was = down;
                size_t const at = next;
                while (next < l.solution.size() && l.solution[next].x <= s.x + 0.01f) down = l.solution[next++].down;
                auto& m = all[d][static_cast<size_t>(s.mode)];
                m.time += 1 / 240.0, m.speed += Simulator::stepX(s.speed) / 240, ++since;
                if (down && !was) {
                    m.clicks += 1, m.idle = std::max(m.idle, since / 240.0), since = 0;
                    // How far can this click (with its release) move before the route dies within two seconds?
                    int side[2] {0, 0};
                    for (int dir : {0, 1}) for (int shift = 1; shift <= 30; ++shift) {
                        auto route = l.solution;
                        float const move = static_cast<float>((dir ? shift : -shift) * Simulator::stepX(s.speed));
                        route[at].x += move;
                        if (at + 1 < route.size()) route[at + 1].x += move;
                        // Start again a little earlier
                        auto t = before;
                        size_t n = at;
                        bool hold = was;
                        if (!dir) { if (at && route[at].x < l.solution[at - 1].x) break; }
                        if (dir == 0) { t.x = before.x; n = at; hold = true; t = before; }
                        for (int i = 0; i < 300 && !t.dead; ++i) {
                            while (n < route.size() && route[n].x <= t.x + 0.01f) hold = route[n++].down;
                            if (n == at) hold = was;
                            sim.step(t, hold);
                        }
                        if (t.dead) break;
                        side[dir] = shift;
                    }
                    m.window += (side[1] + side[1] + 1) / 240.0, m.windows += 1;
                }
                sim.step(s, down);
                if ((s.mode == Mode::Ship || s.mode == Mode::Wave || s.mode == Mode::Ufo || s.mode == Mode::Swing) && step % 8 == 0) {
                    double top = 300, floor = 0;
                    bool any = false;
                    for (auto const& o : l.objects) {
                        if (std::abs(o.x - s.x) > 16 || (o.id != 1 && o.id != 289 && o.id != 291 && o.id != 8 && o.id != 9 && o.id != 103 && o.id != 39 && o.id != 40)) continue;
                        any = true;
                        double half = hitbox(o.id).h / 2;
                        if (o.y > s.y) top = std::min(top, o.y - half); else floor = std::max(floor, o.y + half);
                    }
                    if (any) m.gap += top - floor, m.gaps += 1;
                }
            }
        }
    });
    for (auto& t : threads) t.join();
    for (int d = firstHard; d < kDifficultyCount; ++d) {
        Sum t;
        for (auto const& m : all[d]) t.time += m.time, t.clicks += m.clicks, t.window += m.window, t.windows += m.windows, t.speed += m.speed;
        std::printf("%-14s failed %d slowest %.0fs  %.2f clicks/s  window %.0f ms  speed %.2f\n", kDifficultyNames[d], failed[d], slow[d], t.clicks / t.time, t.window / t.windows * 1000, t.speed / t.time);
        for (int i = 0; i < kModeCount; ++i) if (auto const& m = all[d][i]; m.time > 0) std::printf("   %-7s %4.0f%%  %.2f clicks/s  window %3.0f ms  longest wait %.1fs  open %3.0f\n", names[i], m.time / t.time * 100, m.clicks / m.time, m.window / std::max(1.0, m.windows) * 1000, m.idle, m.gap / std::max(1.0, m.gaps));
    }
}
