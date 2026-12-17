// boss.exe [levels per difficulty] : boss fights in random levels. The way through the level has to stay open.
#include "Song.hpp"
#include "Boss.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <thread>
using namespace yfad;
int main(int argc, char** argv) {
    int const n = argc > 1 ? std::atoi(argv[1]) : 10;
    std::atomic<int> bad = 0;
    std::vector<std::thread> threads;
    for (int d = 0; d < kDifficultyCount; ++d) threads.emplace_back([&, d] {
        double attacks = 0, seconds = 0, lasers = 0, parts = 0;
        for (int i = 0; i < n; ++i) {
            std::mt19937 r(i * 100 + d);
            BuildConfig c;
            c.everything = true, c.seed = r(), c.difficulty = static_cast<Difficulty>(d), c.modes.fill(true);
            c.seconds = 30 + r() % 4 * 20, c.smooth = r() % 2, c.boss = i % 2 ? BossMode::Whole : BossMode::End, c.bossStyle = r() % kBuiltinStyles, c.bossSeed = i % 2 ? 1 + i * 37 + d : 0;
            c.beat.period = 60.0 / (90 + r() % 110);
            if (i % 3) addSong(c, i);
            auto l = buildWithBoss(c);
            auto twice = buildWithBoss(c);
            auto wrong = [&](char const* why) { ++bad; std::printf("BAD d%d i%d %s\n", d, i, why); };
            if (!l.verified) { wrong("no level"); continue; }
            if (!l.boss) { wrong("no boss"); continue; }
            if (twice.objects.size() != l.objects.size() || twice.boss->parts.size() != l.boss->parts.size()) wrong("the same seed gives another level");
            // Every thrown block has to start moving and get to its place before the player does.
            for (auto const& t : l.boss->throws) {
                float x = 0; int moves = 0;
                for (auto const& o : l.objects) if (o.group == t.group + 1) x = o.x;
                for (auto const& e : l.boss->triggers) if (e.group == t.group && e.id == trigger::Move) {
                    ++moves;
                    if (std::abs(e.dx + t.dx) > 0.01f || std::abs(e.dy + t.dy) > 0.01f) wrong("does not land on its place");
                    if (e.x > x - 200) wrong("thrown too late");
                }
                if (moves != 1) wrong("not thrown");
            }
            for (auto const& e : l.boss->triggers) if (e.group >= l.boss->groups) wrong("group out of range");
            attacks += l.boss->lasers + l.boss->blocks, lasers += l.boss->lasers, seconds += l.boss->to - l.boss->from, parts += l.boss->parts.size();
        }
        std::printf("%-14s %.2f attacks per second, %.0f%% lasers, %.0f parts per level\n", kDifficultyNames[d], attacks / seconds, 100 * lasers / attacks, parts / n);
    });
    for (auto& t : threads) t.join();
    std::printf("%d wrong\n", bad.load());
    return bad ? 1 : 0;
}
