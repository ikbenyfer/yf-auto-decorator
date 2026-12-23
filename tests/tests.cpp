// Unit tests for the analyzer, database and generator. They run without Geometry Dash:
//   tests\run-tests.bat
// The editor side (inserting, undo, saving) is covered by the in-game self test in tools/DevTools.cpp.
#include "DailyPlan.hpp"
#include "Canvas.hpp"
#include "DecorationGenerator.hpp"
#include "LevelBuilder.hpp"
#include "ThemeTools.hpp"
#include "Effects.hpp"
#include <set>
#include <tuple>
#include <chrono>
#include <cstdio>
#include <map>

using namespace yfad;

static int g_failed = 0, g_checks = 0;
#define CHECK(cond, ...) do { ++g_checks; if (!(cond)) { ++g_failed; std::printf("FAIL %s:%d  %s  ", __func__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static ObjInfo obj(ObjKind kind, float x, float y, float w = 30, float h = 30) {
    ObjInfo o;
    o.kind = kind;
    o.x = x; o.y = y;
    o.w = o.rawW = w;
    o.h = o.rawH = h;
    return o;
}
static ObjInfo block(int c, int r) { return obj(ObjKind::Solid, c * 30 + 15.f, r * 30 + 15.f); }
static void box(std::vector<ObjInfo>& v, int c0, int r0, int w, int h) {
    for (int c = c0; c < c0 + w; ++c) for (int r = r0; r < r0 + h; ++r) v.push_back(block(c, r));
}

/// A level with structures, spikes, orbs, slabs, slopes and ship sections.
static std::vector<ObjInfo> level(int length, bool decorated = false) {
    std::vector<ObjInfo> v;
    Rng rng(99);
    for (int c = 10; c < length; c += 6 + rng.below(9)) {
        int w = 1 + rng.below(6), h = 1 + rng.below(5), r = rng.below(3) ? 0 : 3 + rng.below(4);
        box(v, c, r, w, h);
        if (rng.chance(0.5f)) {
            auto s = obj(ObjKind::Hazard, (c + w / 2) * 30 + 15.f, (r + h) * 30 + 15.f, 6, 12);
            v.push_back(s);
        }
        if (rng.chance(0.3f)) v.push_back(obj(ObjKind::Interactive, (c - 2) * 30 + 15.f, 105, 36, 36));
        if (rng.chance(0.2f)) v.push_back(obj(ObjKind::Solid, (c - 2) * 30 + 15.f, 160, 30, 14));
        if (rng.chance(0.2f)) v.push_back(obj(ObjKind::Slope, (c - 1) * 30 + 15.f, 15));
        if (c % 100 < 6) {
            auto p = obj(ObjKind::Interactive, c * 30.f, 300, 34, 86);
            p.modePortal = true;
            v.push_back(p);
        }
        if (decorated && rng.chance(0.5f)) v.push_back(obj(ObjKind::Decoration, c * 30 + 15.f, r * 30 + 15.f));
    }
    return v;
}

static Cell cellAt(float x, float y) { return {static_cast<int>(std::floor(x / 30)), static_cast<int>(std::floor(y / 30))}; }

static void testAnalyzer() {
    std::vector<ObjInfo> v;
    box(v, 10, 0, 4, 3);
    box(v, 18, 0, 2, 1);
    v.push_back(obj(ObjKind::Hazard, 15 * 30 + 15.f, 15));
    v.push_back(obj(ObjKind::Solid, 25 * 30 + 15.f, 100, 30, 14));
    auto moving = block(30, 4);
    moving.dynamic = true;
    v.push_back(moving);
    v.push_back(obj(ObjKind::Trigger, 5000000, 90000));
    auto a = LevelAnalyzer::analyze(v);

    CHECK(a.structures.size() == 2, "%zu", a.structures.size());
    CHECK(a.structures[0].cells.size() == 12 && a.structures[0].symmetric, "first structure");
    CHECK(a.platformCount == 1 && a.hazardCount == 1 && a.triggerCount == 1 && a.dynamicCount == 1, "counts");
    CHECK(a.cols < 100, "triggers must not stretch the level: %d", a.cols);
    CHECK(a.at(15, 0) & CellHazard, "hazard cell");
    CHECK(a.at(30, 4) & CellDynamic, "dynamic cell");
    CHECK(a.gaps.size() == 1 && a.gaps[0].c0 == 14 && a.gaps[0].c1 == 17, "gap between the structures");
    CHECK(!a.openSpans.empty(), "open space");

    std::vector<ObjInfo> l;
    box(l, 0, 0, 1, 3);
    box(l, 1, 0, 2, 1);
    CHECK(!LevelAnalyzer::analyze(l).structures.at(0).symmetric, "L shape is not symmetric");
    CHECK(LevelAnalyzer::analyze({}).empty(), "empty level");

    auto big = LevelAnalyzer::analyze(level(1500));
    CHECK(big.sections.size() > 10, "%zu sections", big.sections.size());
    for (size_t i = 1; i < big.sections.size(); ++i) CHECK(big.sections[i].x0 == big.sections[i - 1].x1, "sections connect");
}

static void testDatabase() {
    auto const& db = DecorationDatabase::get();
    for (int s = 0; s < kBuiltinStyles; ++s) {
        for (auto c : {Category::Tile, Category::Motif, Category::Surface, Category::BgSmall, Category::Accent}) {
            auto pool = db.query(c, s);
            CHECK(!pool.empty(), "style %s has no %s", builtinStyles()[s].key.c_str(), categoryName(c));
        }
    }
    for (auto const& o : db.all()) {
        CHECK(o.w > 0 && o.h > 0 && o.minScale <= o.maxScale && o.minRot <= o.maxRot, "object %d", o.id);
    }
    for (int id : {211, 503, 504, 1011, 1886, 1887, 1888, 693, 694, 3636, 3637}) CHECK(db.contains(id), "core object %d", id);
}

