// surprise.exe [levels per difficulty] : random options like Surprise Me, every level has to work out
#include "Song.hpp"
#include "LevelBuilder.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <thread>
using namespace yfad;
int main(int argc, char** argv) {
    int const n = argc > 1 ? std::atoi(argv[1]) : 20;
    std::atomic<int> bad = 0;
    std::vector<std::thread> threads;
    for (int d = argc > 3 ? std::atoi(argv[3]) : 0, e = argc > 3 ? d + 1 : kDifficultyCount; d < e; ++d) threads.emplace_back([&, d] {
        double worst = 0;
        for (int i = argc > 4 ? std::atoi(argv[4]) : 0; i < n; ++i) {
            std::mt19937 r(i * 100 + d);
            BuildConfig c;
            c.everything = true, c.seed = r(), c.difficulty = static_cast<Difficulty>(d);
            c.seconds = 30 + r() % 10 * 10, c.space = r() % 16 / 10.f, c.speedChanges = r() % 5 > 0, c.firework = r() % 2, c.rising = r() % 4 == 0;
            bool any = false;
            while (!any) for (auto& m : c.modes) m = r() % 5 < 3, any = any || m;
            c.startMode = static_cast<Mode>(r() % kModeCount), c.startSpeed = r() % 5, c.startMini = r() % 4 == 0;
            // As the mod does it
            for (int m = 0; m < kModeCount && !c.modes[static_cast<size_t>(c.startMode)]; ++m) if (c.modes[m]) c.startMode = static_cast<Mode>(m);
            if (c.startMode == Mode::Wave) c.startMini = false;
            c.beat.period = 60.0 / (90 + r() % 110);
            if (i % 3) addSong(c, i);
            if (argc > 2) {
                std::string modes;
                for (bool m : c.modes) modes += m ? '1' : '0';
                std::printf("try d%d i%d modes %s space %.1f start %d speed %d mini %d changes %d rising %d fire %d bpm %.1f %d s\n", d, i, modes.c_str(), c.space, static_cast<int>(c.startMode), c.startSpeed, c.startMini, c.speedChanges, c.rising, c.firework, 60 / c.beat.period, c.seconds);
                std::fflush(stdout);
            }
            auto begin = std::chrono::steady_clock::now();
            auto l = LevelBuilder::build(c);
            double time = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            worst = std::max(worst, time);
            bool const slow = time > 15;
            if (l.verified && !slow) continue;
            bad += !l.verified;
            std::string modes;
            for (bool m : c.modes) modes += m ? '1' : '0';
            std::printf("%s d%d i%d modes %s space %.1f start %d speed %d mini %d rising %d bpm %.0f fire %d  %d s, at %.0f of %.0f, built in %.0f s\n", l.verified ? "SLOW" : "BAD", d, i, modes.c_str(), c.space, static_cast<int>(c.startMode), c.startSpeed, c.startMini, c.rising, 60 / c.beat.period, c.firework, c.seconds, l.failedAt, l.endX, time);
            std::fflush(stdout);
        }
        std::printf("%-14s slowest %.0f s\n", kDifficultyNames[d], worst);
    });
    for (auto& t : threads) t.join();
    std::printf("%d of %d failed\n", bad.load(), n * kDifficultyCount);
}
