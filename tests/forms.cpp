#include "LevelBuilder.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cmath>
using namespace yfad;

// forms.exe [seeds] : how much there is to do in every form. "free" = how often doing nothing for two seconds is fine.
int main(int argc, char** argv) {
    int seeds = argc > 1 ? std::atoi(argv[1]) : 6;
    constexpr std::array names {"cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing"};
    for (int d : {1, 3, 5, 7, 9}) {
        std::printf("%s\n", kDifficultyNames[d]);
        for (int m = 0; m < kModeCount; ++m) {
            double seconds = 0; int clicks = 0, free = 0, tries = 0, spikes = 0;
            for (int seed = 1; seed <= seeds; ++seed) {
                BuildConfig c;
                c.everything = true; c.seed = seed * 77 + m; c.difficulty = static_cast<Difficulty>(d); c.seconds = 40;
                c.modes.fill(false); c.modes[m] = true; c.startMode = static_cast<Mode>(m);
                c.beat.period = 60.0 / (110 + seed * 37 % 90);
                auto l = LevelBuilder::build(c);
                Simulator sim(l.objects);
                Simulator::State s;
                s.mode = c.startMode; s.y = halfOf(s.mode, false);
                for (auto const& o : l.objects) spikes += o.id == part::Spike || o.id == part::Pit || o.id == part::SmallSpike || o.id == part::MiniSpike;
                size_t next = 0; bool down = false; int step = 0;
                while (s.x < l.endX && !s.dead) {
                    while (next < l.solution.size() && l.solution[next].x <= s.x + 0.01f) down = l.solution[next++].down;
                    if (down && !s.down) ++clicks;
                    if (step++ % 240 == 0 && s.x < l.endX - 1500) {
                        auto t = s;
                        for (int i = 0; i < 480 && !t.dead; ++i) sim.step(t, false);
                        free += !t.dead; ++tries;
                    }
                    sim.step(s, down);
                }
                seconds += l.seconds;
            }
            std::printf("  %-7s %4.1f clicks a second, %5.1f spikes a second, free %3.0f%%\n", names[m], clicks / seconds, spikes / seconds, 100.0 * free / std::max(1, tries));
        }
        std::fflush(stdout);
    }
}