static void checkResult(Analysis const& a, GenerationResult const& g, char const* name) {
    auto const& db = DecorationDatabase::get();
    std::map<std::pair<int64_t, int64_t>, int> tiles;
    for (auto const& o : g.objects) {
        CHECK(db.contains(o.id) || (o.id == 2065 && o.particles), "%s: unknown object %d", name, o.id);
        CHECK(std::isfinite(o.x) && std::isfinite(o.y) && o.sx > 0 && o.sy > 0 && o.sx <= 60 && o.sy <= 60, "%s: %d at %f %f scale %f %f", name, o.id, o.x, o.y, o.sx, o.sy);
        CHECK(o.base != Role::None, "%s: no colour", name);
        auto c = cellAt(o.x, o.y);
        uint8_t f = a.at(c.c, c.r);
        // Objects the game would stop drawing while a part is still on screen (see kMaxSize)
        if (auto const* def = [&]() -> ObjectDef const* { for (auto const& d : db.all()) if (d.id == o.id) return &d; return nullptr; }()) {
            float rad = o.rot * 3.14159265f / 180, half = (std::abs(def->w * o.sx * std::cos(rad)) + std::abs(def->h * o.sy * std::sin(rad))) / 2;
            float offset = o.x - std::floor(o.x / 100) * 100;
            CHECK(half <= 108 || (offset >= 4 && offset <= 45 && half <= 160), "%s: object %d at %.1f is %.0f wide", name, o.id, o.x, half * 2);
            half = (std::abs(def->w * o.sx * std::sin(rad)) + std::abs(def->h * o.sy * std::cos(rad))) / 2;
            offset = std::fmod(o.y + 1090, 100.f);
            CHECK(half <= 115 || (offset >= 4 && offset <= 46 && half <= 160), "%s: object %d at %.1f is %.0f high", name, o.id, o.y, half * 2);
        }
        // Everything in front of the player has to stay inside blocks, so it can never hide gameplay.
        if (o.zLayer >= ZT1) {
            CHECK(f & (CellSolid | CellPartial), "%s: foreground object %d outside a block", name, o.id);
            if (f & CellSolid && o.id != 211) CHECK(!(f & CellHazard), "%s: object %d covers a hazard", name, o.id);
        }
        if (o.zLayer == ZT1 && o.zOrder == 10 && o.id != 211 && o.id != 3637 && o.id != 693) ++tiles[{std::lround(o.x), std::lround(o.y)}];
        if (o.zLayer == ZB2 && o.zOrder == 5) CHECK(!(f & (CellHazard | CellInteractive | CellSolid)), "%s: garnish %d on gameplay", name, o.id);
    }
    for (auto const& [pos, n] : tiles) CHECK(n == 1, "%s: %d tiles on top of each other", name, n);
}

static bool same(std::vector<Placement> const& l, std::vector<Placement> const& r) {
    return std::equal(l.begin(), l.end(), r.begin(), r.end(), [](auto const& a, auto const& b) {
        return a.id == b.id && a.x == b.x && a.y == b.y && a.rot == b.rot && a.sx == b.sx && a.base == b.base && a.flipX == b.flipX;
    });
}

static void testStyles() {
    std::vector<std::vector<int>> histograms;
    for (bool decorated : {false, true}) {
        auto a = LevelAnalyzer::analyze(level(600, decorated));
        for (int s = 0; s < kBuiltinStyles; ++s) {
            auto cfg = GenerationConfig::forStyle(s);
            cfg.seed = 1234;
            auto g = DecorationGenerator::generate(a, cfg);
            CHECK(g.objects.size() > 200, "%s: only %zu", cfg.name.c_str(), g.objects.size());
            checkResult(a, g, cfg.name.c_str());
            CHECK(same(g.objects, DecorationGenerator::generate(a, cfg).objects), "%s: seed is not reproducible", cfg.name.c_str());
            cfg.seed = 1235;
            CHECK(!same(g.objects, DecorationGenerator::generate(a, cfg).objects), "%s: seed has no effect", cfg.name.c_str());
            if (!decorated) {
                std::set<int> ids;
                for (auto const& o : g.objects) ids.insert(o.id);
                histograms.emplace_back(ids.begin(), ids.end());
                std::printf("  %-26s %5zu objects, %zu kinds\n", cfg.name.c_str(), g.objects.size(), ids.size());
            }
        }
    }
    for (size_t i = 0; i < histograms.size(); ++i) {
        for (size_t j = i + 1; j < histograms.size(); ++j) CHECK(histograms[i] != histograms[j], "styles %zu and %zu use the same objects", i, j);
    }
}

static void testSettings() {
    auto a = LevelAnalyzer::analyze(level(600));
    auto count = [&](auto edit) {
        auto cfg = GenerationConfig::forStyle(styleIndex("hell"));
        edit(cfg);
        auto g = DecorationGenerator::generate(a, cfg);
        checkResult(a, g, "settings");
        return g.objects.size();
    };
    auto zero = count([](auto& c) { c.density = c.detail = c.glow = c.background = 0; });
    auto mid = count([](auto&) {});
    auto full = count([](auto& c) { c.density = c.detail = c.glow = c.background = c.randomness = 100; c.maxObjects = 1000000; });
    CHECK(zero < mid && mid < full, "%zu %zu %zu", zero, mid, full);
    for (int limit : {0, 1, 700, 1500}) {
        auto n = count([&](auto& c) { c.maxObjects = limit; });
        CHECK(n == static_cast<size_t>(limit), "limit %d gave %zu", limit, n);
    }
    auto cfg = GenerationConfig::forStyle(styleIndex("hell"));
    cfg.disabledObjects = {41, 110, 1936};
    for (auto const& o : DecorationGenerator::generate(a, cfg).objects) CHECK(!cfg.disabledObjects.contains(o.id), "disabled object used");
}

