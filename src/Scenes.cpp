#include "Scenes.hpp"
#include <cstring>

namespace yfad {
namespace {
    constexpr int8_t kFar = ZB5, kMid = ZB4, kNear = ZB3;

    /// One layer of scenery. The game draws blending objects first within a layer, so light on a
    /// layer falls on everything behind it.
    struct Depth {
        int8_t z;
        Role role;
        float scale;
        int salt;
        uint8_t priority;
    };
    constexpr Depth kFarthest {kFar, Role::Far, 1.f, 1, 1}, kMiddle {kMid, Role::Mid, 0.72f, 2, 1}, kNearest {kNear, Role::Near, 0.42f, 3, 2};
    constexpr Depth kDepths[] {kFarthest, kMiddle, kNearest};

    class SceneBuilder {
        Canvas& g;
        Analysis const& a;
        GenerationConfig const& cfg;
        StyleDef const& style;
        Rng root;
        static constexpr float detail = 0.6f;  // the slider is about the decoration of blocks
        float amount, glow;
        float x0 = 0, x1 = 0, top = 0;  // the section being drawn
        float ceiling = 0;         // where hanging scenery starts, above everything the player can reach

    public:
        SceneBuilder(Canvas& canvas, Analysis const& analysis, GenerationConfig const& config, Rng rng)
            : g(canvas), a(analysis), cfg(config), style(config.styleDef()), root(rng),
              amount(std::clamp(config.background / 100, 0.f, 1.f)), glow(std::clamp(config.glow / 100, 0.f, 1.f)) {}

        void run() {
            if (amount <= 0.01f || a.sections.empty()) return;
            size_t n = style.backdrops.size(), last = 99;
            for (size_t i = 0; i < a.sections.size(); ++i) {
                auto const& s = a.sections[i];
                Rng rng = root.fork(0x5EC0000ull + i);
                // The screen also shows what is in front of the first and behind the last block.
                x0 = i ? s.x0 : std::min(s.x0, -300.f);
                x1 = i + 1 < a.sections.size() ? s.x1 : s.x1 + 600;
                top = highest(s) + 330;
                ceiling = std::max(345.f, top - 150);

                size_t mode = i % n;
                if (rng.chance(cfg.randomness / 100 * 0.6f)) mode = static_cast<size_t>(rng.below(static_cast<int>(n)));
                if (mode == last && n > 1) mode = (mode + 1) % n;
                last = mode;

                auto const backdrop = cfg.scene >= 0 ? static_cast<Backdrop>(cfg.scene) : style.backdrops[mode];
                bool const paper = backdrop == Backdrop::Words;  // flat colours, like cut out of paper
                sky(paper);
                scene(backdrop, rng);
                if (!paper) haze();
                upperAir(rng.fork(77));
            }
        }

    private:
        // ------------------------------------------------------------ helpers
        float highest(Section const& s) const {
            for (int r = a.r0 + a.rows - 1; r > 0; --r) {
                for (int c = std::max(a.c0, cellOf(s.x0)); c < std::min(a.c0 + a.cols, cellOf(s.x1)); ++c) {
                    if (a.at(c, r) & ~CellBackground) return (r + 1) * kCell;
                }
            }
            return 0;
        }
        /// The creator already made a background here.
        bool taken(float x, float y) const { return a.at(cellOf(x), cellOf(y)) & CellBackground; }
        bool takenColumn(float l, float r) const {
            for (int c = std::max(a.c0, cellOf(l)); c <= std::min(a.c0 + a.cols - 1, cellOf(r)); ++c) {
                for (int y = a.r0; y < a.r0 + a.rows; ++y) if (a.at(c, y) & CellBackground) return true;
            }
            return false;
        }
        /// Objects centred here stay visible up to a width of about 310 units.
        static float anchor(float x) { return std::floor(x / 100) * 100 + 30; }
        /// The same for the height, measured from the ground (which is at 90).
        static float level(float y) { return std::clamp(y, 130.f, 152.f); }
        float middle(Rng& rng) const { return x0 + (x1 - x0) * rng.range(0.3f, 0.7f); }
        int per(float units) const { return std::max(1, static_cast<int>((x1 - x0) / units * (0.4f + 0.9f * amount))); }

        template <class F>
        void along(Depth const& d, Rng rng, float stepMin, float stepMax, F&& fn) {
            float loose = 1.f + (1.f - amount) * 0.8f;
            for (float x = x0 + rng.range(0, stepMin * 0.6f); x < x1; x += rng.range(stepMin, stepMax) * loose) {
                Rng r = rng.fork(static_cast<uint64_t>(std::lround(x - x0)));
                if (!taken(x, 45)) fn(x, r, d);
            }
        }

        // ------------------------------------------------------------ sky and light
        void sky(bool flat) {
            if (!cfg.levelColors) return;  // keep the level's own background
            float limit = std::max(top, 700.f) + 250;
            for (float x = x0; x < x1 - 1;) {
                float e = x1 - x < 210 ? x1 : x + 180;
                if (!takenColumn(x, e)) {
                    g.rect(x, -15, e, limit, Role::Sky, kFar, -100, 0);
                    if (!flat) g.fade(x, e, 490, -300, Role::SkyTop, kFar, -90, 0);
                    if (!flat) g.rect(x, 490, e, limit, Role::SkyTop, kFar, -90, 0);
                }
                x = e;
            }
        }

        /// Mist between the layers: distance becomes visible.
        void haze() {
            if (takenColumn(x0, x1)) return;
            g.fade(x0, x1, 0, 210, Role::Haze, kMid, -20, 1);
            g.fade(x0, x1, 0, 110, Role::Haze, kNear, -20, 1);
            g.fade(x0, x1, 0, 40, Role::Shade, kNear, 60, 1);  // the scenery rests on the ground
        }

        void sun(float x, float y, float size, bool stripes, Rng& rng) {
            x = anchor(x);
            y = level(y);
            if (x < x0 + 60 || x > x1 - 60 || taken(x, y)) return;
            g.disc({x, y}, size, Role::Sun, kFar, -50, 1);
            if (stripes) {
                float h = 2.5f;
                for (float sy = y + size * 0.08f; sy > y - size * 0.5f; sy -= 9 + h) {
                    g.rect(x - size / 2, sy - h, x + size / 2, sy, Role::Sky, kFar, -49, 1);
                    h += 1.5f;
                }
            } else if (rng.chance(0.6f)) {
                g.ring({x, y}, size * 1.22f, Role::Far, kFar, -51, 2);
                g.ring({x, y}, size * 1.5f, Role::Far, kFar, -51, 2);
            }
            if (glow > 0.05f) {
                g.orb({x, y}, 305, Role::Light, kMid, -10, 1);
                g.orb({x, y}, size * 1.2f, Role::Haze, kMid, -9, 2);
            }
        }

        void fog(Rng rng, int count) {
            if (glow < 0.05f) return;
            for (int i = 0; i < count; ++i) {
                Vec p {anchor(rng.range(x0, x1)), rng.range(10, 220)};
                bool light = rng.chance(0.25f);
                float sx = rng.range(3.2f, 5.f), sy = rng.range(1.5f, 3.2f);
                if (taken(p.x, p.y)) continue;
                auto& o = g.orb(p, 60, light ? Role::Light : Role::Haze, kMid, -12, 2);
                o.sx = sx;
                o.sy = sy;
            }
        }

        void stars(Rng rng, float low, float high, float spacing) {
            int n = static_cast<int>((x1 - x0) * std::max(0.f, high - low) / (spacing * spacing) * (0.4f + 0.9f * amount));
            for (int i = 0; i < n; ++i) {
                Vec p {rng.range(x0, x1), rng.range(low, high)};
                float kind = rng.unit(), s = rng.range(1.2f, 3.4f);
                if (taken(p.x, p.y)) continue;
                if (kind < 0.82f) {
                    g.disc(p, s, Role::Sun, kFar, -60, 3);
                } else if (kind < 0.94f) {  // sparkle
                    g.rect(p.x - s * 2.2f, p.y - 0.4f, p.x + s * 2.2f, p.y + 0.4f, Role::Sun, kFar, -60, 3);
                    g.rect(p.x - 0.4f, p.y - s * 2.2f, p.x + 0.4f, p.y + s * 2.2f, Role::Sun, kFar, -60, 3);
                } else if (glow > 0.05f) {
                    g.orb(p, 22, Role::Light, kMid, -14, 3);
                }
            }
        }

        void shafts(Rng rng, float spacing, float lean) {
            if (glow < 0.05f) return;
            for (int i = per(spacing); i > 0; --i) {
                float x = rng.range(x0 + 80, x1 - 80), w = rng.range(18, 60), h = rng.range(190, 260);
                if (taken(x, 200)) continue;
                float slant = lean * h / 260, len = std::hypot(slant, h), y = anchor(ceiling + 90 - h / 2) - 85 + h / 2;
                // From above, fading towards the ground
                g.strip(kGradient, 30, 20, {x - w / 2, y}, {x + w / 2, y}, {-slant / len, -h / len}, len, Role::Haze, kMid, -11, 2);
            }
        }

