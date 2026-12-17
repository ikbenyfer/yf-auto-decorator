// stress.exe <first seed> <count> : many different levels with a song; tells which take long
#include "Song.hpp"
#include "LevelBuilder.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
using namespace yfad;
int main(int argc, char** argv) {
    int const first = argc > 1 ? std::atoi(argv[1]) : 1, count = argc > 2 ? std::atoi(argv[2]) : 100;
    std::atomic<int> next {first}, bad {0};
    std::vector<std::thread> threads;
    std::mutex lock;
    for (int t = 0; t < 4; ++t) threads.emplace_back([&] {
        for (int seed; (seed = next++) < first + count;) {
            Rng r(seed * 101);
            BuildConfig c;
            c.everything = true, c.seed = seed, c.difficulty = static_cast<Difficulty>(r.below(10)), c.seconds = 30;
            c.modes.fill(true);
            if (r.chance(0.3f)) c.modes[0] = false;
            c.startMode = static_cast<Mode>(r.below(8)), c.startSpeed = r.below(5), c.firework = r.chance(0.6f), c.smooth = r.chance(0.5f), c.tempo = r.chance(0.6f), c.rising = r.chance(0.2f);
            c.startMini = r.chance(0.2f);
            addSong(c, seed);
            c.stop = std::make_shared<std::atomic<bool>>(false);
            std::atomic<bool> done {false};
            std::thread watch([&] { for (int i = 0; i < 600 && !done; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100)); *c.stop = true; for (int i = 0; i < 100 && !done; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100)); if (!done) { std::lock_guard g(lock); std::printf("HANG seed %d\n", seed); std::fflush(stdout); } });
            auto begin = std::chrono::steady_clock::now();
            auto l = LevelBuilder::build(c);
            done = true;
            watch.join();
            double const took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            if (!l.verified || took > 30) { std::lock_guard g(lock); ++bad; std::printf("seed %d difficulty %d start %d speed %d firework %d smooth %d: verified %d at %.0f in %.0f s\n", seed, static_cast<int>(c.difficulty), static_cast<int>(c.startMode), c.startSpeed, c.firework, c.smooth, l.verified, l.failedAt, took); std::fflush(stdout); }
        }
    });
    for (auto& t : threads) t.join();
    std::printf("%d of %d bad\n", bad.load(), count);
}
