#include "Interiors.hpp"

namespace yfad {
namespace {
    /// Draws in coordinates relative to the lower left corner of a box and takes care of mirroring.
    class Pen {
        Canvas& g;
        Box const& b;
    public:
        float w, h;

        Pen(Canvas& canvas, Box const& box) : g(canvas), b(box), w(box.w()), h(box.h()) {}

        template <class F>
        void draw(F&& fn) {
            size_t first = g.out.size();
            fn(g);
            size_t last = g.out.size();
            float axis = b.x0 + b.x1;
            for (size_t i = first; i < last; ++i) {
                auto& o = g.out[i];
                o.x += b.x0;
                o.y += b.y0;
                auto turned = o;
                turned.x = axis - o.x;
                turned.rot = -o.rot;
                turned.flipX = !o.flipX;
                if (b.flipped) o = turned;
                else if (b.symmetric && std::abs(turned.x - o.x) > 0.4f) g.out.push_back(turned);
            }
        }
        /// Right end of what has to be drawn by hand
        float reach() const { return b.symmetric ? w / 2 : w; }
        bool symmetric() const { return b.symmetric; }

        void rect(float x0, float y0, float x1, float y1, Role role, int order, uint8_t priority = 2) {
            x0 = std::max(x0, 0.f); y0 = std::max(y0, 0.f);
            x1 = std::min(x1, w); y1 = std::min(y1, h);
            if (x1 - x0 < 0.5f || y1 - y0 < 0.5f) return;
            draw([&](Canvas& c) { c.rect(x0, y0, x1, y1, role, ZT1, order, priority); });
        }
        void frame(float x0, float y0, float x1, float y1, float t, Role role, int order, uint8_t priority = 2) {
            rect(x0, y1 - t, x1, y1, role, order, priority);
            rect(x0, y0, x1, y0 + t, role, order, priority);
            rect(x0, y0 + t, x0 + t, y1 - t, role, order, priority);
            rect(x1 - t, y0 + t, x1, y1 - t, role, order, priority);
        }
        void disc(float x, float y, float d, Role role, int order, uint8_t priority = 3) {
            if (x - d / 2 < 0 || y - d / 2 < 0 || x + d / 2 > w || y + d / 2 > h) return;
            draw([&](Canvas& c) { c.disc({x, y}, d, role, ZT1, order, priority); });
        }
        void triangle(float x, float y, float tw, float th, bool mirrored, bool down, Role role, int order, uint8_t priority = 2) {
            if (x < -0.1f || y < -0.1f || x + tw > w + 0.1f || y + th > h + 0.1f) return;
            draw([&](Canvas& c) { c.triangle(x, y, tw, th, mirrored, down, role, ZT1, order, priority); });
        }
        void stroke(Vec p, Vec q, float t, Role role, int order, uint8_t priority = 2) {
            draw([&](Canvas& c) { c.stroke(p, q, t, role, ZT1, order, priority); });
        }
        void light(float x, float y, float d, Role role, uint8_t priority = 3) {
            draw([&](Canvas& c) { c.orb({x, y}, d, role, ZT2, 1, priority); });
        }
        bool inside(Vec p, float margin) const { return p.x >= margin && p.y >= margin && p.x <= w - margin && p.y <= h - margin; }
    };

