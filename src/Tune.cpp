#include "Tune.hpp"
#include <algorithm>
#include <cmath>
#include <map>

namespace yfad {
namespace {
    using Objects = std::vector<BuildObject>;

    bool spike(int id) { return id == part::Spike || id == part::SmallSpike || id == part::MiniSpike; }
    /// From the surface it stands on to its middle
    float middleOf(int id) { return id == part::Spike ? 15.f : id == part::MiniSpike ? 9.5f : 6.75f; }

    struct Run {
        std::vector<Simulator::State> states;  // before every step
        std::vector<char> downs;
        bool done = false;
    };

    /// With a detour: the normal way, with this way to a coin in it
    Run play(BuildResult const& level, BuildConfig const& config, Detour const* detour = nullptr) {
        Run out;
        Simulator const sim(level.objects);
        Simulator::State s;
        s.mode = config.startMode, s.speed = config.startSpeed, s.mini = config.startMini;
        s.y = halfOf(s.mode, s.mini);
        bool down = false;
        for (size_t next = 0; s.x < level.endX && !s.dead && out.states.size() < 400000;) {
            while (next < level.solution.size() && level.solution[next].x <= s.x + 0.01f) down = level.solution[next++].down;
            if (size_t const at = out.states.size(); detour && at >= static_cast<size_t>(detour->from)) {
                size_t const in = at - detour->from;
                if (in < detour->downs.size()) down = detour->downs[in] != 0;
                else if (in == detour->downs.size() && next) down = level.solution[next - 1].down;  // as it is on the normal way
            }
            out.states.push_back(s), out.downs.push_back(down);
            sim.step(s, down);
        }
        out.done = !s.dead && s.x >= level.endX;
        return out;
    }

    class Tuner {
        Run const& m_run;
        std::vector<Run> const& m_coins;
        std::vector<int> m_presses;
        std::multimap<float, BuildObject> m_objects;
    public:
        Tuner(Run const& run, std::vector<Run> const& coins, Objects const& objects) : m_run(run), m_coins(coins) {
            for (size_t i = 1; i < run.downs.size(); ++i) if (run.downs[i] && !run.downs[i - 1]) m_presses.push_back(static_cast<int>(i));
            for (auto const& o : objects) m_objects.emplace(o.x, o);
        }
        std::multimap<float, BuildObject>& objects() { return m_objects; }
        Objects around(float from, float to) const {
            Objects out;
            for (auto it = m_objects.lower_bound(from); it != m_objects.end() && it->first <= to; ++it) out.push_back(it->second);
            return out;
        }
        int stepAt(float x) const {
            auto it = std::lower_bound(m_run.states.begin(), m_run.states.end(), x, [](auto const& s, float at) { return s.x < at; });
            return static_cast<int>(std::min<size_t>(it - m_run.states.begin(), m_run.states.size() - 1));
        }
        /// Does the click survive when it comes this many steps later, and is let go as much later?
        bool survives(Simulator const& sim, int press, int late) const {
            int const size = static_cast<int>(m_run.downs.size());
            int release = press;
            while (release < size && m_run.downs[release]) ++release;
            int next = release;
            while (next < size && !m_run.downs[next]) ++next;
            int const start = std::max(0, press - std::max(0, -late)), end = std::min({size, release + 50, std::max(release + std::abs(late) + 1, next - 12)});
            auto s = m_run.states[start];
            for (int i = start; i < end; ++i) {
                sim.step(s, i >= press + late && i < release + late);
                if (s.dead) return false;
            }
            return true;
        }
        /// Every click near here that may be off this much with the first objects, also may with the second.
        bool keeps(Simulator const& old, Simulator const& now, float x, int slip) const {
            int const from = stepAt(x - 260), to = stepAt(x + 60);
            auto s = m_run.states[from];
            for (int i = from; i < to; ++i) if (now.step(s, m_run.downs[i]), s.dead) return false;
            for (auto const& way : m_coins) {
                auto it = std::lower_bound(way.states.begin(), way.states.end(), x - 90, [](auto const& a, float at) { return a.x < at; });
                for (auto t = it == way.states.end() ? Simulator::State {} : *it; it != way.states.end() && it->x < x + 90; ++it) {
                    if (now.step(t, way.downs[it - way.states.begin()]), t.dead) return false;
                }
            }
            for (int press : m_presses) {
                if (press < from || press > to) continue;
                for (int late : {-slip, -slip / 2, slip / 2, slip}) if (late && survives(old, press, late) && !survives(now, press, late)) return false;
            }
            return true;
        }
        /// How many clicks that were a bit early or late are fine in the first, and not in the second?
        int tighter(Simulator const& loose, Simulator const& tight, float x) const {
            int const from = stepAt(x - 260), to = stepAt(x + 60);
            int count = 0;
            for (int press : m_presses) {
                if (press < from || press > to) continue;
                for (int late : {2, 4, 6, 8, 11, 14, 18}) for (int way : {-1, 1}) count += survives(loose, press, late * way) && !survives(tight, press, late * way);
            }
            return count;
        }
        float nearest(float x, float y) const {
            float best = 1e9f;
            for (int i = stepAt(x - 120), end = stepAt(x + 120); i < end; i += 3) best = std::min(best, static_cast<float>(std::hypot(m_run.states[i].x - x, m_run.states[i].y - y)));
            return best;
        }
        /// In milliseconds
        float window() const {
            double total = 0;
            int count = 0;
            for (int press : m_presses) {
                float const x = static_cast<float>(m_run.states[press].x);
                Simulator const sim(around(x - 150, x + 450));
                int early = 0, late = 0;
                while (early < 20 && survives(sim, press, -early - 1)) ++early;
                while (late < 20 && survives(sim, press, late + 1)) ++late;
                total += early + late + 1, ++count;
            }
            return count ? static_cast<float>(total / count * 1000 / 240) : 0.f;
        }
    };
}

