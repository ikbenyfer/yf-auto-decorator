// replay.exe <run files> : what the simulator does in levels that were played in the game (YFAD_DEV=bot with YFAD_DUMP=1).
// Starts again from the game after every difference, so all of them are found.
#include "LevelBuilder.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
using namespace yfad;
int main(int argc, char** argv) {
    std::map<std::string, int> kinds;
    bool const all = std::getenv("YFAD_ALL") != nullptr;
    int steps = 0;
    for (int f = 1; f < argc; ++f) {
        std::ifstream in(argv[f]);
        size_t n = 0;
        in >> n;
        std::vector<BuildObject> objects(n);
        for (auto& o : objects) in >> o.id >> o.x >> o.y >> o.flipY >> o.flipX >> o.rot >> o.offset >> o.tall >> o.look;
        in >> n;
        struct Step { double x, y, v; bool ground, down, flipped; float size; };
        std::vector<Step> run(n);
        for (auto& s : run) in >> std::boolalpha >> s.x >> s.y >> s.v >> s.ground >> s.down >> s.flipped >> s.size;
        Simulator sim(objects);
        Simulator::State s;
        if (auto mode = std::getenv("YFAD_MODE")) s.mode = static_cast<Mode>(std::atoi(mode));
        auto before = s;
        int quiet = 0;
        size_t first = 0;
        while (first < run.size() && run[first].x <= 0) ++first;  // not moving yet
        if (first < run.size()) s.x = run[first].x, s.y = run[first].y;
        for (size_t i = first + 1; i < run.size(); ++i, ++steps) {
            before = s;
            sim.step(s, run[i].down);  // what is held during this step
            auto const& g = run[i];
            bool const same = std::abs(s.y - g.y) < 0.2 && std::abs(s.v - g.v) < 0.03 && std::abs(s.x - g.x) < 1 && !s.dead;
            if (same) { quiet = 0; continue; }
            if (++quiet == 1) {
                std::string nearby;
                for (auto const& o : objects) if (std::abs(o.x - g.x) < 50 && o.id != 1 && std::abs(o.y - g.y) < 70) nearby += " " + std::to_string(o.id) + "@" + std::to_string(static_cast<int>(o.x - g.x)) + "," + std::to_string(static_cast<int>(o.y - g.y)) + (o.tall != 1 ? "t" : "") + (o.flipY ? "y" : "");
                std::printf("%s x %.1f mode %d mini %d flip %d/%d speed %d\n", argv[f], g.x, static_cast<int>(s.mode), s.mini, s.flipped, g.flipped, s.speed);
                for (int k = -3; k <= 5; ++k) if (i + k < run.size()) std::printf("   game x %.3f y %.3f v %.3f g%d d%d f%d%s\n", run[i + k].x, run[i + k].y, run[i + k].v, run[i + k].ground, run[i + k].down, run[i + k].flipped, k == 0 ? "   <" : "");
                std::printf("   sim  x %.3f y %.3f v %.3f g%d f%d%s (before: y %.3f v %.3f)\n   near%s\n", s.x, s.y, s.v, s.ground, s.flipped, s.dead ? " DEAD" : "", before.y, before.v, nearby.c_str());
            }
            // On with what the game has
            s.y = g.y, s.v = g.v, s.ground = g.ground, s.flipped = g.flipped, s.dead = false, s.x = g.x;
            if (quiet > 60) break;
        }
    }
    std::printf("%d steps\n", steps);
}
