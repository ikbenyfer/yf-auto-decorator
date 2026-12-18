// Platformer levels in the real game. Developer tool, not in release builds.
#include "Bot.hpp"
#include <Geode/Geode.hpp>
#include <fstream>
#include <random>
using namespace geode::prelude;
std::string devOut();

// YFAD_DEV=platphys : how somebody walks and jumps in a platformer level. One file for each case.
void devPlatformerPhysics() {
    static std::vector<std::string> names;
    std::vector<BotRun> runs;
    struct Hold { int from, to, what; };  // steps; -1 left, 1 right, 0 jump
    auto add = [&](std::string name, std::string objects, std::vector<Hold> holds, int steps, int lives = 1) {
        BotRun r;
        r.platformer = true;
        r.lives = lives;
        r.objects = objects;
        auto t = std::make_shared<int>(0);
        r.input = [=](BotStep const&) { ++*t; for (auto h : holds) if (!h.what && *t >= h.from && *t < h.to) return true; return false; };
        r.walk = [=](BotStep const&, GJBaseGameLayer* layer) {
            if (*t == 1) for (auto o : CCArrayExt<GameObject*>(layer->m_objects)) if (o->m_objectID == 2063 || o->m_objectID == 3600) log::info("{}: {}", name, std::string(o->getSaveString(layer)));
            if (*t > steps) { static_cast<PlayLayer*>(layer)->levelComplete(); return 0; }
            for (auto h : holds) if (h.what && *t >= h.from && *t < h.to) return h.what;
            return 0;
        };
        runs.push_back(r);
        names.push_back(name);
    };
    auto obj = [](int id, float x, float y, std::string extra = "") { return fmt::format("1,{},2,{},3,{}{};", id, x, y, extra); };
    std::string const distant = obj(1, 6000, 15);
    add("walk", distant, {{100, 600, 1}, {900, 1300, -1}, {1300, 1500, 1}}, 1700);
    add("jump", distant, {{100, 105, 0}, {400, 800, 0}}, 1000);
    add("runjump", distant, {{50, 900, 1}, {400, 405, 0}}, 900);
    add("standjump", distant, {{100, 500, 1}, {100, 105, 0}}, 500);
    add("turn", distant, {{50, 420, 1}, {400, 405, 0}, {420, 700, -1}}, 700);
    add("stop", distant, {{50, 420, 1}, {400, 405, 0}}, 700);
    for (int pad : {35, 140, 1332}) add(fmt::format("pad{}", pad), distant + obj(pad, 300, 2), {{50, 900, 1}}, 900);
    add("orb", distant + obj(36, 500, 45), {{50, 900, 1}, {300, 420, 0}}, 900);
    // Dash orbs: straight, up, down, short, and the other way
    for (int rot : {0, -45, 45, -90, -20}) add(fmt::format("dash{}", rot), distant + obj(1704, 500, 45, fmt::format(",6,{}", rot)), {{50, 900, 1}, {440, 560, 0}}, 900);
    add("dashshort", distant + obj(1704, 500, 45), {{50, 900, 1}, {440, 470, 0}}, 900);
    add("dashstill", distant + obj(1704, 15, 45), {{200, 320, 0}}, 700);
    add("dashback", distant + obj(1704, 200, 105), {{50, 400, 1}, {400, 1200, -1}, {600, 605, 0}, {640, 760, 0}}, 1200);
    add("dashair", distant + obj(1704, 500, 105), {{50, 900, 1}, {400, 405, 0}, {430, 550, 0}}, 900);
    add("dashwall", distant + obj(1704, 500, 45) + obj(1, 705, 45) + obj(1, 705, 75) + obj(1, 705, 15), {{50, 900, 1}, {440, 700, 0}}, 900);
    add("dashpink", distant + obj(1751, 500, 45), {{50, 900, 1}, {440, 560, 0}}, 900);
    add("wall", distant + obj(1, 615, 15) + obj(1, 615, 45), {{50, 900, 1}, {400, 405, 0}}, 900);
    // Does the level end here, and how?
    add("end_x", distant + obj(3600, 600, 200), {{50, 1500, 1}}, 1500);
    add("end_touch", distant + obj(3600, 600, 45, ",11,1"), {{50, 1500, 1}}, 1500);
    add("end_none", obj(1, 600, 15), {{50, 2500, 1}, {250, 2500, 0}}, 2500);
    // A platform that goes from side to side and one that goes up and down, in a loop of spawn triggers
    auto loop = [&](int group, int dx, int dy, float time) {
        std::string const spawned = ",62,1,87,1,57,";
        return obj(1268, -100, 300, fmt::format(",51,{},63,0", group + 1)) + obj(901, 0, 330, fmt::format(",51,{},28,{},29,{},10,{},30,1,85,2{}{}", group, dx, dy, time, spawned, group + 1))
            + obj(1268, 0, 360, fmt::format(",51,{},63,{}{}{}", group + 2, time, spawned, group + 1)) + obj(901, 0, 390, fmt::format(",51,{},28,{},29,{},10,{},30,1,85,2{}{}", group, -dx, -dy, time, spawned, group + 2))
            + obj(1268, 0, 420, fmt::format(",51,{},63,{}{}{}", group + 1, time, spawned, group + 2));
    };
    for (bool side : {true, false}) {
        std::string platform;
        for (int i = 0; i < 4; ++i) platform += obj(1, i * 30 + 315, 15, ",57,10");
        add(side ? "move_x" : "move_y", distant + platform + loop(10, side ? 90 : 0, side ? 0 : 90, 2), {{50, 250, 1}, {180, 185, 0}, {1500, 1505, 0}, {1900, 1960, 1}, {1905, 1910, 0}}, 2400);
        auto& r = runs.back();
        auto file = std::make_shared<std::ofstream>(devOut() + "/pp/" + names.back() + "_platform.csv");
        auto walk = r.walk;
        r.walk = [=](BotStep const& s, GJBaseGameLayer* layer) {
            if (auto list = layer->m_groups.size() > 10 ? layer->m_groups[10] : nullptr; list && list->count()) {
                auto o = static_cast<GameObject*>(list->objectAtIndex(0));
                *file << s.x << "," << s.y << "," << o->getPositionX() << "," << o->getPositionY() << "," << s.ground << "\n";
            }
            return walk(s, layer);
        };
    }
    add("checkpoint", distant + obj(2063, 300, 15) + obj(8, 900, 15) + obj(2063, 600, 15), {{50, 4000, 1}}, 2500, 3);
    add("checkpoint_touch", distant + obj(2063, 300, 15, ",11,1") + obj(8, 900, 15) + obj(2063, 600, 15, ",11,1"), {{50, 4000, 1}}, 2000, 3);
    add("checkpoint_spawn", distant + obj(2063, 300, 45, ",11,1,448,21") + obj(1, 300, 75, ",57,21") + obj(8, 900, 15), {{50, 4000, 1}}, 2000, 3);
    add("ceiling", distant + obj(1, 300, 105) + obj(1, 330, 105) + obj(1, 360, 105), {{50, 900, 1}, {170, 175, 0}}, 700);
    add("spike", distant + obj(8, 400, 15), {{50, 900, 1}}, 900);
    // Random blocks and random buttons, to compare the simulator with
    for (int n = 0; n < 24; ++n) {
        std::mt19937 rng(1000 + n);
        std::string objects = distant;
        std::ofstream list(devOut() + fmt::format("/pp/fuzz{}_objects.csv", n));
        auto put = [&](int id, float x, float y) { objects += obj(id, x, y), list << id << "," << x << "," << y << "\n"; };
        list << "1,6000,15\n";
        for (int c = 4; c < 30; ++c) for (int r = 0; r < 9; ++r) if (int const roll = rng() % 100; roll < 14) put(roll < 10 ? 1 : 40, c * 30 + 15.f, r * 30 + (roll < 10 ? 15.f : roll % 2 ? 23.f : 7.f));
        std::vector<Hold> holds;
        for (int t = 30; t < 2400;) { int const way = rng() % 5 < 3 ? 1 : rng() % 4 ? -1 : 0, length = 20 + rng() % 220; if (way) holds.push_back({t, t + length, way}); t += length; }
        for (int t = 40; t < 2400;) { int const length = 4 + rng() % 150; holds.push_back({t, t + length, 0}); t += length + 4 + rng() % 120; }
        add(fmt::format("fuzz{}", n), objects, holds, 2400);
    }
    // Pads, orbs and going to another place
    for (auto [name, id, y] : {std::tuple {"npad_yellow", 35, 2.f}, {"npad_pink", 140, 2.f}, {"npad_red", 1332, 3.5f}}) add(name, distant + obj(id, 300, y), {{50, 900, 1}}, 900);
    for (auto [name, id] : {std::pair {"norb_yellow", 36}, {"norb_pink", 141}, {"norb_red", 1333}}) {
        add(name, distant + obj(id, 330, 75), {{50, 900, 1}, {238, 244, 0}, {290, 294, 0}}, 900);
        add(std::string(name) + "_held", distant + obj(id, 330, 75), {{50, 900, 1}, {238, 900, 0}}, 900);
    }
    add("norb_near", distant + obj(36, 330, 105), {{50, 900, 1}, {238, 244, 0}, {262, 266, 0}, {274, 278, 0}, {286, 290, 0}, {298, 302, 0}}, 700);
    add("ntele_trigger", distant + obj(3022, 300, 15, ",51,10,11,1") + obj(1764, 900, 75, ",57,10"), {{50, 2000, 1}}, 600);
    add("ntele_portal", distant + obj(2064, 300, 15, ",51,10") + obj(1764, 900, 75, ",57,10"), {{50, 2000, 1}}, 600);
    add("ntele_linked", distant + obj(2902, 300, 15, ",51,10") + obj(1764, 900, 75, ",57,10"), {{50, 2000, 1}}, 600);
    for (auto [name, id] : {std::pair {"opress_yellow", 36}, {"opress_pink", 141}, {"opress_red", 1333}}) {
        add(name, distant + obj(id, 330, 105), {{50, 900, 1}, {238, 244, 0}, {306, 310, 0}}, 900);
        add(std::string(name) + "_edge", distant + obj(id, 330, 75), {{50, 900, 1}, {238, 244, 0}, {325, 900, 0}}, 700);
    }
    add("opress_twice", distant + obj(36, 330, 75), {{50, 280, 1}, {238, 244, 0}, {310, 312, 0}, {330, 332, 0}, {350, 352, 0}, {370, 372, 0}, {390, 392, 0}, {410, 412, 0}, {430, 432, 0}, {450, 452, 0}}, 700);
    add("opad_twice", distant + obj(35, 300, 2), {{50, 278, 1}}, 900);
    add("ostart_tele", distant + obj(3022, 0, 15, ",51,10,11,1") + obj(1764, 900, 675, ",57,10") + obj(1, 900, 645) + obj(1, 930, 645), {{200, 220, 1}}, 400);
    // The same in a ship
    size_t const first = runs.size();
    add("ship_fly", distant, {{100, 900, 1}, {200, 320, 0}, {420, 460, 0}, {520, 530, 0}, {600, 700, 0}}, 1000);
    add("ship_up", distant, {{50, 1400, 0}}, 1500);
    add("ship_turn", distant, {{20, 160, 0}, {180, 200, 0}, {230, 250, 0}, {280, 300, 0}, {330, 350, 0}, {380, 400, 0}, {430, 450, 0}, {480, 500, 0}, {100, 400, 1}, {400, 560, -1}}, 700);
    add("ship_stop", distant, {{20, 160, 0}, {180, 200, 0}, {230, 250, 0}, {280, 300, 0}, {330, 350, 0}, {380, 400, 0}, {430, 450, 0}, {480, 500, 0}, {100, 400, 1}}, 800);
    add("ship_wall", distant + obj(1, 400, 135) + obj(1, 400, 105) + obj(1, 400, 165) + obj(1, 400, 75) + obj(1, 400, 45) + obj(1, 400, 15), {{20, 160, 0}, {180, 200, 0}, {230, 250, 0}, {280, 300, 0}, {330, 350, 0}, {380, 400, 0}, {100, 600, 1}}, 700);
    add("ship_spike", distant + obj(8, 400, 15), {{100, 700, 1}}, 700);
    add("ship_check", distant + obj(2063, 300, 15, ",11,1") + obj(8, 600, 15), {{50, 4000, 1}}, 1200, 2);
    for (int n = 0; n < 6; ++n) {
        std::mt19937 rng(4000 + n);
        std::vector<Hold> holds;
        for (int t = 30; t < 1500;) { int const way = static_cast<int>(rng() % 3) - 1, length = 20 + rng() % 160; if (way) holds.push_back({t, t + length, way}); t += length; }
        for (int t = 20; t < 1500;) { int const length = 10 + rng() % 70; holds.push_back({t, t + length, 0}); t += length + 10 + rng() % 70; }
        add(fmt::format("ship_fuzz{}", n), distant, holds, 1500);
    }
    for (size_t i = first; i < runs.size(); ++i) runs[i].mode = 1;
    if (auto only = std::getenv("YFAD_ONLY")) for (size_t i = names.size(); i-- > 0;) if (!names[i].starts_with(only)) names.erase(names.begin() + i), runs.erase(runs.begin() + i);
    CCScheduler::get()->setTimeScale(4);
    botPlay(runs, [](size_t i, BotResult const& r) {
        std::ofstream f(devOut() + "/pp/" + names[i] + ".csv");
        f.precision(9);
        for (auto const& s : r.steps) f << s.x << "," << s.y - 90 << "," << s.vy << "," << s.ground << "," << s.down << "," << s.way << "," << s.vx << "," << s.ramp << "\n";
        log::info("{} steps {} died {} by {} completed {} at {} {}", names[i], r.steps.size(), r.died, r.killer, r.completed, r.x, r.y);
    }, [] { std::ofstream(devOut() + "/done.txt") << "ok"; TerminateProcess(GetCurrentProcess(), 0); });
}