    int openCoins(BuildResult const& level, BuildConfig const& config) {
        return static_cast<int>(std::count_if(level.detours.begin(), level.detours.end(), [&](Detour const& d) { return play(level, config, &d).done; }));
    }

    Tuned retune(BuildResult const& level, BuildConfig const& config, bool harder, uint64_t seed) {
        Tuned out;
        out.level = level;
        out.level.verified = false;
        auto const run = play(level, config);
        if (!run.done) return out;
        std::vector<Run> ways;
        for (auto const& d : level.detours) if (auto way = play(level, config, &d); way.done) ways.push_back(std::move(way));
        Tuner tuner(run, ways, level.objects);
        auto& all = tuner.objects();
        out.before = tuner.window();
        Rng rng(seed);
        constexpr std::array slips {9, 8, 7, 6, 5, 4, 3, 2, 2, 1};
        // Every next time a bit less
        int const slip = std::max(2, static_cast<int>(std::lround(slips[static_cast<size_t>(config.difficulty)] * std::pow(0.65, std::max(0, level.buffs)))));
        // The ways to the coins stay as they are.
        std::vector<std::pair<float, float>> coins;
        for (auto const& d : level.detours) {
            size_t const last = run.states.size() - 1;
            coins.push_back({static_cast<float>(run.states[std::min<size_t>(d.from, last)].x) - 60, static_cast<float>(run.states[std::min<size_t>(d.from + d.downs.size(), last)].x) + 120});
        }
        auto free = [&](float x) { return std::none_of(coins.begin(), coins.end(), [x](auto const& c) { return x > c.first && x < c.second; }); };
        auto near = [&](float x, float y, float high, bool onlySpecial) {
            float const space = 30;
            for (auto it = all.lower_bound(x - 60); it != all.end() && it->first <= x + 60; ++it) {
                auto const& o = it->second;
                bool const plain = o.id == part::Block || o.id == part::Plank || spike(o.id) || o.id == part::Pit;
                if (plain && onlySpecial) continue;
                auto const size = hitbox(o.id);
                float const slack = plain ? -0.5f : 11.5f;
                if (std::abs(o.x - x) < (plain && o.id != part::Plank ? 15.f : size.w / 2) + space / 2 + slack && std::abs(o.y - y) < (spike(o.id) ? middleOf(o.id) : size.h / 2 * o.tall) + high / 2 + slack) return true;
            }
            return false;
        };
        auto solidAt = [&](float x, float y) {
            auto [from, to] = all.equal_range(x);
            return std::any_of(from, to, [y](auto const& it) { return it.second.id == part::Block && !it.second.look && std::abs(it.second.y - y) < 0.1f; });
        };
        float const stretch = 120;
        for (float at = 330; at + stretch < level.endX - 240; at += stretch) {
            if (config.stopped()) return out;
            if (run.states[tuner.stepAt(at)].dual || run.states[tuner.stepAt(at + stretch + 60)].dual) continue;  // the other player would need a check too
            struct Idea { float rank; BuildObject made; bool replaces; BuildObject old; };
            std::vector<Idea> ideas;
            auto idea = [&](BuildObject const& made, bool replaces, BuildObject const& old) {
                float const away = tuner.nearest(made.x, made.y);
                if (away < 125 && free(made.x)) ideas.push_back({away + rng.range(0, 45), made, replaces, old});
            };
            for (auto it = all.lower_bound(at); it != all.end() && it->first < at + stretch; ++it) {
                auto const& o = it->second;
                if (o.look || o.hidden || o.group || o.rot != 0 || o.tall != 1) continue;
                if (harder) {
                    if (o.id == part::SmallSpike || o.id == part::MiniSpike) {
                        auto big = o;
                        big.id = part::Spike, big.y += (o.flipY ? -1 : 1) * (middleOf(part::Spike) - middleOf(o.id));
                        idea(big, true, o);
                    } else if (o.id == part::Block) for (bool under : {false, true}) for (int id : {part::Spike, part::SmallSpike}) for (float aside : {0.f, 15.f}) {
                        if (aside && !solidAt(o.x + 30, o.y)) continue;
                        float const high = middleOf(id);
                        BuildObject s {id, o.x + aside, o.y + (under ? -15 - high : 15 + high)};
                        s.flipY = under;
                        if (s.y >= high - 0.1f && !near(s.x, s.y, high * 2, false)) idea(s, false, {});
                    }
                } else if (spike(o.id)) {
                    auto small = o;
                    small.id = part::SmallSpike, small.y -= (o.flipY ? -1 : 1) * (middleOf(o.id) - middleOf(part::SmallSpike));
                    idea(small, true, o);
                }
            }
            if (harder) for (float x = std::ceil(at / 15) * 15; x < at + stretch; x += 15) for (int id : {part::Spike, part::SmallSpike}) {
                if (!near(x, middleOf(id), middleOf(id) * 2, false)) idea({id, x, middleOf(id)}, false, {});
            }
            std::sort(ideas.begin(), ideas.end(), [](Idea const& a, Idea const& b) { return a.rank < b.rank; });
            auto erase = [&](BuildObject const& o) {
                auto [from, to] = all.equal_range(o.x);
                for (auto it = from; it != to; ++it) if (it->second.id == o.id && it->second.y == o.y && it->second.flipY == o.flipY) return all.erase(it), true;
                return false;
            };
            // The ones that matter most for the clicks go first.
            if (ideas.size() > 45) ideas.resize(45);
            std::vector<std::pair<float, size_t>> order;
            for (size_t k = 0; k < ideas.size(); ++k) {
                auto const& i = ideas[k];
                if (harder && near(i.made.x, i.made.y, middleOf(i.made.id) * 2, true)) continue;
                auto here = tuner.around(i.made.x - 450, i.made.x + 600);
                Simulator const old(here);
                if (harder) here.push_back(i.made);
                else std::erase_if(here, [&](BuildObject const& o) { return o.x == i.old.x && o.y == i.old.y && o.id == i.old.id; });
                Simulator const now(here);
                if (harder && !tuner.keeps(old, now, i.made.x, slip)) continue;
                int const gain = harder ? tuner.tighter(old, now, i.made.x) : tuner.tighter(now, old, i.made.x);
                order.push_back({i.rank - gain * 40.f, k});
            }
            std::sort(order.begin(), order.end());
            int left = harder ? 3 : 4;
            for (auto const& [rank, k] : order) {
                if (!left) break;
                auto const& i = ideas[k];
                if (!harder) {
                    if (!erase(i.old)) continue;
                    // The smallest ones go away, and so do those that matter
                    if (i.old.id == part::SmallSpike || rank < i.rank - 30 || rng.chance(0.3f)) ++out.more;
                    else all.emplace(i.made.x, i.made), ++out.changed;
                    --left;
                    continue;
                }
                if (!i.replaces && near(i.made.x, i.made.y, middleOf(i.made.id) * 2, false)) continue;  // another one is there by now
                auto here = tuner.around(i.made.x - 450, i.made.x + 600);
                Simulator const old(here);
                here.push_back(i.made);
                if (!tuner.keeps(old, Simulator(here), i.made.x, slip)) continue;
                if (i.replaces) erase(i.old), ++out.changed;
                else ++out.more;
                all.emplace(i.made.x, i.made);
                --left;
            }
        }
        out.after = tuner.window();
        if (out.more + out.changed == 0) return out;
        out.level.objects.clear();
        for (auto const& [x, o] : all) out.level.objects.push_back(o);
        out.level.buffs += harder ? 1 : -1;
        out.level.window = out.after / 1000;
        out.level.verified = play(out.level, config).done;
        return out;
    }
}
