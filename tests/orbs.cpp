#include "OrbCases.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
using namespace yfad;

// orbs.exe <folder> [name] : how far the simulator is from what the game did
int main(int argc, char** argv) {
    std::string folder = argc > 1 ? argv[1] : ".", only = argc > 2 ? argv[2] : "";
    int wrong = 0, count = 0;
    for (auto const& c : orbCases()) {
        std::ifstream file(folder + "/" + c.name + ".csv");
        if (!file || c.name.find(only) == std::string::npos) continue;
        Simulator sim(c.objects);
        Simulator::State s;
        std::string line;
        double worst = 0, at = 0, real = 0, mine = 0;
        bool died = false;
        int shown = 0;
        while (std::getline(file, line)) {
            if (line.starts_with("died")) { died = true; break; }
            for (char& ch : line) if (ch == ',') ch = ' ';
            std::istringstream in(line);
            double x, y, v; int ground, down, flipped, dash;
            in >> x >> y >> v >> ground >> down >> flipped >> dash;
            while (s.x < x - 0.6 && !s.dead) sim.step(s, c.held(s.x));
            if (s.dead) break;
            double off = std::abs(s.y - y);
            if (!only.empty() && x > 595 && shown++ < 60) std::printf("%8.2f game %7.2f %7.3f g%d f%d d%d | sim %7.2f %7.3f g%d f%d d%d\n", x, y, v, ground, flipped, dash, s.y, s.v, s.ground, s.flipped, s.dash);
            if (off > worst) { worst = off; if (off > 2 && at == 0) at = x, real = y, mine = s.y; }
        }
        ++count;
        bool bad = worst > 2 || died != s.dead;
        wrong += bad;
        if (bad) std::printf("%-16s off %.1f, first at %.0f: game %.1f sim %.1f%s%s\n", c.name.c_str(), worst, at, real, mine, died ? " game died" : "", s.dead ? " sim died" : "");
    }
    std::printf("%d cases, %d wrong\n", count, wrong);
}
