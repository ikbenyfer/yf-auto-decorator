// coins.exe [seeds] : is the way to a coin in a wave part more difficult than the normal way?
#include "LevelBuilder.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace yfad;
/// Most steps that one click may be too early or too late, as the mean over all clicks
static double windowOf(Simulator const& sim, Simulator::State const& start, std::vector<char> const& downs, int from, int to, int* clicks) {
    double sum = 0;
    int n = 0;
    auto s = start;
    for (int i = 0; i < to; ++i) {
        bool const was = i ? downs[i - 1] : s.down;
        if (i >= from && downs[i] != was) {
            int wide = 0;
            for (int way : {-1, 1}) for (int k = 1; k < 30; ++k) {
                auto t = start;
                bool dead = false;
                for (int j = 0; j < std::min<int>(i + 200, static_cast<int>(downs.size())) && !dead; ++j) {
                    bool down = downs[j];
                    if (way > 0 && j >= i && j < i + k) down = was;
                    if (way < 0 && j < i && j >= i - k) down = downs[i];
                    sim.step(t, down);
                    dead = t.dead;
                }
                if (dead) break;
                ++wide;
            }
            sum += wide, ++n;
        }
        sim.step(s, downs[i]);
    }
    *clicks += n;
    return sum;
}
int main(int argc, char** argv) {
    int const seeds = argc > 1 ? std::atoi(argv[1]) : 12;
    std::vector<std::thread> threads;
    std::vector<std::string> lines(kDifficultyCount);
    for (int d = 0; d < kDifficultyCount; ++d) threads.emplace_back([&, d] {
        double coin = 0, main = 0;
        int coinClicks = 0, mainClicks = 0, coins = 0, failed = 0;
        for (int seed = 1; seed <= seeds; ++seed) {
            BuildConfig c;
            c.everything = true, c.seed = seed * 131, c.difficulty = static_cast<Difficulty>(d), c.seconds = 45;
            c.modes.fill(false), c.modes[4] = true, c.startMode = Mode::Wave;
            c.beat.period = 60.0 / (110 + seed * 37 % 90);
            auto l = LevelBuilder::build(c);
            failed += !l.verified;
            Simulator sim(l.objects);
            Simulator::State s;
            s.mode = Mode::Wave, s.y = 10;
            std::vector<Simulator::State> states;
            std::vector<char> downs;
            bool down = false;
            for (size_t next = 0; s.x < l.endX && !s.dead;) {
                while (next < l.solution.size() && l.solution[next].x <= s.x + 0.01f) down = l.solution[next++].down;
                states.push_back(s), downs.push_back(down);
                sim.step(s, down);
            }
            for (auto const& t : l.detours) {
                ++coins;
                int const n = static_cast<int>(t.downs.size());
                coin += windowOf(sim, states[t.from], t.downs, 100, n - 100, &coinClicks);
                // The normal way a bit further on
                int const at = t.from + n + 100;
                if (at + n < static_cast<int>(states.size())) main += windowOf(sim, states[at], {downs.begin() + at, downs.begin() + at + n}, 100, n - 100, &mainClicks);
            }
        }
        char text[200];
        std::snprintf(text, sizeof text, "%-14s %d failed, %d coins; coin: %.1f steps, %.1f clicks each; normal: %.1f steps, %.1f clicks each", kDifficultyNames[d], failed, coins, coin / std::max(1, coinClicks), coinClicks / 2.0 / std::max(1, coins), main / std::max(1, mainClicks), mainClicks / 2.0 / std::max(1, coins));
        lines[d] = text;
    });
    for (auto& t : threads) t.join();
    for (auto const& l : lines) std::puts(l.c_str());
}