static void testSymmetry() {
    std::vector<ObjInfo> v;
    box(v, 10, 2, 9, 6);
    auto a = LevelAnalyzer::analyze(v);
    float mirror = 2 * 10 * 30 + 9 * 30;
    for (int s = 0; s < kBuiltinStyles; ++s) {
        for (uint64_t seed = 1; seed < 6; ++seed) {
            auto cfg = GenerationConfig::forStyle(s);
            cfg.seed = seed;
            cfg.background = 0;
            auto g = DecorationGenerator::generate(a, cfg);
            for (auto const& o : g.objects) {
                if (o.zLayer < ZT1 && !(o.zLayer == ZB2 && o.zOrder == 5 && o.y > 35)) continue;
                bool found = std::ranges::any_of(g.objects, [&](auto const& m) {
                    return m.id == o.id && m.zLayer == o.zLayer && m.zOrder == o.zOrder && std::abs(m.x + o.x - mirror) < 0.1f && std::abs(m.y - o.y) < 0.1f;
                });
                CHECK(found, "%s seed %d: object %d at %.1f %.1f has no mirror image", cfg.name.c_str(), static_cast<int>(seed), o.id, o.x, o.y);
            }
        }
    }
}

static void testExistingDecoration() {
    std::vector<ObjInfo> v;
    box(v, 10, 0, 6, 4);
    v.push_back(obj(ObjKind::Decoration, 12 * 30 + 15.f, 45));
    auto a = LevelAnalyzer::analyze(v);
    auto cfg = GenerationConfig::forStyle(styleIndex("industrial"));
    cfg.detail = cfg.density = 100;
    for (auto const& o : DecorationGenerator::generate(a, cfg).objects) {
        if (o.zLayer < ZT1) continue;
        bool covers = std::abs(o.x - (12 * 30 + 15)) < o.sx * 15 && std::abs(o.y - 45) < o.sy * 15;
        if (o.id == 211 && o.base == Role::Fill) CHECK(!covers, "fill hides existing decoration");
        if (o.zOrder == 10) CHECK(!covers, "tile hides existing decoration");
    }
}

static /// The sliders for detail and the limit may not change the background.
void testBackground() {
    std::vector<ObjInfo> v;
    for (int c = 0; c < 900; ++c) box(v, c, 0, 1, 1 + c / 6 % 4);
    auto back = [&](float detail, int most) {
        auto c = GenerationConfig::forStyle(styleIndex("christmas"));
        c.detail = detail, c.maxObjects = most, c.background = 70;
        auto g = DecorationGenerator::generate(v, c);
        CHECK(static_cast<int>(g.objects.size()) <= most, "%zu objects", g.objects.size());
        std::string out;
        for (auto const& o : g.objects) if (o.backdrop) out += std::to_string(o.id) + " " + std::to_string(o.x) + " " + std::to_string(o.y) + ";";
        return out;
    };
    auto const normal = back(50, 500000);
    CHECK(normal.size() > 1000 && back(0, 500000) == normal && back(100, 500000) == normal, "detail changes the background");
    auto const limited = back(50, 12000);
    CHECK(back(100, 12000) == limited, "detail changes the background of a level with too many objects");
}

void testLarge() {
    auto v = level(12000);
    box(v, 12100, 0, 800, 60);
    auto t0 = std::chrono::steady_clock::now();
    auto a = LevelAnalyzer::analyze(v);
    auto cfg = GenerationConfig::forStyle(styleIndex("tech"));
    cfg.density = cfg.detail = cfg.background = 100;
    auto g = DecorationGenerator::generate(a, cfg);
    auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  large level: %zu objects in, %zu out, %zu dropped, %.0f ms\n", v.size(), g.objects.size(), g.dropped, ms);
    CHECK(!g.dropped && g.objects.size() > 20000, "nothing is left out");
    // Every block of a very long level gets decoration, up to the last one.
    std::vector<ObjInfo> lng;
    for (int c = 0; c < 30000; c += 6) box(lng, c, 0, 3, 1 + c / 6 % 4);
    auto far = DecorationGenerator::generate(lng, GenerationConfig::forStyle(styleIndex("neon")));
    std::set<int> dressed;
    for (auto const& o : far.objects) if (!o.backdrop) dressed.insert(static_cast<int>(std::floor(o.x / 30)));
    int bare = 0;
    for (int c = 0; c < 30000; c += 6) bare += !dressed.contains(c) && !dressed.contains(c + 1) && !dressed.contains(c + 2);
    std::printf("  very long level: %zu blocks, %zu objects, %d bare\n", lng.size(), far.objects.size(), bare);
    CHECK(!bare && !far.dropped, "%d bare blocks", bare);
    std::vector<ObjInfo> lost; box(lost, 0, 0, 40, 2); box(lost, 50000, 0, 1, 1);
    auto stray = DecorationGenerator::generate(lost, GenerationConfig::forStyle(styleIndex("neon")));
    std::printf("  one lost block far away: %zu objects\n", stray.objects.size());
    CHECK(stray.objects.size() < 40000, "background up to a lost block");
    CHECK(ms < 3000, "too slow");
    // Extreme coordinates must not allocate absurd amounts of memory.
    v.push_back(obj(ObjKind::Solid, 9000000, 900000));
    auto clipped = LevelAnalyzer::analyze(v);
    CHECK(clipped.clipped && clipped.grid.size() <= 24000000 && clipped.rows >= 400, "clipping");
}

