// Unit tests for the analyzer, database and generator. They run without Geometry Dash:
//   tests\run-tests.bat
// The editor side (inserting, undo, saving) is covered by the in-game self test in tools/DevTools.cpp.
#include "DailyPlan.hpp"
#include "Canvas.hpp"
#include "DecorationGenerator.hpp"
#include "LevelBuilder.hpp"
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

void testDecoStyles() {
    std::vector<ObjInfo> v;
    for (int c = 0; c < 40; ++c) { ObjInfo o; o.kind = ObjKind::Solid; o.x = c * 30 + 15; o.y = 15; v.push_back(o); }
    for (int c = 20; c < 24; ++c) { ObjInfo o; o.kind = ObjKind::Solid; o.x = c * 30 + 15; o.y = c < 22 ? 195.f : 15.f; o.deco = true; o.decoStyle = c < 22 ? 4 : 7; v.push_back(o); }
    for (bool only : {false, true}) {
        auto cfg = GenerationConfig::forStyle(5);
        cfg.onlyBackground = only;
        std::array<int, kBuiltinStyles + 1> count {};
        for (auto const& o : DecorationGenerator::generate(v, cfg).objects) {
            ++count[o.style + 1];
            if (o.style == 4) CHECK(o.x > 550 && o.x < 710 && o.y > 100, "style 4 at %f %f", o.x, o.y);
            if (o.style == 7) CHECK(o.x > 610 && o.x < 770 && o.y < 100, "style 7 at %f %f", o.x, o.y);
            if (o.style < 0 && o.zLayer >= ZT1) CHECK(!(o.x > 662 && o.x < 718 && o.y < 28 && o.y > 2), "two styles in one place at %f %f", o.x, o.y);
        }
        CHECK(count[0] > 10 && count[5] > 3 && count[8] > 3, "styles: %d %d %d", count[0], count[5], count[8]);
    }
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // YFAD_PART=1..4 runs one part, so they can run at the same time; without it all of them run.
    auto const* only = std::getenv("YFAD_PART");
    auto part = [&](int n) { return !only || std::atoi(only) == n; };
    if (part(1)) testBeat(), testBackground();
    if (part(2)) testDecoBlocks(), testDecoStyles(), testDaily(), testAnalyzer(), testDatabase();
    if (part(3)) testLevelBuilder();
    if (part(4)) testStyles(), testSettings(), testSymmetry(), testExistingDecoration(), testLarge();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
