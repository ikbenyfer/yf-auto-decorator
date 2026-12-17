#include "DecorationGenerator.hpp"
#include "DecorationDatabase.hpp"
#include <cstdio>
using namespace yfad;
int main() {
    std::vector<ObjInfo> v;
    auto add = [&](ObjKind k, float x, float y) { ObjInfo o; o.kind = k; o.x = x; o.y = y; v.push_back(o); };
    for (auto [c0, r0, w, h] : {std::array {6, 0, 4, 2}, {13, 0, 3, 4}, {18, 5, 4, 1}, {25, 0, 7, 3}, {34, 4, 3, 2}, {40, 0, 5, 5}, {60, 0, 2, 2}}) for (int c = c0; c < c0 + w; ++c) for (int r = r0; r < r0 + h; ++r) add(ObjKind::Solid, c * 30 + 15.f, r * 30 + 15.f);
    for (auto key : {"null", "nullscapes", "modern"}) {
        auto cfg = GenerationConfig::forStyle(styleIndex(key));
        cfg.seed = 7;
        auto g = DecorationGenerator::generate(v, cfg);
        auto f = std::fopen((std::string(key) + ".csv").c_str(), "w");
        for (auto const& o : g.objects) {
            auto look = roleLook(cfg.palette, o.base);
            float w = 30, h = 30;
            for (auto const& d : DecorationDatabase::get().all()) if (d.id == o.id) { w = d.w, h = d.h; break; }
            std::fprintf(f, "%d,%f,%f,%f,%f,%f,%d,%d,%d,%d,%d,%d,%d,%f,%d,%f,%f\n", o.id, o.x, o.y, o.sx, o.sy, o.rot, o.flipX, o.flipY, o.zLayer, o.zOrder, look.color.r, look.color.g, look.color.b, look.opacity, look.blending, w, h);
        }
        std::fclose(f);
    }
}