// Built levels: always finishable, reproducible and harder with every difficulty
void testBeat() {
    for (double bpm : {100., 128., 133.7, 160., 198.}) for (double offset : {0.05, 0.3}) {
        std::vector<float> v(kBeatRate * 60);
        Rng rng(5);
        for (int b = 0;; ++b) {
            size_t at = static_cast<size_t>((offset + b * 60 / bpm) * kBeatRate);
            if (at + 2000 > v.size()) break;
            for (int k = 0; k < 2000; ++k) v[at + k] += 0.5f * std::exp(-k / 500.f) * std::sin(k * 0.04f) + 0.2f * std::exp(-k / 80.f) * rng.range(-1, 1);
        }
        auto m = findBeat(v.data(), v.size());
        double error = std::remainder(m.offset - offset, m.period);
        CHECK(m.found() && std::abs(m.bpm() - bpm) < 0.05, "%.1f bpm is measured as %.2f", bpm, m.bpm());
        CHECK(std::abs(error) < 0.006, "%.1f bpm: beats are %.1f ms off", bpm, error * 1000);
    }
    // A shuffle, and a song that gets out of step with itself
    for (bool shuffle : {true, false}) {
        std::vector<float> v(kBeatRate * 60);
        Rng rng(6);
        std::vector<double> times;
        for (int b = 0; b < 125; ++b) for (double part : {0., shuffle ? 2 / 3. : 0.5}) times.push_back(0.2 + (b + part) * 60 / 130. + (shuffle ? 0 : 0.04 * std::sin(b / 125. * 6.28)));
        for (size_t i = 0; i < times.size(); ++i) {
            size_t const at = static_cast<size_t>(times[i] * kBeatRate);
            float const loud = i % 2 ? 0.35f : 1.f;  // the beat itself is the loudest
            for (int k = 0; k < 900 && at + k < v.size(); ++k) v[at + k] += loud * 0.5f * std::exp(-k / 400.f) * std::sin(k * 0.04f) + loud * 0.2f * std::exp(-k / 80.f) * rng.range(-1, 1);
        }
        auto m = findBeat(v.data(), v.size());
        CHECK(m.swing[2] > 0.6 == shuffle, "shuffle %d is seen as %.2f at %.1f bpm", shuffle, m.swing[2], m.bpm());
        double worst = 0;
        for (int q = 16; q < 440; q += 2) {
            double near = 1;
            for (double t : times) near = std::min(near, std::abs(t - m.at(q)));
            worst = std::max(worst, near);
        }
        CHECK(worst < 0.012, "shuffle %d: a beat is %.1f ms off", shuffle, worst * 1000);
        CHECK(m.hit(32) > 0.6f && m.hit(34) > 0.6f && m.hit(33) < 0.4f, "what is heard: %.2f %.2f %.2f", m.hit(32), m.hit(33), m.hit(34));
        auto later = m;
        later.startAt(10);
        CHECK(later.offset >= 0 && std::abs(std::remainder(later.at(40) + 10 - m.at(40), 0.0001)) < 1, "starts later");
        int const bars = static_cast<int>(std::lround((later.offset + 10 - m.offset) / (m.period * 4)));
        CHECK(std::abs(later.at(40) + 10 - m.at(40 + bars * 16)) < 1e-6, "the same beat when the song starts later");
    }
    std::vector<float> silence(kBeatRate * 20);
    CHECK(!findBeat(silence.data(), silence.size()).found(), "silence has no beat");
    CHECK(!findBeat(nullptr, 0).found(), "no samples, no beat");
}

void testDaily() {
    CHECK(daily::planOf(0).date == "1970-01-01" && daily::planOf(20804).date == "2026-12-17", "dates");
    std::set<int> themes, songs, difficulties, bosses;
    for (int day = 20800; day < 21500; ++day) {
        auto const a = daily::planOf(day), b = daily::planOf(day + 1);
        CHECK(a.style != b.style && a.track != b.track && a.difficulty != b.difficulty && a.seed != b.seed, "day %d is like the day after", day);
        themes.insert(a.style), songs.insert(a.track), difficulties.insert(static_cast<int>(a.difficulty)), bosses.insert(static_cast<int>(a.boss));
    }
    CHECK(themes.size() == kCommunityStyles && songs.size() == daily::kTracks && difficulties.size() == kDifficultyCount && bosses.size() == 3, "everything gets its turn");
}

void testLevelBuilder() {
    std::set<int> const allowed {1, 40, 8, 9, 39, 35, 36, 12, 13, 47, 111, 660, 201, 202, 203, 1334, 289};
    int const portals[] {12, 13, 47, 111, 660};
    float previous = 1;
    for (int d = 0; d < kDifficultyCount; ++d) {
        float window = 0;
        int levels = 0;
        for (uint64_t seed = 1; seed <= 25; ++seed) {
            BuildConfig c;
            c.seed = seed * 7919;
            c.difficulty = static_cast<Difficulty>(d);
            c.seconds = seed % 3 ? 30 : 90;
            for (int m = 1; m < 5; ++m) c.modes[m] = seed % 4 || (seed >> 2) % 5 == static_cast<uint64_t>(m);
            c.speedChanges = seed % 5 != 0;
            c.beat.period = 60.0 / (110 + seed * 37 % 90);
            c.beat.offset = seed % 7 * 0.1;
            auto level = LevelBuilder::build(c);
            char const* name = kDifficultyNames[d];
            CHECK(level.verified, "%s seed %d cannot be finished", name, static_cast<int>(seed));
            CHECK(std::abs(level.seconds - c.seconds) < 8, "%s: %.0f seconds instead of %d", name, level.seconds, c.seconds);
            CHECK(level.objects.size() > 15 && level.objects.size() < 20000, "%s: %d objects", name, static_cast<int>(level.objects.size()));
            CHECK(level.offBeat < 0.025f, "%s: clicks are %.1f ms off the beat", name, level.offBeat * 1000);
            std::set<std::tuple<int, int, int>> places;
            for (auto const& o : level.objects) {
                CHECK(allowed.count(o.id), "%s: unexpected object %d", name, o.id);
                CHECK(o.y > 0 && o.y < 361, "%s: object %d at height %.0f", name, o.id, o.y);
                CHECK(o.x > 300 && o.x < level.endX, "%s: object %d at %.0f", name, o.id, o.x);
                CHECK(places.emplace(o.id, static_cast<int>(o.x), static_cast<int>(o.y)).second, "%s: object %d twice at %.0f %.0f", name, o.id, o.x, o.y);
                for (int m = 1; m < 5; ++m) CHECK(c.modes[m] || o.id != portals[m], "%s: mode %d is off", name, m);
                CHECK(c.speedChanges || (o.id != 202 && o.id != 203 && o.id != 1334), "%s: speeds are off", name);
            }
            if (seed <= 3) {
                // Decorating the hardest levels must leave room for the important parts.
                std::vector<ObjInfo> v;
                for (auto const& o : level.objects) {
                    bool spike = o.id == 8 || o.id == 9 || o.id == 39, slope = o.id == 289, solid = o.id == 1 || o.id == 40;
                    v.push_back(obj(spike ? ObjKind::Hazard : slope ? ObjKind::Slope : solid ? ObjKind::Solid : ObjKind::Interactive, o.x, o.y, 30, o.id == 40 ? 14.f : 30.f));
                }
                auto config = GenerationConfig::forStyle(static_cast<int>(seed + d) % kBuiltinStyles);
                auto decorated = DecorationGenerator::generate(LevelAnalyzer::analyze(v), config);
                std::array<int, 9> priorities {};
                for (auto const& p : decorated.objects) ++priorities[std::min<int>(p.priority, 8)];
                std::printf("    %-13s %d s: %zu blocks, %zu decoration, %zu dropped, priorities %d %d %d %d %d\n", name, c.seconds, v.size(), decorated.objects.size(), decorated.dropped, priorities[0], priorities[1], priorities[2], priorities[3], priorities[4]);
                CHECK(priorities[2] > 0 || decorated.dropped == 0, "%s: no room left for outlines", name);
            }
            auto again = LevelBuilder::build(c);
            bool same = again.objects.size() == level.objects.size();
            for (size_t i = 0; same && i < level.objects.size(); ++i) same = level.objects[i].x == again.objects[i].x && level.objects[i].y == again.objects[i].y && level.objects[i].id == again.objects[i].id;
            CHECK(same, "%s: the same seed gives another level", name);
            if (level.clicks) window += level.window, ++levels;

            // Doing nothing must not be enough.
            Simulator sim(level.objects);
            Simulator::State s;
            while (s.x < level.endX && !s.dead) sim.step(s, false);
            CHECK(s.dead, "%s: the level finishes itself", name);
        }
        window /= std::max(1, levels);
        std::printf("  %-13s room per click %.0f ms\n", kDifficultyNames[d], window * 1000);
        CHECK(window < previous, "%s is not harder than the one before", kDifficultyNames[d]);
        previous = window;
    }
}