    /// Metal or plastic panels of different sizes with bevelled edges, screws, vents and lamps
    void panels(Pen& p, float detail, float glow, Rng& rng) {
        float reach = p.reach();
        struct Area { float x0, y0, x1, y1; };
        std::vector<Area> todo {{0, 0, reach, p.h}}, done;
        while (!todo.empty()) {
            auto r = todo.back();
            todo.pop_back();
            float w = r.x1 - r.x0, h = r.y1 - r.y0, limit = rng.range(44, 96);
            if (std::max(w, h) <= limit || done.size() > 400) {
                done.push_back(r);
                continue;
            }
            // Cuts are on a 15 unit grid, so the panels line up with the blocks.
            float cut = std::round(rng.range(0.32f, 0.68f) * std::max(w, h) / 15) * 15;
            if (w >= h) { todo.push_back({r.x0, r.y0, r.x0 + cut, r.y1}); todo.push_back({r.x0 + cut, r.y0, r.x1, r.y1}); }
            else { todo.push_back({r.x0, r.y0, r.x1, r.y0 + cut}); todo.push_back({r.x0, r.y0 + cut, r.x1, r.y1}); }
        }
        for (auto const& r : done) {
            // A panel against the axis of symmetry continues on the other side.
            bool middle = p.symmetric() && r.x1 > reach - 0.5f;
            float x0 = r.x0 + 2.5f, y0 = r.y0 + 2.5f, x1 = middle ? p.w - r.x0 - 2.5f : r.x1 - 2.5f, y1 = r.y1 - 2.5f;
            float w = x1 - x0, h = y1 - y0;
            if (w < 8 || h < 8) continue;
            int kind = rng.below(6);
            bool raised = kind != 5;
            if (raised) {
                p.rect(x0, y0, x1, y1, Role::Tile, 10);
                p.rect(x0, y1 - 1.3f, x1, y1, Role::Shine, 12, 3);
                p.rect(x0, y0, x1, y0 + 1.6f, Role::Shade, 12, 3);
            } else {
                p.rect(x0, y0, x1, y1, Role::Shade, 10);
            }
            if (detail < 0.25f || w < 18 || h < 18) continue;
            bool room = w >= 30 && h >= 24;
            if (kind == 0 && room) {  // ventilation slots
                float m = std::min(10.f, w * 0.2f);
                for (float y = y0 + 8; y < y1 - 7; y += 5.5f) p.rect(x0 + m, y, x1 - m, y + 2.2f, Role::Shade, 12, 3);
            } else if (kind == 1 && room) {  // recessed screen
                p.rect(x0 + 5, y0 + 5, x1 - 5, y1 - 5, Role::Shade, 11);
                p.frame(x0 + 5, y0 + 5, x1 - 5, y1 - 5, 1, Role::Detail, 12, 3);
            } else if (kind == 2) {  // lamp strip
                bool tall = h > w;
                float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
                if (tall) p.rect(cx - 1.6f, y0 + 7, cx + 1.6f, y1 - 7, Role::Detail, 13);
                else p.rect(x0 + 7, cy - 1.6f, x1 - 7, cy + 1.6f, Role::Detail, 13);
                if (glow > 0.2f) p.light(cx, cy, std::min({w, h, 60.f}) * 1.1f, Role::Glow);
            } else if (kind == 3) {  // screws
                for (float x : {x0 + 4.5f, x1 - 4.5f}) for (float y : {y0 + 5, y1 - 5}) p.disc(x, y, 3.2f, Role::Detail, 13);
            } else if (kind == 4 && room) {  // corner cut
                p.triangle(x1 - 14, y0, 14, 14, false, false, Role::Detail, 11, 3);
            }
        }
    }

    void bricks(Pen& p, Rng& rng, float density) {
        constexpr float course = 10, length = 24;
        int row = 0;
        for (float y = 1; y + course - 2 <= p.h; y += course, ++row) {
            for (float x = row % 2 ? -length / 2 : 0.f; x < p.reach(); x += length) {
                float x0 = std::max(x, 0.f) + 1, x1 = x + length - 1;
                // The brick on the axis of symmetry belongs to both halves.
                if (p.symmetric() && x1 > p.reach()) x1 = p.w - x0;
                float pick = rng.unit();
                if (pick > 0.55f + 0.45f * density) continue;
                p.rect(x0, y, x1, y + course - 2, pick < 0.1f ? Role::Shade : Role::Tile, 10);
                if (pick > 0.6f) p.rect(x0, y + course - 3, x1, y + course - 2, Role::Shine, 11, 3);
                if (pick > 0.16f && pick < 0.3f) p.rect(x0, y, x1, y + course - 2, Role::Shade, 11, 3);
            }
        }
    }

    /// Low poly surface: every square is split into triangles that catch the light differently
    void facets(Pen& p, Rng& rng, float density) {
        int nx = std::max(1, static_cast<int>(std::lround(p.w / 38))), ny = std::max(1, static_cast<int>(std::lround(p.h / 38)));
        if (p.symmetric() && nx % 2) nx += 1;
        float sx = p.w / nx, sy = p.h / ny;
        constexpr Role shades[] {Role::Tile, Role::Shine, Role::Shade, Role::Tile, Role::None};
        for (int iy = 0; iy < ny; ++iy) {
            for (int ix = 0; ix < (p.symmetric() ? nx / 2 : nx); ++ix) {
                bool rising = rng.chance(0.5f);
                for (int half = 0; half < 2; ++half) {
                    Role role = shades[rng.below(5)];
                    if (role == Role::None || !rng.chance(0.35f + 0.65f * density)) continue;
                    // Lower and upper triangle of the same square share the diagonal.
                    bool up = half == 1;
                    p.triangle(ix * sx, iy * sy, sx, sy, rising ? up : !up, up, role, 10 + half);
                }
            }
        }
    }

