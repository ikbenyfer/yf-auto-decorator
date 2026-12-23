#include "Pilot.hpp"
#include <algorithm>
#include <cmath>

namespace yfad::macro {
    namespace {
        constexpr float kNormal = 0.6f;
        constexpr int kReach = 6;      // steps a click may move
        constexpr int kAhead = 170;    // steps to look ahead
    }

    void Clicker::start(std::vector<Press> presses, BuildResult const& level, BuildConfig const& config) {
        bool const was = blind;
        *this = {};
        blind = was;
        m_presses = std::move(presses);
        m_lead.assign(m_presses.size(), kNormal);
        m_bias.assign(m_presses.size(), 0.f);
        m_best = m_bias;
        m_sim = std::make_shared<Simulator>(level.objects);
        m_begin.mode = config.startMode, m_begin.speed = config.startSpeed, m_begin.mini = config.startMini;
        m_begin.y = halfOf(m_begin.mode, m_begin.mini);
        m_state = m_begin;
        auto s = m_begin;
        bool down = false;
        for (size_t next = 0; s.x < level.endX && !s.dead && m_way.size() < 400000;) {
            while (next < m_presses.size() && m_presses[next].x <= s.x + 0.01) down = m_presses[next++].down;
            m_way.push_back({static_cast<float>(s.x), static_cast<float>(s.y)});
            m_sim->step(s, down);
        }
    }

    float Clicker::dice() {
        m_dice = m_dice * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<float>((m_dice >> 40) / double(1 << 24)) * 2 - 1;
    }

    double Clicker::heightAt(double x) const {
        auto it = std::lower_bound(m_way.begin(), m_way.end(), static_cast<float>(x), [](auto const& w, float at) { return w.first < at; });
        if (it == m_way.end()) return m_way.empty() ? 0 : m_way.back().second;
        if (it == m_way.begin()) return it->second;
        auto const& a = *(it - 1);
        double const part = it->first > a.first ? (x - a.first) / (it->first - a.first) : 0;
        return a.second + (it->second - a.second) * part;
    }

    Clicker::End Clicker::ahead(std::vector<float> const& lead) const {
        auto s = m_state;
        size_t at = m_at;
        bool down = m_down;
        double step = m_step, off = 0;
        int counted = 0;
        double const end = m_way.empty() ? 0 : m_way.back().first;
        for (int i = 0; i < kAhead; ++i) {
            if (s.x >= end) break;
            while (at < m_presses.size() && m_presses[at].x <= s.x + lead[at] * step) down = m_presses[at++].down;
            double const x = s.x;
            m_sim->step(s, down);
            if (s.dead) return {i, true, 0};
            step = std::clamp(s.x - x, 1.0, 2.5);
            if (i >= kAhead / 2) off += std::min(60.0, std::abs(s.y - this->heightAt(s.x))), ++counted;
        }
        return {kAhead, false, counted ? static_cast<float>(off / counted) : 0.f};
    }

    void Clicker::plan() {
        auto lead = m_lead;
        // The moments that are still possible: from now on, and up to a few steps too late
        std::vector<float> moments;
        float const now = static_cast<float>((m_presses[m_at].x - m_state.x) / m_step);  // with this lead it is exactly now
        for (float l = kNormal + kReach; l >= kNormal - kReach - 0.01f; l -= 1) if (l < now + 1) moments.push_back(l);
        if (moments.empty()) return;
        std::vector<End> ends;
        for (float l : moments) lead[m_at] = l, ends.push_back(this->ahead(lead));
        int best = -1;
        float lowest = 1e9f;
        for (int i = 0; i < static_cast<int>(moments.size()); ++i) {
            if (ends[i].dead) continue;
            int room = kReach;
            for (int k = 0; k < static_cast<int>(moments.size()); ++k) if (ends[k].dead) room = std::min(room, std::abs(k - i));
            float const cost = ends[i].off + 14.f / static_cast<float>(room) + 0.3f * std::abs(moments[i] - kNormal) + (m_bias[m_at] != 0 ? 4 * std::abs(moments[i] - kNormal - m_bias[m_at]) : 0.f);
            if (cost < lowest) lowest = cost, best = i;
        }
        if (best >= 0) { m_lead[m_at] = moments[best]; return; }
        // One other moment is not enough: the clicks after it move too. The way that goes on longest wins.
        auto most = m_lead;
        int longest = -1;
        for (int i = 0; i < static_cast<int>(moments.size()); ++i) if (ends[i].steps > longest) longest = ends[i].steps, most[m_at] = moments[i];
        for (int t = 0; t < 60; ++t) {
            lead = t % 2 ? most : m_lead;
            size_t const last = std::min(m_presses.size(), m_at + 1 + t % 4);
            for (size_t k = m_at; k < last; ++k) lead[k] = std::clamp(lead[k] + this->dice() * (t % 2 ? 2.5f : static_cast<float>(kReach)), kNormal - kReach, kNormal + kReach);
            auto const e = this->ahead(lead);
            if (!e.dead) { m_lead = lead; return; }
            if (e.steps > longest) longest = e.steps, most = lead;
        }
        m_lead = most;
    }

    bool Clicker::want(Seen const& now) {
        double const step = std::clamp(now.x - m_last, 1.0, 2.5);
        m_last = now.x;
        m_step = step;
        // What the simulator knows about the player, with the place the game has it at
        m_state.x = now.x, m_state.y = now.y, m_state.v = now.v, m_state.ground = now.ground, m_state.flipped = now.flipped, m_state.dead = false;
        bool const look = !blind && m_tries % 4 != 3 && !m_state.dual && m_at < m_presses.size();
        if (m_wait > 0) --m_wait;
        if (look && m_wait == 0 && m_presses[m_at].x <= now.x + (kReach + 1.6) * step) this->plan(), m_wait = 3;
        while (m_at < m_presses.size() && m_presses[m_at].x <= now.x + m_lead[m_at] * step) m_down = m_presses[m_at++].down, m_wait = 0;
        if (m_sim) m_sim->step(m_state, m_down);
        return m_down;
    }

    void Clicker::again() {
        m_at = 0, m_last = 0, m_down = false, m_wait = 0, m_state = m_begin;
        for (size_t i = 0; i < m_lead.size(); ++i) m_lead[i] = kNormal + m_bias[i];
    }
    void Clicker::again(double diedAt) {
        if (diedAt > m_far + 3) m_far = diedAt, m_best = m_bias, m_tries = 0;
        else ++m_tries;
        m_bias = m_best;
        // First only the last few clicks and a little, then more
        int left = 2 + m_tries / 3;
        for (size_t i = m_presses.size(); i-- > 0 && left;) {
            if (m_presses[i].x > diedAt + 3) continue;
            m_bias[i] = std::clamp(m_best[i] + this->dice() * (1.2f + 0.25f * m_tries), -3.6f, 3.4f);
            --left;
        }
        this->again();
    }
}