void testDecoBlocks() {
    auto block = [](int c, int r, bool deco) { ObjInfo o; o.kind = ObjKind::Solid; o.x = c * 30 + 15; o.y = r * 30 + 15; o.deco = deco; return o; };
    std::vector<ObjInfo> v;
    for (int c = 0; c < 60; ++c) for (int r = 0; r < 3; ++r) v.push_back(block(c, r, false));
    for (int c = 20; c < 24; ++c) v.push_back(block(c, 6, true));
    v.push_back(block(40, 2, true));
    for (int style = 0; style < kBuiltinStyles; ++style) {
        auto cfg = GenerationConfig::forStyle(style);
        cfg.onlyBackground = true;
        size_t marked = 0, back = 0;
        for (auto const& o : DecorationGenerator::generate(v, cfg).objects) {
            if (o.zLayer < ZT1) { ++back; continue; }
            bool near = (o.x > 18 * 30 && o.x < 26 * 30 && o.y > 4 * 30) || (o.x > 39 * 30 && o.x < 42 * 30);
            CHECK(near, "%s: decoration at %f, %f without a Deco Block", cfg.name.c_str(), o.x, o.y);
            marked += near;
        }
        CHECK(marked > 5 && back > 20, "%s: %zu marked, %zu background", cfg.name.c_str(), marked, back);
        cfg.background = 0;
        CHECK(DecorationGenerator::generate({v.begin(), v.begin() + 180}, cfg).objects.empty(), "%s: places without a Deco Block", cfg.name.c_str());
    }
}

/// Measured in the game: a cube that holds the button does not jump on the ground a spider orb brings it to.
void testSpiderOrb() {
    // A plank that is behind the middle of the player does not stop the orb.
    for (auto [behind, y] : {std::pair {12.f, 195.f}, {14.f, 195.f}, {17.f, 225.f}, {24.f, 225.f}, {-26.f, 195.f}, {-33.f, 225.f}}) {
        std::vector<BuildObject> objects;
        for (int i = 0; i < 40; ++i) objects.push_back({part::Block, i * 30 + 15.f, 255});
        objects.push_back({part::Plank, 200 - behind, 217, true}), objects.push_back({part::OrbSpider, 200, 70});
        Simulator::State s;
        s.x = 200, s.y = 70, s.ground = false;
        Simulator(objects).step(s, true);
        CHECK(std::abs(s.y - y) < 0.1, "plank %.0f behind: %.1f", behind, s.y);
    }
    for (bool let : {false, true}) {
        std::vector<BuildObject> objects;
        for (int i = 0; i < 40; ++i) objects.push_back({part::Block, i * 30 + 15.f, 255});
        BuildObject orb {part::OrbSpider, 200, 70};
        orb.rot = 180;
        objects.push_back(orb);
        Simulator const sim(objects);
        Simulator::State s;
        s.x = 199, s.y = 70, s.ground = false, s.flipped = true;
        sim.step(s, true);
        CHECK(s.ground && std::abs(s.y - 15) < 0.1, "the orb brings it to the ground: %.1f", s.y);
        if (let) sim.step(s, false);
        for (int i = 0; i < 10; ++i) sim.step(s, true);
        CHECK(let ? s.y > 20 : std::abs(s.y - 15) < 0.1, "let go %d: %.1f", let, s.y);
    }
}