    void circuit(Pen& p, float detail, float glow, Rng& rng) {
        int n = std::max(1, static_cast<int>(p.reach() * p.h / 1500 * (0.4f + detail)));
        for (int i = 0; i < std::min(n, 300); ++i) {
            Vec at {std::round(rng.range(6, p.reach() - 4) / 7.5f) * 7.5f, rng.chance(0.5f) ? 2.f : p.h - 2};
            float up = at.y < p.h / 2 ? 1.f : -1.f, turn = rng.chance(0.5f) ? 1.f : -1.f;
            Vec a {at.x, at.y + up * rng.range(0.15f, 0.5f) * p.h};
            float bend = std::min(rng.range(8, 26), p.h * 0.3f);
            Vec b {a.x + turn * bend, a.y + up * bend}, c {b.x + turn * rng.range(6, 34), b.y};
            bool hot = rng.chance(0.3f);
            if (!p.inside(a, 5) || !p.inside(b, 5) || !p.inside(c, 6)) continue;
            p.stroke(at, a, 1.5f, Role::Detail, 11);
            p.stroke(a, b, 1.5f, Role::Detail, 11);
            p.stroke(b, c, 1.5f, Role::Detail, 11);
            p.disc(c.x, c.y, 6, hot ? Role::Line : Role::Detail, 12, 2);
            p.disc(c.x, c.y, 3, Role::Fill, 13);
            if (hot && glow > 0.2f) p.light(c.x, c.y, 26, Role::Glow);
        }
        if (p.w >= 75 && p.h >= 45) {  // processor in the middle
            float s = std::min(22.f, p.h * 0.28f), cx = p.w / 2, cy = p.h / 2;
            for (float t = -s + 3; t < s - 1; t += 6) {
                p.rect(cx - s - 5, cy + t, cx + s + 5, cy + t + 2, Role::Detail, 14, 3);
                p.draw([&](Canvas& g) { g.rect(cx + t, cy - s - 5, cx + t + 2, cy + s + 5, Role::Detail, ZT1, 14, 3); });
            }
            p.rect(cx - s, cy - s, cx + s, cy + s, Role::Tile, 15);
            p.frame(cx - s, cy - s, cx + s, cy + s, 1.5f, Role::Line, 16);
            p.rect(cx - s * 0.45f, cy - s * 0.45f, cx + s * 0.45f, cy + s * 0.45f, Role::Detail, 16);
            if (glow > 0.2f) p.light(cx, cy, s * 4, Role::Glow, 2);
        }
    }

    /// Vertical pillars with a round, shaded look
    void ribs(Pen& p, Rng& rng) {
        int n = std::max(1, static_cast<int>(std::lround(p.w / rng.range(22, 34))));
        float w = p.w / n;
        for (int i = 0; i < (p.symmetric() ? (n + 1) / 2 : n); ++i) {
            float x = i * w;
            p.rect(x + 2, 0, x + w - 2, p.h, Role::Tile, 10);
            p.rect(x + w * 0.2f, 0, x + w * 0.34f, p.h, Role::Shine, 11, 3);
            p.rect(x + w * 0.66f, 0, x + w - 2, p.h, Role::Shade, 11, 3);
        }
        if (p.h >= 50) {
            for (float y : {p.h * 0.14f, p.h * 0.86f - 5}) {
                p.rect(0, y, p.w, y + 5, Role::Fill, 12);
                p.rect(0, y + 2, p.w, y + 3.4f, Role::Detail, 13, 3);
            }
        }
    }

    /// Glowing cracks that branch through the block
    void cracks(Pen& p, float detail, float glow, Rng& rng) {
        int n = std::max(1, static_cast<int>(p.reach() * p.h / 3600 * (0.5f + detail)));
        for (int i = 0; i < std::min(n, 160); ++i) {
            Vec v {rng.range(3, p.reach() - 3), rng.chance(0.6f) ? 1.f : p.h - 1};
            float up = v.y < p.h / 2 ? 1.f : -1.f, t = rng.range(2.2f, 3.6f);
            for (int k = 0, steps = 3 + rng.below(4); k < steps; ++k) {
                Vec q {v.x + rng.range(-13, 13), v.y + up * rng.range(8, 19)};
                if (!p.inside(q, 4) || (p.symmetric() && q.x > p.reach() - 1)) break;
                p.stroke(v, q, t + 1.6f, Role::Detail, 11, 3);
                p.stroke(v, q, t * 0.55f, Role::Line, 12);
                if (k == 1 && glow > 0.2f) p.light(q.x, q.y, 34, Role::Glow);
                if (rng.chance(0.4f)) {
                    Vec s {q.x + rng.range(-15, 15), q.y + up * rng.range(-3, 8)};
                    if (p.inside(s, 4)) p.stroke(q, s, t * 0.6f, Role::Detail, 11, 3);
                }
                v = q;
                t *= 0.82f;
            }
        }
    }

