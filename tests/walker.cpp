// walker.exe <folder> <names> : the simulator against runs of the game (YFAD_DEV=platphys)
#include "Platformer.hpp"
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace yfad::platformer;
int main(int argc, char** argv) {
    int total = 0, shown = 0, limit = std::getenv("YFAD_SHOW") ? std::atoi(std::getenv("YFAD_SHOW")) : 3;
    for (int f = 2; f < argc; ++f) {
        std::string const base = std::string(argv[1]) + "/" + argv[f];
        std::vector<Piece> pieces;
        std::ifstream objects(base + "_objects.csv"), in(base + ".csv");
        for (std::string line; std::getline(objects, line);) { Piece p; if (std::sscanf(line.c_str(), "%d,%f,%f", &p.id, &p.x, &p.y) == 3) pieces.push_back(p); }
        struct Step { double x, y, v; int ground, down, way; double vx, ramp; };
        std::vector<Step> run;
        for (std::string line; std::getline(in, line);) {
            Step s {};
            if (std::sscanf(line.c_str(), "%lf,%lf,%lf,%d,%d,%d,%lf,%lf", &s.x, &s.y, &s.v, &s.ground, &s.down, &s.way, &s.vx, &s.ramp) >= 6) run.push_back(s);
        }
        bool const ship = std::string(argv[f]).rfind("ship", 0) == 0;
        Walker walker(pieces, {}, ship);
        Walker::State s;
        int wrong = 0;
        for (size_t i = 1; i < run.size(); ++i) {
            auto const before = s;
            auto const& g = run[i];
            walker.step(s, g.way, g.down);
            if (std::abs(s.x - g.x) < 0.05 && std::abs(s.y - g.y) < 0.02 && (ship || s.ground == (g.ground != 0))) continue;
            if (++wrong <= limit && ++shown < 40) {
                std::printf("%s step %zu\n", argv[f], i);
                for (int k = -3; k <= 3; ++k) if (i + k < run.size()) std::printf("   game x %.3f y %.3f v %.3f g%d d%d w%d vx %.4f\n", run[i + k].x, run[i + k].y, run[i + k].v, run[i + k].ground, run[i + k].down, run[i + k].way, run[i + k].vx);
                std::printf("   sim  x %.3f y %.3f v %.3f g%d vx %.4f (before x %.3f y %.3f v %.3f vx %.4f)\n  ", s.x, s.y, s.vy, s.ground, s.vx, before.x, before.y, before.vy, before.vx);
                for (auto const& p : pieces) if (std::abs(p.x - g.x) < 50 && std::abs(p.y - g.y) < 50) std::printf(" %d@%.0f,%.0f", p.id, p.x - g.x, p.y - g.y);
                std::puts("");
            }
            s.x = g.x, s.y = g.y, s.vy = g.v, s.ground = g.ground;
            if (g.vx != 0 || run[i].ramp != 0) s.vx = g.vx;
            else if (i) s.vx = (run[i].x - run[i - 1].x) / 0.225;
        }
        total += wrong;
        std::printf("%-10s %zu steps, %d different\n", argv[f], run.size(), wrong);
    }
    std::printf("%d different\n", total);
}