void testDecoStyles() {
    std::vector<ObjInfo> v;
    for (int c = 0; c < 40; ++c) { ObjInfo o; o.kind = ObjKind::Solid; o.x = c * 30 + 15; o.y = 15; v.push_back(o); }
    for (int c = 20; c < 24; ++c) { ObjInfo o; o.kind = ObjKind::Solid; o.x = c * 30 + 15; o.y = c < 22 ? 195.f : 15.f; o.deco = true; o.decoStyle = c < 22 ? 4 : 7; v.push_back(o); }
    for (bool only : {false, true}) {
        auto cfg = GenerationConfig::forStyle(5);
        cfg.onlyBackground = only;
        std::array<int, kBuiltinStyles + 1> count {};
        auto const made = DecorationGenerator::generate(v, cfg);
        for (auto const& o : made.objects) {
            // The style whose colours it has
            int style = -1;
            for (int s : {4, 7}) if (o.style >= 0 && made.palettes.at(static_cast<size_t>(o.style)).roles == builtinStyles()[static_cast<size_t>(s)].palette.roles) style = s;
            ++count[style + 1];
            if (style == 4) CHECK(o.x > 550 && o.x < 710 && o.y > 100, "style 4 at %f %f", o.x, o.y);
            if (style == 7) CHECK(o.x > 610 && o.x < 770 && o.y < 100, "style 7 at %f %f", o.x, o.y);
            if (o.style < 0 && o.zLayer >= ZT1) CHECK(!(o.x > 662 && o.x < 718 && o.y < 28 && o.y > 2), "two styles in one place at %f %f", o.x, o.y);
        }
        CHECK(count[0] > 10 && count[5] > 3 && count[8] > 3, "styles: %d %d %d", count[0], count[5], count[8]);
    }
}

static bool same(Palette const& a, Palette const& b) { return a.roles == b.roles && a.sky == b.sky && a.ground == b.ground; }