    /// Nested outlines that fade towards the middle
    void frames(Pen& p, float glow, Rng& rng) {
        float step = rng.range(7, 11), inset = step;
        int count = 0;
        for (; count < 5 && std::min(p.w, p.h) - 2 * inset > 10; ++count, inset += step) {
            Role role = count == 0 ? Role::Line : count < 3 ? Role::Detail : Role::Tile;
            p.frame(inset, inset, p.w - inset, p.h - inset, count == 0 ? 1.2f : 2.f, role, 11, count < 2 ? 2 : 3);
            step *= 1.12f;
        }
        float rest = std::min(p.w, p.h) - 2 * inset;
        if (count && rest > 6) {
            p.rect(inset, inset, p.w - inset, p.h - inset, Role::Tile, 10);
            if (glow > 0.2f) p.light(p.w / 2, p.h / 2, std::min({p.w, p.h, 150.f}), Role::Glow, 2);
        }
    }

    /// Plates with a band of warning stripes
    void stripes(Pen& p, float detail, Rng& rng) {
        float band = std::min(13.f, p.h * 0.3f), y = p.h > 70 ? p.h * rng.range(0.1f, 0.3f) : 2;
        p.rect(0, y - 2, p.w, y + band + 2, Role::Shade, 10);
        for (float x = 2; x + band * 2 <= (p.symmetric() ? p.w / 2 : p.w); x += band * 2) {
            // Two triangles form a slanted stripe.
            p.triangle(x, y, band, band, false, false, Role::Line, 12);
            p.triangle(x + band, y, band, band, true, true, Role::Line, 12);
        }
        float y0 = y + band + 6;
        if (p.h - y0 < 16 || detail < 0.2f) return;
        int n = std::max(1, static_cast<int>(std::lround(p.w / 52)));
        float w = p.w / n;
        for (int i = 0; i < (p.symmetric() ? (n + 1) / 2 : n); ++i) {
            p.rect(i * w + 3, y0, (i + 1) * w - 3, p.h - 5, Role::Tile, 10);
            p.rect(i * w + 3, p.h - 6.4f, (i + 1) * w - 3, p.h - 5, Role::Shine, 12, 3);
            p.rect(i * w + 3, y0, (i + 1) * w - 3, y0 + 2, Role::Shade, 12, 3);
            for (float x : {i * w + 8, (i + 1) * w - 8}) for (float by : {y0 + 6, p.h - 11}) p.disc(x, by, 3.4f, Role::Detail, 13);
        }
    }

    /// Earth: layers, stones and roots
    void soil(Pen& p, float detail, float density, Rng& rng) {
        for (float y = p.h * 0.6f; y > 14; y -= rng.range(20, 34)) p.rect(0, y - 9, p.w, y, Role::Shade, 9, 3);
        int n = std::max(2, static_cast<int>(p.reach() * p.h / 620 * (0.3f + density)));
        for (int i = 0; i < std::min(n, 500); ++i) {
            float s = rng.range(4, 15), x = rng.range(s, std::max(s + 1, p.reach() - s)), y = rng.range(s, std::max(s + 1, p.h - s - 7));
            float flat = rng.range(0.6f, 0.95f);
            if (x + s / 2 > p.w || y + s / 2 > p.h - 4) continue;
            auto stone = [&](float dx, float dy, float k, Role role, int order) {
                p.draw([&](Canvas& g) {
                    auto& o = g.disc({x + dx, y + dy}, s * k, role, ZT1, order, 2);
                    o.sy *= flat;
                });
            };
            stone(0.8f, -1.f, 1.05f, Role::Shade, 10);
            stone(0, 0, 1, Role::Tile, 11);
            if (s > 8) stone(-s * 0.12f, s * 0.14f, 0.5f, Role::Shine, 12);
        }
        for (int i = static_cast<int>(p.reach() / 45 * detail); i > 0; --i) {  // roots
            Vec v {rng.range(6, p.reach() - 4), p.h - 2};
            float t = 2.6f;
            for (int k = 0; k < 4; ++k, t *= 0.75f) {
                Vec q {v.x + rng.range(-7, 7), v.y - rng.range(6, 13)};
                if (!p.inside(q, 3)) break;
                p.stroke(v, q, t, Role::Detail, 13, 3);
                v = q;
            }
        }
    }

