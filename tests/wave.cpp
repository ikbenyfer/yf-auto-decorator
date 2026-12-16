#include "LevelBuilder.hpp"
#include <cstdio>
#include <algorithm>
#include <string>
using namespace yfad;
int main() {
    int failed = 0;
    for (int d = 0; d < kDifficultyCount; ++d) {
        int steep = 0, wide = 0, n = 0; float window = 0;
        for (int seed = 1; seed <= 25; ++seed) {
            BuildConfig c; c.everything = true; c.seed = seed * 97; c.difficulty = static_cast<Difficulty>(d); c.seconds = 30;
            c.modes.fill(false); c.modes[static_cast<int>(Mode::Wave)] = true; c.modes[0] = seed % 2;
            c.startMode = seed % 2 ? Mode::Cube : Mode::Wave; c.startSpeed = seed % 5;
            c.beat.period = 60.0 / (110 + seed * 37 % 90);
            auto l = LevelBuilder::build(c);
            failed += !l.verified; ++n; window += l.window;
            for (auto const& o : l.objects) steep += o.id == 289, wide += o.id == 291;
            for (auto const& o : l.objects) if (o.y < 0) { std::printf("d%d seed %d x %.0f y %.0f\n", d, seed, o.x, o.y); for (auto const& q : l.objects) if (std::abs(q.x - o.x) < 40 && q.y < 400) std::printf("   %d %.0f %.0f %d%d\n", q.id, q.x, q.y, q.flipX, q.flipY); break; }
            if (seed == 2 && d == 3) {
                for (int r = 11; r >= 0; --r) {
                    std::string line(150, ' ');
                    for (auto const& o : l.objects) {
                        if (int(o.y / 30) != r) continue;
                        int col = int(o.x / 30) - 20;
                        auto set = [&](int k, char ch) { if (k >= 0 && k < 150) line[k] = ch; };
                        char ch = o.id == 1 ? '#' : o.id == 289 ? (o.flipX != o.flipY ? '\\' : '/') : '?';
                        if (o.id == 291) set(col - 1, o.flipX != o.flipY ? '~' : '-'), set(col, o.flipX != o.flipY ? '~' : '-'); else set(col, ch);
                    }
                    std::puts(line.c_str());
                }
            }
        }
        std::printf("%s: steep %d wide %d window %.0f ms\n", kDifficultyNames[d], steep, wide, window / n * 1000);
    }
    std::printf("%d failed\n", failed);
}