/// The options of version 2.1.0
static void testIdeas() {
    auto const lvl = level(400);
    auto a = LevelAnalyzer::analyze(lvl);
    float const end = (a.c0 + a.cols) * kCell;
    // Nothing may be far behind the level, or it would last longer.
    auto check = [&](GenerationConfig const& c, char const* what) {
        auto r = DecorationGenerator::generate(lvl, c);
        auto again = DecorationGenerator::generate(lvl, c);
        CHECK(!r.objects.empty() && r.objects.size() == again.objects.size(), "%s: %zu and %zu", what, r.objects.size(), again.objects.size());
        for (auto const& o : r.objects) {
            CHECK(std::isfinite(o.x) && std::isfinite(o.y) && o.sx > 0 && o.sy > 0, "%s: object %d", what, o.id);
            CHECK(o.style < static_cast<int>(r.palettes.size()), "%s: palette %d", what, o.style);
        }
        return r;
    };
    for (int s = 0; s < kBuiltinStyles; ++s) {
        auto c = GenerationConfig::forStyle(s);
        c.detail = 100;
        auto const normal = check(c, "normal");
        c.detail = 200;
        auto const ultra = check(c, "ultra");
        CHECK(ultra.objects.size() > normal.objects.size() * 21 / 20, "%s: ultra %zu, normal %zu", c.name.c_str(), ultra.objects.size(), normal.objects.size());
        c.detail = 100, c.lowDetail = true;
        auto const low = check(c, "low");
        CHECK(low.objects.size() < normal.objects.size() * 6 / 10, "%s: low %zu, normal %zu", c.name.c_str(), low.objects.size(), normal.objects.size());
        c.lowDetail = false, c.blocks3D = true;
        auto const deep = check(c, "3D");
        CHECK(deep.objects.size() > normal.objects.size(), "3D adds objects");
        for (auto const& o : deep.objects) if (o.zLayer == ZB2 && o.zOrder >= -20 && o.zOrder <= -18) CHECK(o.x < end + 30, "3D at %.0f", o.x);
        if (s < 3) std::printf("%-10s normal %zu, ultra %zu, low %zu, 3D %zu\n", c.name.c_str(), normal.objects.size(), ultra.objects.size(), low.objects.size(), deep.objects.size());
    }
    {   // two themes after the first one
        auto c = GenerationConfig::forStyle(styleIndex("neon"));
        c.parts = {{styleIndex("hell"), 30}, {styleIndex("ice"), 70}};
        auto r = check(c, "parts");
        CHECK(r.fades.size() == 2 && r.palettes.size() == 6, "%zu fades, %zu palettes", r.fades.size(), r.palettes.size());
        CHECK(same(r.palettes.back(), builtinStyles()[styleIndex("ice")].palette), "ends in ice");
        int bare = 0;
        std::vector<char> have(static_cast<size_t>(a.cols * a.rows));
        for (auto const& o : r.objects) if (o.base == Role::Fill && o.zLayer == ZT1 && o.zOrder == 8) {
            for (int row = 0; row < a.rows; ++row) for (int col = 0; col < a.cols; ++col) {
                float const x = (col + a.c0) * 30 + 15.f, y = (row + a.r0) * 30 + 15.f;
                if (std::abs(x - o.x) < o.sx * 15 && std::abs(y - o.y) < o.sy * 15) have[static_cast<size_t>(row * a.cols + col)] = 1;
            }
        }
        for (int row = 0; row < a.rows; ++row) for (int col = 0; col < a.cols; ++col) if (a.solid(col + a.c0, row + a.r0) && !(a.at(col + a.c0, row + a.r0) & CellHazard) && !have[static_cast<size_t>(row * a.cols + col)]) ++bare;
        CHECK(bare == 0, "%d blocks without a theme", bare);
        for (auto const& o : r.objects) {
            if (o.x < end * 0.2f) CHECK(o.style == -1, "the start is the first theme: %d", o.style);
            if (o.x > end * 0.9f) CHECK(o.style == 5, "the end is the last theme: %d", o.style);
        }
    }
    {   // one part of the level
        auto c = GenerationConfig::forStyle(1);
        auto const all = check(c, "all");
        c.ranged = true, c.rangeFrom = 3000, c.rangeTo = 4500;
        auto const some = check(c, "range");
        size_t inside = 0;
        for (auto const& o : all.objects) inside += o.x >= 3000 && o.x < 4500;
        CHECK(some.objects.size() == inside, "%zu instead of %zu", some.objects.size(), inside);
        for (auto const& o : some.objects) CHECK(o.x >= 3000 && o.x < 4500, "outside: %.0f", o.x);
    }
    {   // the name and the light at the end
        auto c = GenerationConfig::forStyle(0);
        auto const plain = check(c, "plain");
        c.intro = true, c.title = "Cursed Orbit";
        auto const r = check(c, "intro");
        CHECK(std::count_if(r.objects.begin(), r.objects.end(), [](auto const& o) { return o.id == kTextObject; }) == 1, "one name");
        float before = 0, after = 0;
        for (auto const& o : plain.objects) before = std::max(before, o.x);
        for (auto const& o : r.objects) after = std::max(after, o.x);
        CHECK(after <= std::max(before, end), "the level gets longer: %.0f, was %.0f", after, before);
        c.title.clear();
        for (auto const& o : check(c, "no name").objects) CHECK(o.id != kTextObject, "no name");
    }
    {   // codes
        Rng rng(5);
        for (int i = 0; i < 300; ++i) {
            auto c = GenerationConfig::forStyle(rng.below(kBuiltinStyles));
            for (auto& v : c.palette.roles) v = {static_cast<uint8_t>(rng.below(256)), static_cast<uint8_t>(rng.below(256)), static_cast<uint8_t>(rng.below(256))};
            c.detail = static_cast<float>(rng.below(201)), c.glow = static_cast<float>(rng.below(101)), c.symmetry = rng.chance(0.5f), c.blocks3D = rng.chance(0.5f);
            c.custom = true, c.name = "Test " + std::to_string(i);
            auto const code = themeToCode(c);
            auto back = themeFromCode("look at this:  " + code + "\n");
            CHECK(back && same(back->palette, c.palette) && back->style == c.style && back->detail == c.detail && back->glow == c.glow && back->symmetry == c.symmetry && back->blocks3D == c.blocks3D && back->name == c.name && back->custom, "%s", code.c_str());
            auto broken = code;
            size_t const at = 4 + static_cast<size_t>(rng.below(static_cast<int>(code.size()) - 6));
            broken[at] = broken[at] == 'A' ? 'B' : 'A';
            CHECK(!themeFromCode(broken), "a wrong letter: %s", broken.c_str());
            CHECK(!themeFromCode(code.substr(0, code.size() - 3)), "too short");
            if (!i) std::printf("%s\n", code.c_str());
        }
        CHECK(!themeFromCode("") && !themeFromCode("AB1.") && !themeFromCode("hello"), "no code");
    }
    {   // descriptions
        auto now = GenerationConfig::forStyle(styleIndex("candy"));
        struct Case { char const* text; char const* style; int difficulty; int seconds; };
        for (auto const& t : {Case {"donker, ijs, snel", "ice", 4, 0}, {"dark ice, fast", "ice", 4, 0}, {"A scary castle, easy demon, 90 seconds", nullptr, 5, 90}, {"vuur en lava, extreem, 2 minuten", "fire", 9, 120},
                {"onderwater met blauw licht", "aqua", -1, 0}, {"space", "space", -1, 0}, {"extreme demon in hell", "hell", 9, 0}, {"kerst", "christmas", -1, 0}, {"iets heel anders", "candy", -1, 0}, {"medium demon", "candy", 6, 0}, {"nine circles rood", "nine-circles", -1, 0}, {"help", "candy", -1, 0}}) {
            auto d = describe(t.text, now);
            CHECK(!t.style || d.config.styleDef().key == t.style, "%s: %s", t.text, d.config.styleDef().key.c_str());
            CHECK(d.difficulty == t.difficulty, "%s: difficulty %d", t.text, d.difficulty);
            CHECK(d.seconds == t.seconds, "%s: %d seconds", t.text, d.seconds);
        }
        auto bits = [](std::initializer_list<Mode> list) { int b = 0; for (auto m : list) b |= 1 << static_cast<int>(m); return b; };
        struct Forms { char const* text; int modes; char const* style; };
        for (auto const& t : {Forms {"dark, ice, ship and wave", bits({Mode::Ship, Mode::Wave}), "ice"}, {"alleen ship", bits({Mode::Ship}), "candy"}, {"geen bal of ufo", 255 & ~bits({Mode::Ball, Mode::Ufo}), "candy"},
                {"no wave, fire", 255 & ~bits({Mode::Wave}), "fire"}, {"ship en ball maar geen ship", bits({Mode::Ball}), "candy"}, {"tidal wave", 0, "tidal-wave"}, {"tidal wave with wave", bits({Mode::Wave}), "tidal-wave"},
                {"cube ship ball ufo wave robot spider swing", 255, "candy"}, {"all gamemodes, neon", 255, "neon"}, {"robots en spinnen", bits({Mode::Robot, Mode::Spider}), "candy"}, {"space", 0, "space"}, {"geen ship", 254 & ~bits({Mode::Ship}) | 1, "candy"},
                {"no cube or ship or ball or ufo or wave or robot or spider or swing", 0, "candy"}, {"geen", 0, "candy"}}) {
            auto d = describe(t.text, now);
            CHECK(d.modes == t.modes, "%s: gamemodes %d instead of %d", t.text, d.modes, t.modes);
            CHECK(d.config.styleDef().key == t.style, "%s: %s", t.text, d.config.styleDef().key.c_str());
        }
        // Other words, typing errors, whole sentences
        struct Loose { char const* text; char const* style; };
        for (auto const& t : {Loose {"een griezelig spookhuis met zombies", "halloween"}, {"on the beach with coral", "aqua"}, {"draken en magma", "fire"}, {"alien universe", "space"}, {"tropical temple", "jungle"}, {"pyramids", "desert"}, {"santa", "christmas"}, {"chocolade", "candy"},
                {"diamanten", "crystal-cave"}, {"koning en ridders", "castle"}, {"magical unicorn", "final-fantasy"}, {"radioactief lab", "toxic"}, {"hallowen", "halloween"}, {"cyberpnuk", "cyberpunk"}, {"woestijm", "desert"}, {"minecraft", "arcade"}, {"moord en bloed", "slaughter"},
                {"ik wil graag een level met heel veel blokken", "candy"}, {"please make something great with other things", "candy"}, {"a level where there is water", "aqua"}, {"steampnk treinen", "steampunk"}, {"vloedgolf", "tidal-wave"}, {"hacker matrix", "cyberpunk"}, {"backrooms", "nullscapes"}, {"emptiness", "null"}, {"rusty warehouse", "industrial"}, {"paradijs", "cloud-kingdom"}}) {
            auto d = describe(t.text, now);
            CHECK(d.config.styleDef().key == t.style, "%s: %s", t.text, d.config.styleDef().key.c_str());
        }
        CHECK(describe("lastig, vliegen", now).difficulty == 3 && describe("lastig, vliegen", now).modes == bits({Mode::Ship}), "flying");
        CHECK(describe("beginner", now).difficulty == 0 && describe("razendsnel", now).difficulty == 4 && describe("eindeloos", now).seconds == 120, "more words");
        CHECK(describe("eindbaas", now).boss == 1 && describe("no boss", now).boss == 0 && describe("fire", now).boss == -1, "boss");
        CHECK(describe("ik wil graag een level met heel veel blokken", now).understood.empty(), "plain words");
        CHECK(describe("griezelig", now).understood == std::vector<std::string> {"griezelig"}, "shows what was typed");
        for (auto const& [from, to] : {std::pair {"crimson", 0}, {"navy", 2}, {"lime", 1}}) {
            auto const g = describe(from, now).config.palette.roles[static_cast<size_t>(Role::Glow)];
            CHECK((to == 0 ? g.r : to == 1 ? g.g : g.b) > 180, "%s", from);
        }
        auto light = [](RGB c) { return c.r + c.g + c.b; };
        auto dark = describe("dark candy", now), bright = describe("bright candy", now), red = describe("rood neon", now);
        CHECK(light(dark.config.palette.sky) < light(now.palette.sky) && light(dark.config.palette.sky) < light(bright.config.palette.sky), "dark is darker");
        auto const glow = red.config.palette.roles[static_cast<size_t>(Role::Glow)];
        CHECK(glow.r > 200 && glow.g < 90, "red is red");
        CHECK(describe("ultra detail, 3d", now).config.detail == 200 && describe("ultra detail, 3d", now).config.blocks3D, "ultra and 3D");
        CHECK(describe("geen gloed", now).config.glow == 0 && describe("", now).understood.empty(), "no glow");
        auto dull = describe("donker groen", now).config;
        CHECK(light(dull.palette.sky) < 200 && dull.palette.sky.g >= dull.palette.sky.r, "dark green");
    }
    {   // the colours of another level
        std::string s = "kS38,1_10_2_20_3_60_6_1000_7_1|1_5_2_10_3_30_6_1001_7_1|1_12_2_8_3_20_6_1_7_1|1_255_2_60_3_40_5_1_6_2_7_1|1_250_2_250_3_255_6_3_7_1|6_4_9_2_7_1,kA2,0;";
        for (int i = 0; i < 300; ++i) s += "1,211,2," + std::to_string(i * 30) + ",3,15,21,1;1,1887,2," + std::to_string(i * 30) + ",3,45,21,2;1,211,2," + std::to_string(i * 30) + ",3,31,21,3,128,1,129,0.1;";
        auto c = styleOfLevel(s, GenerationConfig::forStyle(0));
        CHECK(c.has_value(), "a style");
        if (c) {
            CHECK((c->palette.sky == RGB {10, 20, 60}) && (c->palette.ground == RGB {5, 10, 30}), "sky and ground");
            CHECK((c->palette.roles[0] == RGB {12, 8, 20}), "the dark one is inside the blocks");
            CHECK(c->palette.roles[static_cast<size_t>(Role::Glow)].r > 240 && c->palette.roles[static_cast<size_t>(Role::Line)].b > 240, "red light, white lines");
        }
        for (char const* bad : {"", ";", "abc", "kS38,;1,1;", "kS38,1_,;;;1,,2,;", "kS38,6_1_9_1|||,;1"}) CHECK(!styleOfLevel(bad, GenerationConfig::forStyle(0)), "%s", bad);
    }
    for (uint64_t seed : {3, 8}) {   // the sky pulses only now and then
        BuildConfig c;
        c.everything = true, c.difficulty = Difficulty::Normal, c.seconds = 40, c.seed = seed, c.effects = 1u << static_cast<int>(Effect::Pulse);
        c.beat.confidence = 1, c.beat.period = 0.4, c.beat.energy.assign(60, 0.9f);
        auto const built = LevelBuilder::build(c);
        CHECK(built.verified, "a level");
        auto const plan = planEffects(built, c);
        CHECK(plan.size() >= 2 && plan.size() <= 11, "%zu pulses in %.0f seconds", plan.size(), built.seconds);
        std::printf("%zu pulses in %.0f seconds\n", plan.size(), built.seconds);
    }
    {   // drops
        BeatMap b;
        b.confidence = 1, b.period = 0.5;
        for (int i = 0; i < 40; ++i) b.energy.push_back(i < 8 ? 0.3f : i < 16 ? 0.9f : i < 24 ? 0.25f : 1.f);
        auto d = findDrops(b, 80);
        CHECK(d.size() == 2 && std::abs(d[0].time - 16) < 0.1f && std::abs(d[1].time - 48) < 0.1f, "%zu drops", d.size());
        b.energy.assign(40, 0.8f);
        CHECK(findDrops(b, 80).empty() && findDrops({}, 80).empty(), "a flat song has none");
    }
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // YFAD_PART=1..5 runs one part, so they can run at the same time; without it all of them run.
    auto const* only = std::getenv("YFAD_PART");
    auto part = [&](int n) { return !only || std::atoi(only) == n; };
    if (part(1)) testBeat(), testBackground();
    if (part(2)) testDecoBlocks(), testDecoStyles(), testSpiderOrb(), testDaily(), testAnalyzer(), testDatabase();
    if (part(3)) testLevelBuilder();
    if (part(4)) testStyles(), testSettings(), testSymmetry(), testExistingDecoration(), testLarge();
    if (part(5)) testIdeas();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