    /// Calm surface: one thin inset line and a field of dots
    /// A line through the middle of every row, with a cross in every cell
    void rails(Pen& p, Rng rng) {
        int const gold = p.h >= 85 ? 1 + rng.below(static_cast<int>(p.h / 30) - 2 > 0 ? static_cast<int>(p.h / 30) - 2 : 1) : -1;
        for (int row = 0; row * 30 + 29 < p.h; ++row) {
            float const y = row * 30 + 15.f;
            Role const role = row == gold ? Role::Accent : Role::Detail;
            p.rect(9, y - 1.3f, p.w - 9, y + 1.3f, role, 12, 1);
            for (float x = 15; x < p.reach() + 1; x += 30) {
                if (row == gold) p.rect(x - 4, y - 4, x + 4, y + 4, role, 13, 2);
                else p.rect(x - 1.3f, y - 7, x + 1.3f, y + 7, role, 13, 2), p.rect(x - 3, y - 3, x + 3, y + 3, role, 13, 3);
            }
        }
    }

    void hearts(Pen& p, float detail, Rng rng) {
        if (detail < 0.1f) return;
        float const size = std::min({p.w - 10, p.h - 10, 46.f});
        if (size < 16) return;
        float const step = size > 40 ? 90.f : 60.f;
        bool const centre = p.symmetric();
        for (float x = centre ? p.w / 2 : step / 2; x > size / 2 - 1 && x < p.w - size / 2 + 1; x += centre ? -step : step) {
            float const s = size * rng.range(0.6f, 1.f);
            p.draw([&](Canvas& c) { c.heart({x, p.h / 2}, s, Role::Detail, ZT1, 12, 2); });
        }
    }

    void lattice(Pen& p, float detail, Rng& rng) {
        if (std::min(p.w, p.h) > 34) p.frame(7, 7, p.w - 7, p.h - 7, 1, Role::Tile, 10);
        if (detail < 0.2f || p.h < 44) return;
        bool top = rng.chance(0.5f);
        int rows = std::min(4, static_cast<int>((p.h - 30) / 9));
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < 5 && 15 + c * 9 < p.reach() - 8; ++c) {
                p.disc(15.f + c * 9, top ? p.h - 15 - r * 9 : 15.f + r * 9, 3, Role::Detail, 11);
            }
        }
    }
}

    void drawInterior(Canvas& canvas, Box const& box, Interior design, float detail, float density, float glow, Rng rng) {
        Pen p(canvas, box);
        if (detail <= 0.01f) return;
        if (std::min(p.w, p.h) < 45 && design != Interior::Bricks && design != Interior::Facets && design != Interior::Stripes) {
            // A single row or column: one long inset panel reads better than a tiny pattern.
            if (design != Interior::Soil && design != Interior::Cracks) {
                p.rect(6, 6, p.w - 6, p.h - 6, Role::Tile, 10);
                p.rect(6, p.h - 7.2f, p.w - 6, p.h - 6, Role::Shine, 12, 3);
                if (p.w > 50) for (float x = 13; x < p.reach() + 1; x += 30) p.disc(x, p.h / 2, 4, Role::Detail, 13);
                else if (p.h <= 45 && p.w <= 45) p.disc(p.w / 2, p.h / 2, 7, Role::Detail, 13);
                return;
            }
        }
        switch (design) {
            case Interior::Panels: panels(p, detail, glow, rng); break;
            case Interior::Bricks: bricks(p, rng, density); break;
            case Interior::Facets: facets(p, rng, density); break;
            case Interior::Circuit: circuit(p, detail, glow, rng); break;
            case Interior::Ribs: ribs(p, rng); break;
            case Interior::Cracks: cracks(p, detail, glow, rng); break;
            case Interior::Frames: frames(p, glow, rng); break;
            case Interior::Stripes: stripes(p, detail, rng); break;
            case Interior::Soil: soil(p, detail, density, rng); break;
            case Interior::Lattice: lattice(p, detail, rng); break;
            case Interior::Rails: rails(p, rng); break;
            case Interior::Hearts: hearts(p, detail, rng); break;
            case Interior::Tiles:
            case Interior::Plain: break;
        }
        // Light from above: brighter at the top, darker at the bottom
        if (p.h >= 45) {
            p.draw([&](Canvas& g) { g.fade(0, p.w, 0, std::min(p.h * 0.6f, 120.f), Role::Shade, ZT1, 17, 1); });
            p.draw([&](Canvas& g) { g.fade(0, p.w, p.h, -std::min(p.h * 0.35f, 46.f), Role::Shine, ZT1, 17, 2); });
        }
    }
}