        // ------------------------------------------------------------ building blocks
        void peak(float x, float w, float h, Depth const& d, int order, bool cap, Role snow = Role::Sun) {
            g.triangle(x - w / 2, -2, w / 2, h, false, false, d.role, d.z, order, d.priority);
            g.triangle(x, -2, w / 2, h, true, false, d.role, d.z, order, d.priority);
            g.triangle(x, -2, w / 2, h, true, false, Role::Shade, d.z, order + 1, 3);  // side away from the light
            if (!cap) return;
            float k = 0.26f, y = h * (1 - k) - 2;
            g.triangle(x - w / 2 * k, y, w / 2 * k, h * k, false, false, snow, d.z, order + 2, 3);
            g.triangle(x, y, w / 2 * k, h * k, true, false, Role::BgA, d.z, order + 2, 3);
        }

        /// A pointed crystal or thorn, rotated clockwise around its base.
        void shard(Vec base, float w, float h, float angle, Depth const& d, int order) {
            h = std::min(h, 215.f);
            float rad = angle * kPi / 180, cs = std::cos(rad), sn = std::sin(rad);
            for (int side : {-1, 1}) {
                float lx = side * w / 4, ly = h / 2;
                Vec p {base.x + lx * cs + ly * sn, base.y - lx * sn + ly * cs};
                auto& o = g.put(kSlope, p, w / 60, h / 30, d.role, d.z, order, d.priority);
                o.rot = angle;
                o.flipX = side > 0;
                if (side < 0) continue;
                auto& s = g.put(kSlope, p, w / 60, h / 30, Role::Shade, d.z, order + 1, 3);
                s.rot = angle;
                s.flipX = true;
            }
        }

        void building(float x, float w, float h, Depth const& d, int order, Rng& r) {
            g.rect(x - w / 2, -2, x + w / 2, h, d.role, d.z, order, d.priority);
            g.rect(x + w * 0.2f, -2, x + w / 2, h, Role::Shade, d.z, order + 1, 3);
            int roof = r.below(4);
            if (roof == 0) g.rect(x - w * 0.3f, h, x + w * 0.3f, h + w * 0.18f, d.role, d.z, order, d.priority);
            if (roof == 1) g.rect(x - 1.2f, h, x + 1.2f, h + w * r.range(0.4f, 0.9f), d.role, d.z, order, d.priority);
            if (roof == 2) g.triangle(x - w / 2, h, w, w * 0.4f, r.chance(0.5f), false, d.role, d.z, order, d.priority);
            if (d.z == kNear && !r.chance(0.35f)) return;
            // Rows of lit windows
            float unit = 4 + 3 * d.scale;
            for (float y = 14; y < h - 10; y += unit * 2.4f) {
                bool lit = r.chance(0.2f + 0.5f * detail), bright = r.chance(0.35f);
                float l = x - w / 2 + 5 + unit * r.below(3), e = std::min(x + w / 2 - 5, l + unit * (1 + r.below(5)));
                if (lit && e > l + 2) g.rect(l, y, e, y + unit * 0.55f, bright ? Role::Sun : Role::BgA, d.z, order + 2, 3);
            }
        }

        void pine(float x, float h, Depth const& d, int order) {
            float w = h * 0.5f;
            g.rect(x - h * 0.03f, -2, x + h * 0.03f, h * 0.3f, d.role, d.z, order, d.priority);
            for (int i = 0; i < 3; ++i) {
                float y = h * (0.16f + 0.24f * i), tw = w * (1 - 0.27f * i), th = h * 0.38f;
                g.triangle(x - tw / 2, y, tw / 2, th, false, false, d.role, d.z, order, d.priority);
                g.triangle(x, y, tw / 2, th, true, false, d.role, d.z, order, d.priority);
                g.triangle(x, y, tw / 2, th, true, false, Role::Shade, d.z, order + 1, 3);
            }
        }

        void tree(float x, float h, Depth const& d, int order, Rng& r) {
            g.rect(x - h * 0.035f, -2, x + h * 0.035f, h * 0.65f, d.role, d.z, order, d.priority);
            float s = h * 0.55f;
            for (Vec v : {Vec {0, 0.72f}, Vec {-0.2f, 0.58f}, Vec {0.21f, 0.6f}, Vec {0.04f, 0.5f}}) {
                g.disc({x + v.x * h, h * v.y}, s * r.range(0.75f, 1.f), d.role, d.z, order, d.priority);
            }
            g.disc({x - 0.07f * h, h * 0.75f}, s * 0.62f, Role::Shine, d.z, order + 1, 3);
        }

        void hills(Depth const& d, float height, Rng rng) {
            for (float x = anchor(x0); x < x1 + 60; x += 100) {
                float w = rng.range(230, 300), h = std::min(112.f, height * rng.range(0.6f, 1.2f));
                if (taken(x, 30)) continue;
                auto& o = g.disc({x, 0}, 10, d.role, d.z, 0, d.priority);
                o.sx = w / 50;
                o.sy = h * 2 / 50;
            }
        }

        void chain(float x, float yTop, float length, Depth const& d, int order) {
            for (float y = yTop; y > yTop - length; y -= 13) {
                auto& o = g.ring({x, y}, 10, d.role, d.z, order, 3);
                o.sx *= 0.6f;
                o.sy *= 1.6f;
            }
        }

