#include "LevelBuilder.hpp"
#include <cstdio>
#include <map>
using namespace yfad;
int main() {
    // Only one form: no portal of that form, except after two players
    for (int m = 0; m < kModeCount; ++m) for (float space : {1.f, 0.f}) {
        int portals = 0, ends = 0, speeds = 0, fine = 0;
        for (int seed = 1; seed <= 4; ++seed) {
            BuildConfig c; c.everything = true; c.seed = seed; c.difficulty = Difficulty::Insane; c.seconds = 60; c.modes.fill(false); c.modes[m] = true; c.startMode = static_cast<Mode>(m); c.space = space;
            auto l = LevelBuilder::build(c); fine += l.verified;
            for (auto const& o : l.objects) portals += o.id == part::Modes[m] && o.y == 45, ends += o.id == part::DualEnd, speeds += std::count(part::Speeds.begin(), part::Speeds.end(), o.id);
        }
        std::printf("mode %d space %.0f: %d of 4 fine, %d portals, %d dual ends, %d speeds\n", m, space, fine, portals, ends, speeds); std::fflush(stdout);
    }
    std::map<int, int> ids; int total = 0, bad = 0, shown = 0;
    for (int d = 0; d < 10; ++d) for (int seed = 1; seed <= 3; ++seed) {
        BuildConfig c; c.everything = true; c.seed = seed; c.difficulty = static_cast<Difficulty>(d); c.seconds = 60; c.modes.fill(true);
        auto l = LevelBuilder::build(c);
        for (auto const& o : l.objects) {
            if (o.id != 8 && o.id != 39 && o.id != 103 && o.id != 9 && o.id != 61 && o.id != 243 && o.id != 244) continue;
            ++total;
            bool held = false;
            float rise = o.id == 9 ? 13.f : o.id == 39 ? 6.75f : o.id == 103 ? 9.5f : 15.f, foot = o.y + (o.flipY ? rise : -rise);
            if (!o.flipY && std::abs(foot) < 1) held = true;
            for (auto const& b : l.objects) if (b.id == 1 || b.id == 40) {
                float h = b.id == 1 ? 15 : 7;
                if (std::abs(b.x - o.x) < 23 && std::abs(b.y + (o.flipY ? -h : h) - foot) < 2) held = true;
            }
            if (!held) { ++bad; ++ids[o.id * 10 + o.flipY]; if (shown++ < 12) { std::printf("d%d s%d ok%d %d(%.0f,%.0f) fy%d rot%.0f:", d, seed, l.verified, o.id, o.x, o.y, o.flipY, o.rot);
                for (auto const& b : l.objects) if (&b != &o && std::abs(b.x - o.x) < 50 && std::abs(b.y - o.y) < 65) std::printf(" %d(%.0f,%.0f)", b.id, b.x - o.x, b.y - o.y); std::puts(""); } }
        }
    }
    std::printf("%d of %d float\n", bad, total); for (auto [i, n] : ids) std::printf("%d: %d\n", i, n);
}