        // ------------------------------------------------------------ scenes
        void scene(Backdrop mode, Rng& rng) {
            Rng light = rng.fork(5);
            switch (mode) {
                case Backdrop::City: {
                    sun(middle(light), light.range(130, 175), light.range(100, 150), false, light);
                    stars(rng.fork(6), 150, 400, 75);
                    for (auto const& layer : kDepths) along(layer, rng.fork(layer.salt), 44 * layer.scale + 16, 96 * layer.scale + 22, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(40, 84) * (0.35f + 0.65f * d.scale), h = r.range(60, 205) * d.scale;
                        building(x, w, h, d, r.below(6) * 4, r);
                    });
                    break;
                }
                case Backdrop::Mountains:
                case Backdrop::Snow: {
                    bool snow = mode == Backdrop::Snow;
                    sun(middle(light), light.range(150, 185), light.range(80, 125), false, light);
                    if (snow) stars(rng.fork(6), 140, 400, 85);
                    for (auto const& layer : {kFarthest, kMiddle}) along(layer, rng.fork(layer.salt), 110 * layer.scale, 190 * layer.scale, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(210, 350) * d.scale, h = r.range(95, 205) * d.scale;
                        peak(x, w, h, d, r.below(8) * 4, snow);
                    });
                    along(kNearest, rng.fork(3), 24, 64, [&](float x, Rng& r, Depth const& d) {
                        float h = r.range(34, 76);
                        pine(x, h, d, r.below(6) * 2);
                    });
                    fog(rng.fork(8), per(420));
                    break;
                }
                case Backdrop::Forest: {
                    sun(middle(light), light.range(150, 190), light.range(80, 115), false, light);
                    hills(kFarthest, 100, rng.fork(1));
                    along(kMiddle, rng.fork(2), 42, 100, [&](float x, Rng& r, Depth const& d) {
                        bool conifer = r.chance(0.45f);
                        float h = r.range(75, 135);
                        int order = r.below(6) * 2;
                        if (conifer) pine(x, h * 1.15f, d, order);
                        else tree(x, h, d, order, r);
                    });
                    hills(kNearest, 22, rng.fork(3));
                    along(kNearest, rng.fork(4), 60, 170, [&](float x, Rng& r, Depth const& d) {
                        float h = r.range(40, 72);
                        tree(x, h, d, 4 + r.below(4) * 2, r);
                    });
                    shafts(rng.fork(9), 260, 130);
                    clouds(rng.fork(10), 160, 300);
                    break;
                }
                case Backdrop::Hills: {
                    sun(middle(light), light.range(130, 175), light.range(100, 150), false, light);
                    hills(kFarthest, 120, rng.fork(1));
                    hills(kMiddle, 72, rng.fork(2));
                    hills(kNearest, 32, rng.fork(3));
                    clouds(rng.fork(10), 150, 310);
                    break;
                }
                case Backdrop::Spires: {
                    sun(middle(light), light.range(120, 170), light.range(110, 160), false, light);
                    for (auto const& layer : kDepths) {
                        along(layer, rng.fork(layer.salt), 30 * layer.scale + 10, 88 * layer.scale + 12, [&](float x, Rng& r, Depth const& d) {
                            float w = r.range(26, 70) * d.scale, h = r.range(70, 220) * d.scale, angle = r.range(-9, 9);
                            shard({x, -4}, w, h, angle, d, r.below(8) * 4);
                        });
                    }
                    for (auto const& layer : {kFarthest, kMiddle}) along(layer, rng.fork(layer.salt + 20), 50, 150, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(24, 60) * d.scale, h = r.range(60, 190) * d.scale, angle = 180 + r.range(-6, 6);
                        shard({x, ceiling + 20}, w, h, angle, d, r.below(8) * 4);
                    });
                    fog(rng.fork(8), per(240));
                    break;
                }
                case Backdrop::Volcano: {
                    volcano(anchor(middle(light)), 150, light);
                    for (auto const& layer : {kFarthest, kMiddle}) along(layer, rng.fork(layer.salt), 110 * layer.scale, 220 * layer.scale, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(150, 300) * d.scale, h = r.range(50, 120) * d.scale;
                        peak(x, w, h, d, 24 + r.below(6) * 4, false);
                    });
                    along(kNearest, rng.fork(3), 24, 84, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(16, 34), h = r.range(24, 66), angle = r.range(-12, 12);
                        shard({x, -4}, w, h, angle, d, r.below(6) * 4);
                    });
                    fog(rng.fork(8), per(240));
                    break;
                }
                case Backdrop::Factory: {
                    sun(middle(light), light.range(130, 170), light.range(105, 150), false, light);
                    for (auto const& layer : kDepths) along(layer, rng.fork(layer.salt), 70 * layer.scale + 20, 150 * layer.scale + 30, [&](float x, Rng& r, Depth const& d) {
                        int order = r.below(6) * 6;
                        plant(x, d, order, r);
                    });
                    for (float y : {30.f, 42.f}) {  // pipes run between the buildings
                        g.rect(x0, y, x1, y + 7, Role::Near, kNear, -2, 2);
                        for (float x = x0 + 30; x < x1; x += 90) g.rect(x, y - 1.5f, x + 5, y + 8.5f, Role::Near, kNear, -1, 3);
                    }
                    fog(rng.fork(8), per(330));
                    break;
                }
                case Backdrop::Circuit: {
                    gridLines(60, Role::Far);
                    for (auto const& layer : {kFarthest, kMiddle}) along(layer, rng.fork(layer.salt), 60, 150, [&](float x, Rng& r, Depth const& d) { traces(x, d, r); });
                    for (int i = per(380); i > 0; --i) {
                        Vec p {rng.range(x0 + 60, x1 - 60), rng.range(60, 230)};
                        chip(p, rng);
                    }
                    along(kNearest, rng.fork(3), 40, 130, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(16, 46), h = r.range(14, 56);
                        g.rect(x - w / 2, -2, x + w / 2, h, d.role, d.z, 0, 2);
                        for (float px = x - w / 2 + 4; px < x + w / 2 - 3; px += 7) g.rect(px, h, px + 2, h + 6, d.role, d.z, 0, 3);
                    });
                    fog(rng.fork(8), per(330));
                    break;
                }
                case Backdrop::Retro: {
                    sun(middle(light), 125, 190, true, light);
                    stars(rng.fork(6), 150, 400, 70);
                    along(kMiddle, rng.fork(2), 90, 190, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(130, 240), h = r.range(44, 112);
                        int order = r.below(6) * 4;
                        peak(x, w, h, d, order, false);
                        for (int side : {-1, 1}) g.stroke({x + side * w / 2, 0}, {x, h}, 1.6f, Role::Sun, d.z, order + 2, 2);
                    });
                    // Glowing floor grid
                    for (float y = 2, gap = 4; y < 42; y += gap, gap *= 1.35f) g.rect(x0, y, x1, y + 1.2f, Role::BgA, kNear, 0, 2);
                    for (float x = x0; x < x1; x += 34) g.stroke({x, 0}, {x + 14, 42}, 1.1f, Role::BgA, kNear, 0, 3);
                    fog(rng.fork(8), per(420));
                    break;
                }
                case Backdrop::Cosmos: {
                    stars(rng.fork(6), 10, 420, 42);
                    for (int i = per(150); i > 0; --i) {  // nebula
                        Vec p {anchor(rng.range(x0, x1)), rng.range(30, 300)};
                        bool bright = rng.chance(0.4f);
                        float sx = rng.range(2.5f, 5.f), sy = rng.range(1.6f, 3.6f);
                        if (glow < 0.05f) break;
                        auto& o = g.orb(p, 60, bright ? Role::Light : Role::Haze, kMid, -15, 2);
                        o.sx = sx;
                        o.sy = sy;
                    }
                    Vec home {anchor(middle(light)), light.range(130, 152)};
                    planet(home, light.range(95, 155), true, kFarthest, light);
                    for (int i = per(700); i > 0; --i) {
                        Vec p {rng.range(x0 + 70, x1 - 70), rng.range(80, 290)};
                        float size = rng.range(22, 60);
                        bool ringed = rng.chance(0.4f);
                        planet(p, size, ringed, kMiddle, rng);
                    }
                    hills(kMiddle, 30, rng.fork(1));
                    hills(kNearest, 15, rng.fork(2));
                    along(kNearest, rng.fork(3), 60, 190, [&](float x, Rng& r, Depth const& d) {
                        for (int i = 0; i < 3; ++i) {
                            float w = r.range(9, 16), h = r.range(22, 60), angle = (i - 1) * 16.f + r.range(-4, 4);
                            shard({x + i * 7.f - 7, -4}, w, h, angle, d, 4 + i * 2);
                        }
                    });
                    break;
                }
                case Backdrop::Rings: {
                    int n = per(760);
                    for (int i = 0; i < n; ++i) {
                        Vec p {anchor(x0 + (x1 - x0) * (i + 0.5f) / n), rng.range(130, 152)};
                        if (taken(p.x, p.y)) continue;
                        for (int k = 0; k < 12; ++k) {  // rays
                            float t = (k * 30 + 10) * kPi / 180, c = std::cos(t), s = std::sin(t);
                            g.stroke({p.x + c * 60, p.y + s * 60}, {p.x + c * 430, p.y + s * 430}, 12, Role::Far, kFar, 0, 2);
                        }
                        float size = 300;
                        for (int k = 0; k < 5; ++k, size *= 0.72f) g.ring(p, size, k % 2 ? Role::BgA : Role::Far, kFar, 4 + k, 1);
                        g.disc(p, size * 0.8f, Role::Sun, kFar, 12, 1);
                        if (glow > 0.05f) g.orb(p, 305, Role::Light, kMid, -10, 1);
                    }
                    for (auto const& layer : {kMiddle, kNearest}) along(layer, rng.fork(layer.salt), 22, 60, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(22, 46) * d.scale, h = r.range(40, 150) * d.scale, angle = r.range(-5, 5);
                        shard({x, -4}, w, h, angle, d, r.below(6) * 4);
                    });
                    along(kMiddle, rng.fork(30), 26, 90, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(18, 40), h = r.range(50, 150);
                        shard({x, ceiling}, w, h, 180, d, 0);
                    });
                    break;
                }
                case Backdrop::Shards: {
                    sun(middle(light), light.range(130, 170), light.range(75, 115), false, light);
                    for (auto const& layer : kDepths) along(layer, rng.fork(layer.salt), 60 * layer.scale + 20, 170 * layer.scale + 20, [&](float x, Rng& r, Depth const& d) {
                        int n = 3 + r.below(3);  // a bundle of crystals
                        for (int i = 0; i < n; ++i) {
                            float t = i / (n - 1.f) * 2 - 1, h = r.range(95, 200) * d.scale * (1.15f - 0.55f * std::abs(t));
                            float w = h * r.range(0.16f, 0.26f), angle = t * 34 + r.range(-6, 6);
                            shard({x + t * 24 * d.scale, -8}, w, h, angle, d, (n - i) * 2);
                        }
                    });
                    along(kMiddle, rng.fork(30), 60, 170, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(16, 40), h = r.range(60, 170), angle = 180 + r.range(-14, 14);
                        shard({x, ceiling}, w, h, angle, d, 0);
                    });
                    fog(rng.fork(8), per(220));
                    break;
                }
                case Backdrop::Panels: {
                    for (auto const& layer : {kFarthest, kMiddle}) along(layer, rng.fork(layer.salt), 80, 190, [&](float x, Rng& r, Depth const& d) {
                        Vec p {x, r.range(30, 290)};
                        float size = r.range(46, 128) * d.scale;
                        int order = r.below(10) * 4;
                        auto tilted = [&](Vec at, float s, Role role, int o, uint8_t priority) { g.put(kBlock, at, s / 30, s / 30, role, d.z, o, priority).rot = 45; };
                        tilted({p.x + 5, p.y - 7}, size, Role::Shade, order, 3);
                        tilted(p, size, d.role, order + 1, d.priority);
                        if (r.chance(0.5f)) {
                            tilted(p, size * 0.82f, Role::BgA, order + 2, 3);
                            tilted(p, size * 0.78f, d.role, order + 3, 3);
                        }
                    });
                    for (float x = x0 - 60; x < x1 - 240; x += rng.range(150, 330)) {  // long diagonals
                        float w = rng.range(5, 34);
                        bool far = rng.chance(0.5f);
                        g.stroke({x, -10}, {x + 230, 450}, w, far ? Role::Far : Role::Mid, kFar, -10, 2);
                        g.stroke({x + w + 8, -10}, {x + w + 238, 450}, 1.5f, Role::BgA, kFar, -9, 3);
                    }
                    for (int i = per(330); i > 0; --i) {
                        Vec p {rng.range(x0 + 40, x1 - 40), rng.range(50, 260)};
                        dots(p, rng);
                    }
                    fog(rng.fork(8), per(400));
                    break;
                }
                case Backdrop::Bokeh: {
                    for (int i = per(34); i > 0; --i) {
                        Vec p {anchor(rng.range(x0, x1)) + rng.range(-25, 25), rng.range(10, 350)};
                        float size = rng.range(18, 96);
                        bool strong = rng.chance(0.75f), halo = rng.chance(0.4f);
                        if (taken(p.x, p.y)) continue;
                        g.disc(p, size, strong ? Role::Haze : Role::BgB, kMid, -16, 2);
                        if (halo) g.orb(p, size * 2, Role::Haze, kMid, -17, 3);
                    }
                    shafts(rng.fork(9), 130, 90);
                    hills(kFarthest, 84, rng.fork(1));
                    hills(kMiddle, 48, rng.fork(2));
                    hills(kNearest, 20, rng.fork(3));
                    stars(rng.fork(6), 100, 400, 70);
                    break;
                }
                case Backdrop::Ocean: {
                    shafts(rng.fork(9), 120, 110);
                    hills(kFarthest, 105, rng.fork(1));
                    along(kMiddle, rng.fork(2), 34, 92, [&](float x, Rng& r, Depth const& d) {
                        int const order = r.below(6) * 4;
                        if (r.chance(0.5f)) coral({x, -4}, r.range(26, 44), 90, 3, 8, d, order, r);
                        else seaweed(x, r.range(60, 150), 9, d, order, r);
                    });
                    hills(kNearest, 26, rng.fork(3));
                    along(kNearest, rng.fork(4), 46, 130, [&](float x, Rng& r, Depth const& d) {
                        Depth own = d;
                        own.role = r.chance(0.55f) ? Role::Accent : Role::Detail;
                        if (r.chance(0.5f)) coral({x, 4}, r.range(16, 27), 90, 3, 8, own, 4, r);
                        else for (int i = 0; i < 3; ++i) seaweed(x + i * 9.f, r.range(30, 80), 6, r.chance(0.4f) ? Depth {d.z, Role::Detail, d.scale, d.salt, d.priority} : d, 4, r);
                    });
                    for (int i = per(120); i > 0; --i) {  // a small school each time
                        Vec p {rng.range(x0 + 50, x1 - 50), rng.range(70, 300)};
                        float const size = rng.range(11, 24), side = rng.chance(0.5f) ? 1.f : -1.f;
                        Role const kind = rng.chance(0.45f) ? Role::Accent : Role::Detail;
                        for (int k = 0, n = 1 + rng.below(4); k < n; ++k) {
                            Vec q {p.x + k * size * 1.5f, p.y + rng.range(-14, 14)};
                            fish(q, size * rng.range(0.8f, 1.1f), side, kind);
                        }
                    }
                    bubbles(rng.fork(11), 70);
                    break;
                }
                case Backdrop::Candy: {
                    sun(middle(light), light.range(120, 150), light.range(110, 150), false, light);
                    hills(kFarthest, 120, rng.fork(1));
                    hills(kMiddle, 66, rng.fork(2));
                    along(kMiddle, rng.fork(5), 58, 130, [&](float x, Rng& r, Depth const& d) {
                        float const h = r.range(80, 150), size = r.range(38, 62);
                        if (r.chance(0.65f)) lollipop(x, h, size, d, 4 + r.below(5) * 8, r);
                        else cane(x, h, d, 4 + r.below(5) * 8);
                    });
                    hills(kNearest, 28, rng.fork(3));
                    along(kNearest, rng.fork(4), 50, 130, [&](float x, Rng& r, Depth const& d) {
                        float const w = r.range(20, 34);  // gumdrops
                        auto& o = g.disc({x, 12}, 10, r.chance(0.5f) ? Role::Detail : Role::BgA, d.z, 4, 2);
                        o.sx = w / 50;
                        o.sy = w * 1.5f / 50;
                        g.disc({x - w * 0.16f, 12 + w * 0.35f}, w * 0.22f, Role::Shine, d.z, 5, 3);
                    });
                    clouds(rng.fork(10), 150, 310);
                    break;
                }
                case Backdrop::Graveyard: {
                    stars(rng.fork(6), 150, 400, 80);
                    sun(middle(light), light.range(130, 165), light.range(130, 152), false, light);
                    hills(kFarthest, 80, rng.fork(1));
                    along(kMiddle, rng.fork(2), 80, 190, [&](float x, Rng& r, Depth const& d) {
                        float const h = r.range(34, 50);
                        coral({x, -4}, h, 90, 4, 9, d, r.below(5) * 4, r);  // a bare tree
                    });
                    hills(kNearest, 22, rng.fork(3));
                    along(kNearest, rng.fork(4), 34, 100, [&](float x, Rng& r, Depth const& d) {
                        if (r.chance(0.35f)) pumpkin({x, 18}, r.range(20, 34), d, 8);
                        else tomb(x, r.range(34, 58), d, 4, r);
                    });
                    for (int i = per(150); i > 0; --i) {
                        Vec p {rng.range(x0 + 40, x1 - 40), rng.range(130, 310)};
                        bat(p, rng.range(16, 34));
                    }
                    fog(rng.fork(8), per(260));
                    break;
                }
                case Backdrop::Village: {
                    stars(rng.fork(6), 120, 400, 62);
                    sun(middle(light), light.range(80, 110), light.range(120, 152), false, light);
                    along(kFarthest, rng.fork(1), 110, 190, [&](float x, Rng& r, Depth const& d) {
                        float const w = r.range(210, 330), h = r.range(95, 180);
                        peak(x, w, h, d, r.below(8) * 4, true, Role::Line);
                    });
                    along(kMiddle, rng.fork(2), 66, 130, [&](float x, Rng& r, Depth const& d) {
                        float const w = r.range(46, 72), h = r.range(34, 62);
                        house(x, w, h, d, r.below(5) * 8, r);
                    });
                    along(kNearest, rng.fork(3), 44, 120, [&](float x, Rng& r, Depth const& d) {
                        float const h = r.range(54, 96);
                        christmasTree(x, h, d, r.below(4) * 6, r);
                    });
                    g.rect(x0, -2, x1, 5, Role::Line, kNear, 40, 2);
                    for (int i = per(16); i > 0; --i) {  // snowflakes
                        Vec p {rng.range(x0, x1), rng.range(20, 380)};
                        float const size = rng.range(1.6f, 4.2f);
                        if (!taken(p.x, p.y)) g.disc(p, size, Role::Line, kMid, 50, 3);
                    }
                    break;
                }
                case Backdrop::Desert: {
                    sun(middle(light), light.range(160, 195), light.range(105, 140), false, light);
                    along(kFarthest, rng.fork(1), 170, 330, [&](float x, Rng& r, Depth const& d) {
                        float const h = r.range(90, 170);
                        peak(x, h * 1.9f, h, d, r.below(6) * 4, false);
                        for (float y = 14; y < h - 12; y += 14) {  // courses of stone
                            float const half = 0.95f * (h - y) - 2;
                            g.rect(x - half, y, x + half, y + 1.2f, Role::Shade, d.z, 26, 3);
                        }
                    });
                    hills(kMiddle, 62, rng.fork(2));
                    along(kMiddle, rng.fork(5), 90, 210, [&](float x, Rng& r, Depth const& d) { cactus(x, r.range(70, 112), d, 4, r); });
                    hills(kNearest, 26, rng.fork(3));
                    along(kNearest, rng.fork(4), 70, 190, [&](float x, Rng& r, Depth const& d) { cactus(x, r.range(38, 72), {d.z, Role::Detail, d.scale, d.salt, d.priority}, 4, r); });
                    break;
                }
                case Backdrop::Void: {
                    stars(rng.fork(6), 20, 420, 78);
                    nullSign({anchor(middle(light)), light.range(135, 150)}, light.range(170, 205), Role::Sun, kFar, -50, 1);
                    for (auto const& layer : kDepths) along(layer, rng.fork(layer.salt), 70 * layer.scale + 16, 170 * layer.scale + 30, [&](float x, Rng& r, Depth const& d) {
                        float const w = r.range(26, 62) * d.scale, h = r.range(80, 215) * d.scale;
                        monolith(x, r.chance(0.3f) ? r.range(25, 90) : -2.f, w, h, d, r.below(8) * 4, r);
                    });
                    for (int i = per(230); i > 0; --i) {
                        Vec const p {rng.range(x0 + 50, x1 - 50), rng.range(190, 340)};
                        float const size = rng.range(16, 44);
                        nullSign(p, size, Role::BgA, kMid, 40, 2);
                    }
                    for (float y = 12; y < 420; y += 34) g.rect(x0, y, x1, y + 0.8f, Role::Mid, kFar, -55, 3);
                    break;
                }
                case Backdrop::Liminal: {
                    // The same empty room over and over, every row a little closer
                    for (float y = 262; y < 420; y += 46) g.rect(x0, y, x1, y + 3, Role::Far, kFar, -20, 2);
                    for (float x = x0 + 50; x < x1 - 40; x += 118) doorway(x, 60, 168, kFarthest, 4, light.chance(0.2f));
                    float const shift = light.range(40, 120);
                    for (float x = x0 + shift; x < x1 - 60; x += 236) if (!light.chance(0.2f)) doorway(x, 70, 128, kMiddle, 8, light.chance(0.15f));
                    for (float x = x0 + shift + 118; x < x1 - 30; x += 236) {
                        if (taken(x, 45)) continue;
                        g.rect(x - 8, -2, x + 8, ceiling + 75, Role::Mid, kMid, 4, 1);
                        g.rect(x + 2, -2, x + 8, ceiling + 75, Role::Shade, kMid, 5, 3);
                    }
                    along(kNearest, rng.fork(3), 150, 380, [&](float x, Rng& r, Depth const& d) {
                        float const w = r.range(12, 26);  // forgotten boxes
                        g.rect(x - w / 2, -2, x + w / 2, w, d.role, d.z, 0, 2);
                        g.rect(x - w / 2, w - 1.5f, x + w / 2, w, Role::Cloud, d.z, 1, 3);
                    });
                    for (int i = per(210); i > 0; --i) {
                        Vec const p {rng.range(x0 + 70, x1 - 70), rng.range(40, 320)};
                        glitch(p, rng);
                    }
                    fog(rng.fork(8), per(260));
                    break;
                }
                case Backdrop::Circles: {
                    for (float x = x0 - 40; x < x1 + 200; x += 420) {  // triangles that fade into the distance
                        for (float h : {240.f, 120.f, 48.f}) for (int side : {-1, 1}) {
                            if (!taken(x + side * h / 2, h / 2)) g.stroke({x + side * h, 0}, {x, h}, 3, Role::Far, kFar, -45, 2);
                        }
                    }
                    for (float y : {12.f, 42.f, 100.f, 210.f}) g.rect(x0, y, x1, y + 2.4f, Role::Far, kFar, -45, 2);
                    int const n = per(820);
                    for (int i = 0; i < n; ++i) {
                        Vec const p {anchor(x0 + (x1 - x0) * (i + 0.5f) / n), light.range(130, 150)};
                        if (taken(p.x, p.y)) continue;
                        for (int k = 0; k < 9; ++k) g.ring(p, 290.f - k * 31, k % 3 == 2 ? Role::Sun : Role::BgA, kFar, -30 + k, k < 5 ? 1 : 2);
                        if (glow > 0.05f) g.orb(p, 305, Role::Light, kMid, -10, 1), g.orb(p, 120, Role::Haze, kMid, -9, 2);
                    }
                    for (auto const& layer : {kMiddle, kNearest}) along(layer, rng.fork(layer.salt), 110 * layer.scale + 30, 260 * layer.scale + 40, [&](float x, Rng& r, Depth const& d) {
                        float const size = r.range(0.9f, 2.1f) * (d.z == kMid ? 1.f : 0.7f), up = r.chance(0.3f) ? r.range(60, 200) : r.range(-6, 16);
                        int const order = 4 + r.below(5) * 2;
                        auto& o = g.put(85 + r.below(2), {x, up}, size, size, d.role, d.z, order, d.priority);
                        o.rot = r.range(0, 45);
                    });
                    stars(rng.fork(6), 30, 400, 95);
                    fog(rng.fork(8), per(260));
                    break;
                }
                case Backdrop::Words: {
                    static constexpr std::array kWords {"LOVE", "ONE MORE TRY", "SO CLOSE", "DON'T STOP", "AGAIN!", "99%", ">.<", "NO WAY", "JUMP!", "MY HEART", "ALMOST", "GG", "WHY?!", "FOR YOU", "KEEP GOING", "FANTASY"};
                    auto wide = [](char const* word, float scale) { return static_cast<float>(std::strlen(word)) * 19 * scale; };
                    int last = -1;
                    auto next = [&](Rng& r) {
                        int i = r.below(static_cast<int>(kWords.size()));
                        if (i == last) i = (i + 1) % static_cast<int>(kWords.size());
                        return kWords[static_cast<size_t>(last = i)];
                    };
                    // Torn black paper along the top, with words on it. The game draws text below the blocks of the
                    // same layer, so words are always one layer in front of what they are on.
                    float const edge = ceiling - 95;
                    Rng wall = rng.fork(1);
                    for (float x = x0; x < x1 - 1;) {
                        float const e = x1 - x < 210 ? x1 : x + 180;
                        if (!takenColumn(x, e)) g.rect(x, edge, e, std::max(top, 700.f) + 250, Role::Fill, kMid, 10, 1);
                        x = e;
                    }
                    along(kMiddle, rng.fork(2), 13, 30, [&](float x, Rng& r, Depth const& d) {
                        float const h = r.chance(0.2f) ? r.range(50, 78) : r.range(18, 46);
                        if (!taken(x, edge)) shard({x, edge + 4}, r.range(18, 34), h, 180 + r.range(-24, 24), {d.z, Role::Fill, d.scale, d.salt, d.priority}, 8);
                    });
                    for (float y = edge + 12; y < edge + 160; y += wall.range(14, 24)) for (int side : {-1, 1}) {  // also torn at the ends
                        float const x = side < 0 ? x0 : x1;
                        if (!taken(x, y)) shard({x - side * 4.f, y}, wall.range(18, 30), wall.range(16, 44), side * wall.range(75, 105), {kMid, Role::Fill, 1, 0, 1}, 8);
                    }
                    for (int row = 0; row < 4; ++row) for (float x = x0 + wall.range(10, 60); x < x1 - 60;) {
                        float const y = edge + 22 + row * 30;
                        if (wall.chance(0.2f)) {
                            if (!taken(x, y)) g.heart({x + 14, y}, wall.range(18, 28), Role::Sky, kMid, 20, 2);
                            x += 48;
                            continue;
                        }
                        auto const word = next(wall);
                        float const scale = wall.range(0.45f, 0.95f), w = wide(word, scale);
                        if (!taken(x + w / 2, y)) g.words(word, {x + w / 2, y}, scale, wall.range(-7, 7), Role::Sky, kNear, 20, 2);
                        x += w + wall.range(10, 24);
                    }
                    // Large and pale in the air
                    Rng air = rng.fork(3);
                    for (float x = x0 + air.range(40, 160); x < x1 - 60;) {
                        float const y = air.range(60, 190);
                        bool const heart = air.chance(0.5f);
                        if (heart) {
                            float const size = air.range(50, 105);
                            if (!taken(x, y)) g.heart({anchor(x), y}, size, Role::Far, kFar, 5, 1);
                            x += size + air.range(60, 200);
                        } else {
                            auto const word = next(air);
                            float const scale = std::min(air.range(1.f, 1.7f), 10.f / std::strlen(word)), w = wide(word, scale);
                            if (!taken(x + w / 2, y)) g.words(word, {x + w / 2, y}, scale, air.range(-12, 12), Role::Far, kMid, 5, 1);
                            x += w + air.range(60, 200);
                        }
                    }
                    for (auto const& layer : {kMiddle, kNearest}) along(layer, rng.fork(10 + layer.salt), 12, 34, [&](float x, Rng& r, Depth const& d) {
                        float const h = (r.chance(0.2f) ? r.range(80, 130) : r.range(30, 75)) * d.scale;
                        shard({x, -8}, r.range(20, 40) * d.scale + 6, h, r.range(-26, 26), d, r.below(4) * 2);
                    });
                    break;
                }
                case Backdrop::Prison: {
                    for (auto const& layer : {kFarthest, kMiddle}) along(layer, rng.fork(layer.salt), 130 * layer.scale + 20, 210 * layer.scale + 20, [&](float x, Rng& r, Depth const& d) {
                        float w = 34 * d.scale;
                        g.rect(x - w / 2, -2, x + w / 2, ceiling + 75, d.role, d.z, 4, d.priority);
                        g.rect(x + w * 0.1f, -2, x + w / 2, ceiling + 75, Role::Shade, d.z, 5, 3);
                        for (float y : {0.f, 235.f}) g.rect(x - w * 0.8f, y, x + w * 0.8f, y + 12, d.role, d.z, 6, d.priority);
                        bool opening = r.chance(0.7f);
                        Vec p {x + r.range(60, 90), r.range(125, 185)};
                        if (d.z == kFar && opening) window(p, r);
                    });
                    along(kMiddle, rng.fork(40), 70, 210, [&](float x, Rng& r, Depth const& d) {
                        float len = r.range(90, 250);
                        chain(x, ceiling, len, d, 8);
                        g.put(1000, {x, ceiling - 6 - len}, 0.45f, 0.45f, d.role, d.z, 8, 3).rot = 90;  // hook
                    });
                    along(kNearest, rng.fork(3), 46, 150, [&](float x, Rng& r, Depth const& d) {
                        float w = r.range(14, 40), h = r.range(12, 44);
                        g.rect(x - w / 2, -2, x + w / 2, h, d.role, d.z, 0, 2);
                    });
                    fog(rng.fork(8), per(330));
                    break;
                }
            }
        }

        // ------------------------------------------------------------ larger props
        /// The sign for nothing: a circle with a line through it
        void nullSign(Vec p, float size, Role role, int8_t z, int order, uint8_t priority) {
            if (taken(p.x, p.y)) return;
            for (float s : {1.f, 0.96f, 0.92f}) g.ring(p, size * s, role, z, order, priority);
            float const reach = size * 0.64f, c = std::cos(kPi / 3), s = std::sin(kPi / 3);
            g.stroke({p.x - c * reach, p.y - s * reach}, {p.x + c * reach, p.y + s * reach}, std::max(1.4f, size * 0.045f), role, z, order, priority);
        }

        /// A dark slab with one bright edge
        void monolith(float x, float y, float w, float h, Depth const& d, int order, Rng& r) {
            g.rect(x - w / 2, y, x + w / 2, y + h, d.role, d.z, order, d.priority);
            g.rect(x + w * 0.15f, y, x + w / 2, y + h, Role::Shade, d.z, order + 1, 3);
            float const line = 0.6f + d.scale;
            if (r.chance(0.7f)) g.rect(x - w / 2, y, x - w / 2 + line, y + h, Role::BgA, d.z, order + 2, 3);
            if (r.chance(0.7f)) g.rect(x - w / 2, y + h - line, x + w / 2, y + h, Role::BgA, d.z, order + 2, 3);
        }

        /// An open door in a frame. Behind most of them is nothing, behind some is light.
        void doorway(float x, float w, float h, Depth const& d, int order, bool bright) {
            if (taken(x, 45)) return;
            float const side = w * 0.14f;
            g.rect(x - w / 2, -2, x + w / 2, h, d.role, d.z, order, d.priority);
            g.rect(x - w / 2 + side, -2, x + w / 2 - side, h - side, bright ? Role::Sun : Role::Near, d.z, order + 1, 2);
            // The rooms behind it get smaller and smaller
            float inner = w - 2 * side, high = h - side;
            for (int i = 0; i < 2 && !bright; ++i) {
                inner *= 0.62f, high *= 0.76f;
                g.rect(x - inner / 2, -2, x + inner / 2, high, i ? Role::Near : d.role, d.z, order + 2 + i, 3);
            }
            if (bright && glow > 0.05f) g.orb({x, h * 0.45f}, w * 2, Role::Light, kMid, -10, 3);
        }

        /// Torn strips of the picture
        void glitch(Vec p, Rng& r) {
            if (taken(p.x, p.y)) return;
            float y = p.y;
            for (int i = 0, n = 4 + r.below(5); i < n; ++i) {
                float const w = r.range(10, 74), h = r.range(1.2f, 5), x = p.x + r.range(-26, 26), kind = r.unit();
                g.rect(x - w / 2, y, x + w / 2, y + h, kind < 0.3f ? Role::Sun : kind < 0.65f ? Role::Near : Role::Cloud, kMid, 46, 3);
                y += h + r.range(0.5f, 6);
            }
        }

        /// An ellipse
        void oval(Vec p, float w, float h, Role role, int8_t z, int order, uint8_t priority, float rot = 0) {
            auto& o = g.disc(p, 10, role, z, order, priority);
            o.sx = w / 50;
            o.sy = h / 50;
            o.rot = rot;
        }

        /// Branches that split up: corals and bare trees.
        void coral(Vec p, float length, float angle, int depth, float w, Depth const& d, int order, Rng& r) {
            float const rad = angle * kPi / 180;
            Vec const q {p.x + std::cos(rad) * length, p.y + std::sin(rad) * length};
            g.stroke(p, q, w, d.role, d.z, order, depth > 1 ? d.priority : 3);
            g.disc(q, w * 1.05f, d.role, d.z, order, 3);
            if (!depth) return;
            float const spread = r.range(18, 34), turn = r.range(-8, 8), shorter = r.range(0.66f, 0.82f);
            for (float side : {-1.f, 1.f}) coral(q, length * shorter, angle + side * spread + turn, depth - 1, w * 0.68f, d, order, r);
        }

        void seaweed(float x, float h, float w, Depth const& d, int order, Rng& r) {
            float const phase = r.range(0, 6), bend = r.range(5, 11);
            Vec p {x, -3};
            for (float y = 0; y < h; y += 13) {
                float const k = 1 - y / h;
                Vec const q {x + std::sin(phase + y * 0.055f) * bend * (1.2f - k), y + 13};
                g.stroke(p, q, std::max(1.5f, w * (0.3f + 0.7f * k)), d.role, d.z, order, d.priority);
                g.disc(q, std::max(1.5f, w * (0.3f + 0.7f * k)), d.role, d.z, order, 3);
                p = q;
            }
        }

        void fish(Vec p, float size, float side, Role role) {
            if (taken(p.x, p.y)) return;
            oval(p, size, size * 0.56f, role, kMid, 40, 2);
            float const left = side > 0 ? p.x - size * 0.8f : p.x + size * 0.4f;  // it swims to the other side
            g.triangle(left, p.y, size * 0.4f, size * 0.3f, side > 0, false, role, kMid, 40, 2);
            g.triangle(left, p.y - size * 0.3f, size * 0.4f, size * 0.3f, side > 0, true, role, kMid, 40, 2);
            g.disc({p.x + side * size * 0.28f, p.y + size * 0.07f}, size * 0.13f, Role::Line, kMid, 41, 3);
        }

        void bubbles(Rng rng, float spacing) {
            for (int i = per(spacing); i > 0; --i) {
                Vec p {rng.range(x0 + 20, x1 - 20), rng.range(20, 260)};
                for (int k = 0, n = 2 + rng.below(4); k < n; ++k) {  // a trail going up
                    float const size = rng.range(3, 11);
                    if (!taken(p.x, p.y)) {
                        g.ring(p, size, Role::Line, kMid, 44, 3);
                        g.disc({p.x - size * 0.18f, p.y + size * 0.18f}, size * 0.2f, Role::Line, kMid, 44, 3);
                    }
                    p.x += rng.range(-6, 6);
                    p.y += rng.range(11, 22);
                }
            }
        }

        void lollipop(float x, float h, float size, Depth const& d, int order, Rng& r) {
            if (taken(x, h)) return;
            g.rect(x - 2.4f, -2, x + 2.4f, h, Role::Line, d.z, order, 2);
            bool const odd = r.chance(0.5f);
            for (int i = 0; i < 5; ++i) g.disc({x, h}, size * (1 - i * 0.2f), (i % 2 == 0) == odd ? Role::Detail : Role::Line, d.z, order + 1 + i, 2);
            oval({x - size * 0.2f, h + size * 0.24f}, size * 0.3f, size * 0.14f, Role::Shine, d.z, order + 6, 3, -40);
        }

        /// A candy cane: white with stripes
        void cane(float x, float h, Depth const& d, int order) {
            if (taken(x, h)) return;
            float const w = 9, bow = 15;
            auto piece = [&](Vec a, Vec b, bool colour) {
                g.stroke(a, b, w, colour ? Role::Detail : Role::Line, d.z, order, 2);
                g.disc(b, w, colour ? Role::Detail : Role::Line, d.z, order, 3);
            };
            bool colour = false;
            Vec p {x, -2};
            for (float y = 10; y < h; y += 12, colour = !colour) piece(p, {x, y}, colour), p = {x, y};
            for (int i = 1; i <= 6; ++i, colour = !colour) {
                float const t = i * 34 * kPi / 180;
                Vec const q {x + bow - std::cos(t) * bow, p.y + 0.f};
                Vec const at {q.x, h - 6 + std::sin(t) * bow};
                piece(p, at, colour);
                p = at;
            }
        }

        void tomb(float x, float h, Depth const& d, int order, Rng& r) {
            if (r.chance(0.35f)) {  // a cross
                float const w = h * 0.17f;
                g.rect(x - w / 2, -2, x + w / 2, h, d.role, d.z, order, 2);
                g.rect(x - h * 0.3f, h * 0.6f, x + h * 0.3f, h * 0.6f + w, d.role, d.z, order, 2);
                return;
            }
            float const w = h * 0.68f;
            g.rect(x - w / 2, -2, x + w / 2, h - w / 2, d.role, d.z, order, 2);
            g.disc({x, h - w / 2}, w, d.role, d.z, order, 2);
            g.rect(x - w * 0.25f, h * 0.5f, x + w * 0.25f, h * 0.5f + 2, Role::BgA, d.z, order + 1, 3);
            g.rect(x - w * 0.18f, h * 0.36f, x + w * 0.18f, h * 0.36f + 2, Role::BgA, d.z, order + 1, 3);
        }

        void pumpkin(Vec p, float size, Depth const& d, int order) {
            g.rect(p.x - size * 0.06f, p.y + size * 0.3f, p.x + size * 0.06f, p.y + size * 0.58f, Role::Detail, d.z, order, 3);
            for (float side : {-0.28f, 0.28f, 0.f}) oval({p.x + side * size, p.y}, size * 0.62f, size * 0.8f, Role::Line, d.z, order + 1, 2);
            for (float side : {-1.f, 1.f}) {  // eyes
                float const ex = p.x + side * size * 0.2f;
                g.triangle(ex - size * 0.1f, p.y + size * 0.04f, size * 0.1f, size * 0.17f, false, false, Role::Fill, d.z, order + 2, 3);
                g.triangle(ex, p.y + size * 0.04f, size * 0.1f, size * 0.17f, true, false, Role::Fill, d.z, order + 2, 3);
            }
            g.rect(p.x - size * 0.28f, p.y - size * 0.2f, p.x + size * 0.28f, p.y - size * 0.09f, Role::Fill, d.z, order + 2, 3);
            g.rect(p.x - size * 0.05f, p.y - size * 0.14f, p.x + size * 0.05f, p.y - size * 0.09f, Role::Line, d.z, order + 3, 3);
            if (glow > 0.05f) g.orb(p, size * 2.4f, Role::Light, d.z, -10, 3);
        }

        void bat(Vec p, float size) {
            if (taken(p.x, p.y)) return;
            oval(p, size * 0.2f, size * 0.34f, Role::Fill, kMid, 44, 2);
            for (float side : {-1.f, 1.f}) {
                Vec const tip {p.x + side * size * 0.62f, p.y + size * 0.06f}, joint {p.x + side * size * 0.3f, p.y + size * 0.26f};
                g.stroke(p, joint, size * 0.15f, Role::Fill, kMid, 44, 2);
                g.stroke(joint, tip, size * 0.1f, Role::Fill, kMid, 44, 2);
                for (float k : {0.16f, 0.32f, 0.48f}) g.triangle(p.x + side * k * size - size * 0.08f, p.y - size * 0.02f, size * 0.16f, size * 0.24f, side > 0, true, Role::Fill, kMid, 44, 3);
                g.triangle(p.x + (side > 0 ? 0.01f : -0.09f) * size, p.y + size * 0.14f, size * 0.08f, size * 0.12f, side < 0, false, Role::Fill, kMid, 44, 3);
            }
        }

        void house(float x, float w, float h, Depth const& d, int order, Rng& r) {
            float const roof = w * 0.5f, over = 5;
            g.rect(x - w / 2, -2, x + w / 2, h, d.role, d.z, order, d.priority);
            for (bool right : {false, true}) {
                g.triangle(right ? x : x - w / 2 - over, h, w / 2 + over, roof + 4, right, false, Role::Line, d.z, order + 1, d.priority);  // snow
                g.triangle(right ? x : x - w / 2 + 2, h, w / 2 - 2, roof - 5, right, false, d.role, d.z, order + 2, 2);
            }
            g.rect(x + w * 0.2f, h + roof * 0.3f, x + w * 0.34f, h + roof * 1.05f, d.role, d.z, order, 2);
            g.rect(x + w * 0.18f, h + roof * 1.05f, x + w * 0.36f, h + roof * 1.05f + 3, Role::Line, d.z, order, 3);
            for (float side : {-1.f, 1.f}) {
                if (!r.chance(0.8f)) continue;
                float const c = x + side * w * 0.26f;
                g.rect(c - 6, h * 0.42f, c + 6, h * 0.42f + 12, Role::Sun, d.z, order + 3, 2);
                g.rect(c - 0.7f, h * 0.42f, c + 0.7f, h * 0.42f + 12, d.role, d.z, order + 4, 3);
                if (glow > 0.05f) g.orb({c, h * 0.42f + 6}, 34, Role::Light, d.z, -10, 3);
            }
            g.rect(x - 4.5f, -2, x + 4.5f, h * 0.4f, Role::Shade, d.z, order + 3, 3);
        }

        void christmasTree(float x, float h, Depth const& d, int order, Rng& r) {
            g.rect(x - h * 0.04f, -2, x + h * 0.04f, h * 0.2f, d.role, d.z, order, 2);
            for (int i = 0; i < 3; ++i) {
                float const y = h * (0.14f + 0.24f * i), half = h * (0.3f - 0.075f * i), th = h * 0.36f;
                g.triangle(x - half, y, half, th, false, false, Role::Detail, d.z, order + 1, 2);
                g.triangle(x, y, half, th, true, false, Role::Detail, d.z, order + 1, 2);
                g.triangle(x, y, half, th, true, false, Role::Shade, d.z, order + 2, 3);
                for (float k : {-0.6f, 0.f, 0.6f}) {  // balls and snow
                    float const px = x + k * half, dy = r.range(2, 6);
                    g.disc({px, y + dy}, h * 0.055f, r.chance(0.5f) ? Role::Sun : Role::Line, d.z, order + 3, 3);
                }
            }
            g.put(3804, {x, h * 0.99f}, h * 0.006f, h * 0.006f, Role::Sun, d.z, order + 4, 2);
            if (glow > 0.05f) g.orb({x, h * 0.99f}, h * 0.5f, Role::Light, d.z, -10, 3);
        }

        void cactus(float x, float h, Depth const& d, int order, Rng& r) {
            float const w = h * 0.17f;
            auto tube = [&](Vec a, Vec b, float width) {
                g.stroke(a, b, width, d.role, d.z, order, d.priority);
                g.disc(b, width, d.role, d.z, order, 3);
            };
            tube({x, -2}, {x, h}, w);
            for (float side : {-1.f, 1.f}) {
                float const y = h * r.range(0.32f, 0.56f), up = h * r.range(0.22f, 0.34f), out = w * r.range(1.4f, 1.9f);
                tube({x, y}, {x + side * out, y}, w * 0.75f);
                tube({x + side * out, y}, {x + side * out, y + up}, w * 0.75f);
            }
            g.rect(x + w * 0.12f, 0, x + w * 0.3f, h * 0.96f, Role::Shade, d.z, order + 1, 3);
        }

        void volcano(float x, float h, Rng& r) {
            if (taken(x, 60)) return;
            // A cut-off cone with a burning crater and lava running down
            g.triangle(x - 190, -2, 160, h, false, false, Role::Far, kFar, 20, 1);
            g.triangle(x + 30, -2, 160, h, true, false, Role::Far, kFar, 20, 1);
            g.rect(x - 30.5f, -2, x + 30.5f, h - 2, Role::Far, kFar, 20, 1);
            g.triangle(x + 30, -2, 160, h, true, false, Role::Shade, kFar, 21, 2);
            auto& pool = g.disc({x, h - 2}, 10, Role::Sun, kFar, 22, 1);
            pool.sx = 1.16f;
            pool.sy = 0.2f;
            for (int i = 0; i < 4; ++i) {
                Vec p {x - 20 + i * 13.f, h - 4};
                float drift = (i - 1.5f) * 9;
                for (int k = 0, n = 3 + r.below(3); k < n; ++k) {
                    Vec q {p.x + drift + r.range(-9, 9), p.y - r.range(15, 30)};
                    g.stroke(p, q, 4.5f - k * 0.6f, Role::Sun, kFar, 23, 2);
                    p = q;
                }
            }
            if (glow > 0.05f) {
                g.orb({x, h}, 300, Role::Light, kMid, -10, 1);
                g.orb({x, h + 30}, 160, Role::Haze, kMid, -10, 2);
            }
            for (int i = 0; i < 9; ++i) {  // smoke
                g.disc({x + i * 11.f + r.range(-12, 12), h + 26 + i * 17.f}, 34 + i * 7.f, i % 2 ? Role::Far : Role::Mid, kFar, 10 - i, 2);
            }
        }

        void clouds(Rng rng, float low, float high) {
            for (int i = per(330); i > 0; --i) {
                Vec p {rng.range(x0 + 60, x1 - 60), rng.range(low, high)};
                float s = rng.range(0.6f, 1.2f);
                if (taken(p.x, p.y)) continue;
                for (Vec v : {Vec {-34, 0}, Vec {-12, 11}, Vec {14, 8}, Vec {36, -1}}) g.disc({p.x + v.x * s, p.y + v.y * s}, 34 * s, Role::Cloud, kFar, -30, 2);
                g.rect(p.x - 36 * s, p.y - 16.5f * s, p.x + 38 * s, p.y - 2 * s, Role::Cloud, kFar, -30, 2);
            }
        }

        void planet(Vec p, float size, bool ringed, Depth const& d, Rng& rng) {
            if (taken(p.x, p.y)) return;
            g.disc(p, size, d.z == kFar ? Role::Sun : Role::BgA, d.z, 30, 1);
            for (int i = 0; i < 4; ++i) {  // craters
                float t = rng.range(0, 2 * kPi), r = rng.range(0.05f, 0.3f) * size;
                g.disc({p.x + std::cos(t) * r, p.y + std::sin(t) * r}, size * rng.range(0.08f, 0.2f), Role::Shade, d.z, 31, 3);
            }
            // Night side
            for (int i = 1; i <= 3; ++i) g.disc({p.x + size * 0.045f * i, p.y - size * 0.045f * i}, size * (1 - 0.09f * i), Role::Shade, d.z, 32, 3);
            if (ringed) {
                for (float k : {1.f, 1.16f}) {
                    auto& o = g.ring(p, 10, Role::BgA, d.z, 34, 2);
                    o.sx = std::min(size * 1.6f * k, 280.f) / 50;
                    o.sy = size * 0.38f * k / 50;
                    o.rot = -18;
                }
            }
            if (glow > 0.05f && d.z == kFar) g.orb(p, std::min(size * 1.9f, 305.f), Role::Light, kMid, -10, 1);
        }

        void plant(float x, Depth const& d, int order, Rng& r) {
            float s = 0.35f + 0.65f * d.scale;
            switch (r.below(4)) {
                case 0: {  // chimneys with smoke
                    for (int i = 0, n = 1 + r.below(3); i < n; ++i) {
                        float cx = x + i * 24 * s, h = r.range(100, 185) * d.scale, w = 13 * s;
                        g.rect(cx - w / 2, -2, cx + w / 2, h, d.role, d.z, order, d.priority);
                        g.rect(cx - w * 0.7f, h - 6, cx + w * 0.7f, h, d.role, d.z, order, d.priority);
                        g.rect(cx - w / 2, h * 0.72f, cx + w / 2, h * 0.72f + 5 * s, Role::BgA, d.z, order + 1, 3);
                        if (d.z == kNear) continue;
                        for (int k = 0; k < 5; ++k) g.disc({cx + k * 8 * s, h + 10 + k * 12 * s}, (14 + k * 6) * s, Role::Far, d.z, order - 1 - k, 3);
                    }
                    break;
                }
                case 1: {  // tank
                    float w = r.range(50, 86) * s, h = r.range(50, 100) * d.scale;
                    g.rect(x - w / 2, -2, x + w / 2, h, d.role, d.z, order, d.priority);
                    auto& dome = g.disc({x, h}, 10, d.role, d.z, order, d.priority);
                    dome.sx = w / 50;
                    dome.sy = w * 0.4f / 50;
                    for (int i = 1; i < 4; ++i) g.rect(x - w / 2, h * i / 4, x + w / 2, h * i / 4 + 2, Role::Shade, d.z, order + 1, 3);
                    g.rect(x + w * 0.2f, -2, x + w / 2, h, Role::Shade, d.z, order + 1, 3);
                    break;
                }
                case 2: {  // lattice tower
                    float w = 34 * s, h = r.range(110, 200) * d.scale, t = 3.5f * s;
                    for (int side : {-1, 1}) g.rect(x + side * w / 2 - t / 2, -2, x + side * w / 2 + t / 2, h, d.role, d.z, order, d.priority);
                    for (float y = 0; y + w <= h + 1; y += w) {
                        g.stroke({x - w / 2, y}, {x + w / 2, y + w}, t * 0.7f, d.role, d.z, order, 3);
                        g.stroke({x + w / 2, y}, {x - w / 2, y + w}, t * 0.7f, d.role, d.z, order, 3);
                        g.rect(x - w / 2, y + w - t / 2, x + w / 2, y + w + t / 2, d.role, d.z, order, 3);
                    }
                    break;
                }
                default: {  // hall with a saw-tooth roof
                    float w = 30 * s, h = r.range(40, 80) * d.scale;
                    int n = 2 + r.below(3);
                    float left = x - n * w / 2;
                    g.rect(left, -2, left + n * w, h, d.role, d.z, order, d.priority);
                    for (int i = 0; i < n; ++i) {
                        g.triangle(left + i * w, h, w, w * 0.6f, false, false, d.role, d.z, order, d.priority);
                        bool lit = r.chance(0.6f), bright = r.chance(0.5f);
                        if (lit) g.rect(left + (i + 0.25f) * w, h * 0.55f, left + (i + 0.75f) * w, h * 0.78f, bright ? Role::Sun : Role::BgA, d.z, order + 1, 3);
                    }
                }
            }
        }

        void gridLines(float step, Role role) {
            float height = std::min(top, 900.f);
            for (float x = std::ceil(x0 / step) * step; x < x1; x += step) if (!taken(x, 45)) g.rect(x - 0.6f, 0, x + 0.6f, height, role, kFar, -20, 2);
            for (float y = step; y < height; y += step) g.rect(x0, y - 0.6f, x1, y + 0.6f, role, kFar, -20, 2);
        }

        /// A bundle of parallel conductors with one bend, ending in solder points.
        void traces(float x, Depth const& d, Rng& r) {
            bool down = r.chance(0.4f);
            float from = down ? ceiling : 0.f, dir = down ? -1.f : 1.f, side = r.chance(0.5f) ? 1.f : -1.f;
            float h1 = r.range(30, 150), bend = r.range(24, 70), h2 = r.range(16, 80), w = 2.6f * d.scale + 0.6f;
            for (int i = 0, n = 2 + r.below(3); i < n; ++i) {
                float px = x + side * 9 * i;
                Vec p0 {px, from}, p1 {px, from + dir * (h1 - 3.7f * i)}, p2 {p1.x + side * bend, p1.y + dir * bend}, p3 {p2.x, p2.y + dir * (h2 + i * 12)};
                g.stroke(p0, p1, w, d.role, d.z, 2, 2);
                g.stroke(p1, p2, w, d.role, d.z, 2, 2);
                g.stroke(p2, p3, w, d.role, d.z, 2, 2);
                for (Vec j : {p1, p2}) g.disc(j, w * 1.05f, d.role, d.z, 2, 3);
                g.disc(p3, w * 4, r.chance(0.35f) ? Role::Sun : Role::BgA, d.z, 4, 2);
                g.disc(p3, w * 2, Role::Far, d.z, 5, 3);
            }
        }

        void chip(Vec p, Rng& r) {
            float s = r.range(34, 66);
            if (taken(p.x, p.y)) return;
            for (float t = -s / 2 + 5; t < s / 2 - 2; t += 8) {
                g.rect(p.x + t, p.y - s / 2 - 5, p.x + t + 3, p.y + s / 2 + 5, Role::BgA, kMid, 8, 3);
                g.rect(p.x - s / 2 - 5, p.y + t, p.x + s / 2 + 5, p.y + t + 3, Role::BgA, kMid, 8, 3);
            }
            auto square = [&](float half, Role role, int order) { g.rect(p.x - half, p.y - half, p.x + half, p.y + half, role, kMid, order, 2); };
            square(s * 0.5f, Role::Mid, 9);
            square(s * 0.3f, Role::BgA, 10);
            square(s * 0.26f, Role::Mid, 11);
        }

        void dots(Vec p, Rng& r) {
            int n = 3 + r.below(3);
            if (taken(p.x, p.y)) return;
            for (int i = 0; i < n; ++i) for (int k = 0; k < 3; ++k) g.disc({p.x + i * 11.f, p.y + k * 11.f}, 3, Role::BgA, kMid, 40, 3);
        }

        void window(Vec p, Rng& r) {
            float w = 40, h = r.range(48, 70);
            if (taken(p.x, p.y)) return;
            auto box = [&](float hw, float hh, Role role, int order) { g.rect(p.x - hw, p.y - hh, p.x + hw, p.y + hh, role, kFar, order, 2); };
            box(w / 2 + 4, h / 2 + 4, Role::Far, 1);
            box(w / 2, h / 2, Role::Sun, 2);
            box(w / 2, 1.5f, Role::Far, 3);
            for (int i = 1; i < 4; ++i) {
                float x = p.x - w / 2 + i * w / 4;
                g.rect(x - 1.5f, p.y - h / 2, x + 1.5f, p.y + h / 2, Role::Far, kFar, 3, 2);
            }
            if (glow <= 0.05f) return;
            g.orb(p, 180, Role::Light, kMid, -10, 2);
            g.strip(kGradient, 30, 20, {p.x - w / 2, p.y}, {p.x + w / 2, p.y}, {0.5f, -0.866f}, 200, Role::Haze, kMid, -10, 2);
        }

        /// High flying sections get their own decoration above the horizon.
        void upperAir(Rng rng) {
            if (top < 560) return;
            stars(rng.fork(1), 400, top, 85);
            for (int i = static_cast<int>((x1 - x0) * (top - 400) / 60000 * (0.4f + amount)); i > 0; --i) {
                Vec p {rng.range(x0 + 70, x1 - 70), rng.range(400, top)};
                float s = rng.range(40, 120);
                bool solid = rng.chance(0.5f);
                if (taken(p.x, p.y)) continue;
                g.ring(p, s, Role::Far, kFar, 0, 2);
                if (solid) g.disc(p, s * 0.5f, Role::Far, kFar, 1, 2);
                if (glow > 0.05f) g.orb(p, s * 1.6f, Role::Haze, kMid, -10, 3);
            }
        }
    };
}

    void drawScenes(Canvas& canvas, Analysis const& analysis, GenerationConfig const& config, Rng root) {
        SceneBuilder(canvas, analysis, config, root).run();
    }
}
