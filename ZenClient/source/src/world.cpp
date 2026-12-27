// ZenClient - see world.hpp.
#include "world.hpp"
#include "state.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace world {

Shared g_world;
std::string Dir() { return g_baseDir + "configs\\world\\"; }
float Dist(P3 a, P3 b) { float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return std::sqrt(x * x + y * y + z * z); }
static bool Sane(P3 p) { return std::fabs(p.x) < 5000 && std::fabs(p.y) < 5000 && std::fabs(p.z) < 5000; }      // false for NaN as well

static bool WriteAll(const std::string& path, const std::string& text) {
    CreateDirectoryW(WidePath(g_baseDir + "configs").c_str(), nullptr);
    CreateDirectoryW(WidePath(Dir()).c_str(), nullptr);
    return WriteFileUtf8(path, text);
}
static std::vector<std::string> Lines(const std::string& t) {
    std::vector<std::string> v;
    for (size_t a = 0; a < t.size();) { size_t b = t.find('\n', a); if (b == std::string::npos) b = t.size(); std::string l = t.substr(a, b - a); if (!l.empty() && l.back() == '\r') l.pop_back(); v.push_back(l); a = b + 1; }
    return v;
}

// ======================================================================== map
static uint64_t KeyOf(int x, int y, int z) { return (uint64_t)(uint32_t)(x + 100000) << 40 | (uint64_t)(uint32_t)(y + 10000) << 20 | (uint32_t)(z + 100000); }
static int Q(float v, float step) { return (int)std::floor(v / step); }

bool Map::Add(P3 p, bool mine) {
    if (!Sane(p) || cells.size() >= 60000) return false;
    Cell& c = cells[KeyOf(Q(p.x, kCell), Q(p.y, kStorey), Q(p.z, kCell))];
    bool fresh = !c.visits || (mine && !c.mine);
    if (fresh) c.p = p;
    c.mine |= mine;
    if (c.visits < 60000) ++c.visits;
    return fresh;
}
bool Map::Nearest(P3 to, float reach, P3& out) const {
    float best = reach;
    bool ok = false;
    for (auto& [k, c] : cells) {
        if (!c.mine || std::fabs(c.p.y - to.y) > 2.2f) continue;           // the same storey; things lie on tables and shelves
        float d = std::hypot(c.p.x - to.x, c.p.z - to.z) + std::fabs(c.p.y - to.y) * 0.1f;
        if (d <= best) { best = d; out = c.p; ok = true; }
    }
    return ok;
}
bool Map::Save(const std::string& path) const {
    std::string t = "zenmap 1\n";
    char b[160];
    for (auto& [k, c] : cells) { snprintf(b, sizeof b, "c %.2f %.2f %.2f %d %d\n", c.p.x, c.p.y, c.p.z, c.visits, c.mine); t += b; }
    for (auto& m : marks) { snprintf(b, sizeof b, "m %.2f %.2f %.2f ", m.p.x, m.p.y, m.p.z); t += b + m.name + "\n"; }
    return WriteAll(path, t);
}
bool Map::Load(const std::string& path) {
    cells.clear(); marks.clear();
    std::string t;
    if (!ReadFileU8(path, t)) return false;
    auto l = Lines(t);
    if (l.empty() || l[0] != "zenmap 1") return false;
    for (auto& s : l) {
        P3 p; int v = 0, mine = 0, n = 0;
        if (sscanf(s.c_str(), "c %f %f %f %d %d", &p.x, &p.y, &p.z, &v, &mine) == 5) {
            if (Sane(p) && v > 0 && cells.size() < 60000) cells[KeyOf(Q(p.x, kCell), Q(p.y, kStorey), Q(p.z, kCell))] = {p, std::min(v, 60000), mine == 1};
        } else if (sscanf(s.c_str(), "m %f %f %f %n", &p.x, &p.y, &p.z, &n) == 3 && n > 0 && Sane(p) && marks.size() < 30) marks.push_back({s.substr(n), p});
    }
    return true;
}
std::vector<float> Floors(const std::vector<Cell>& cells) {
    // storeys are the heights where many squares lie; stairs are thin between them
    std::unordered_map<int, int> h;
    for (auto& c : cells) ++h[Q(c.p.y, 0.5f)];
    std::vector<std::pair<int, int>> v(h.begin(), h.end());
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
    std::vector<float> out;
    for (auto& [b, n] : v) {
        float y = b * 0.5f + 0.25f;
        if (!out.empty() && n < std::max(12, v[0].second / 25)) break;
        if (std::none_of(out.begin(), out.end(), [&](float o) { return std::fabs(o - y) < 1.9f; })) out.push_back(y);
        if (out.size() == 8) break;
    }
    std::sort(out.begin(), out.end());
    return out;
}
int FloorOf(const std::vector<float>& f, float y) {
    int best = 0;
    for (size_t i = 1; i < f.size(); ++i) if (std::fabs(f[i] - y) < std::fabs(f[best] - y)) best = (int)i;
    return best;
}

// ======================================================================== rewind
void History::Push(float dt, P3 p, float danger, std::vector<Foe> foes) {
    if (!(dt > 0) || !Sane(p)) return;
    now += dt;
    if (!s.empty() && now - s.back().t < kStep) return;
    s.push_back({p, now, danger, std::move(foes)});
    while (s.size() > 1 && now - s.front().t > kKeep) s.pop_front();
}
bool History::Back(float seconds, Sample& out) {
    if (s.empty()) return false;
    now -= seconds;
    while (s.size() > 1 && s.back().t > now) s.pop_back();
    out = s.back();
    if (s.size() == 1) { now = s.back().t; return false; }
    return true;
}

// ======================================================================== rules
void CondRange(int c, float& lo, float& hi, float& def) {
    static const float r[WC_Count][3] = {{1, 40, 5}, {3, 60, 20}, {1, 10, 3}, {1, 60, 10}, {1, 60, 5}, {1, 6, 3}};
    c = std::clamp(c, 0, WC_Count - 1);
    lo = r[c][0]; hi = r[c][1]; def = r[c][2];
}
std::string RulesText(const std::vector<Rule>& v) {
    std::string t;
    char b[96];
    for (auto& r : v) { snprintf(b, sizeof b, "%d,%d,%d,%.2f,%d;", r.on, r.cond, r.who, r.val, r.act); t += b; }
    return t;
}
std::vector<Rule> RulesParse(const std::string& s) {
    std::vector<Rule> v;
    for (size_t a = 0; a < s.size() && (int)v.size() < kMaxRules;) {
        size_t e = s.find(';', a);
        if (e == std::string::npos) e = s.size();
        int on, cond, who, act; float val;
        if (sscanf(s.substr(a, e - a).c_str(), "%d,%d,%d,%f,%d", &on, &cond, &who, &val, &act) == 5 && cond >= 0 && cond < WC_Count && act >= 0 && act < WD_Count) {
            float lo, hi, def;
            CondRange(cond, lo, hi, def);
            v.push_back({on != 0, cond, std::clamp(who, 0, 30), val >= lo && val <= hi ? val : val > hi ? hi : val < lo ? lo : def, act});
        }
        a = e + 1;
    }
    return v;
}
unsigned Brain::Active() const { unsigned m = 0; for (size_t i = 0; i < st.size(); ++i) if (st[i].on) m |= 1u << i; return m; }
unsigned Brain::Step(float dt, const Senses& s, std::vector<int>& fired) {
    unsigned hold = 0;
    fired.clear();
    for (size_t i = 0; i < rules.size(); ++i) {
        const Rule& r = rules[i];
        St& q = st[i];
        q.cool = std::max(0.f, q.cool - dt);
        q.hold = std::max(0.f, q.hold - dt);
        if (!r.on) { q = {}; continue; }
        float d = -1;
        for (size_t t = 0; t < s.dist.size(); ++t) if (s.dist[t] >= 0 && (!r.who || (int)t == r.who - 1) && (d < 0 || s.dist[t] < d)) d = s.dist[t];
        if (dt > 0) {      // speed of approach, smoothed; a teleport is not an approach
            float v = d >= 0 && q.last >= 0 ? (q.last - d) / dt : 0;
            if (std::fabs(v) > 25) v = 0;
            q.rush += (v - q.rush) * std::min(1.f, dt * 4);
            q.last = d;
        }
        bool now = false;
        switch (r.cond) {
        case WC_Near: now = d >= 0 && d <= r.val + (q.on ? 1.5f : 0.f); break;             // leaves a little later than it comes
        case WC_Far: now = d < 0 || d >= r.val - (q.on ? 1.5f : 0.f); break;
        case WC_Rush: now = d >= 0 && d < 20 && q.rush >= r.val * (q.on ? 0.6f : 1.f); break;
        case WC_Still: now = s.still >= r.val; break;
        case WC_Time: now = s.time >= r.val * 60; break;
        case WC_Day: now = s.day >= (int)std::lround(r.val); break;
        }
        if (now && !q.on) {
            if (r.act >= WD_HoldCount) { if (q.cool > 0) { continue; } fired.push_back((int)i); q.cool = 5; }
            q.on = true; q.hold = 1.f;
        } else if (!now && q.on && q.hold <= 0) q.on = false;                              // at least a second, no flicker
        if (q.on && r.act < WD_HoldCount) hold |= 1u << r.act;
    }
    return hold;
}

// ======================================================================== runs
void Log::Begin(long long now) {
    cur = Run(); cur.start = now;
    curve.clear(); step = 1; wait = 0; has = close = false; on = true;
}
void Log::Step(float dt, P3 p, float danger, int day) {
    if (!on || !(dt > 0)) return;
    cur.time += dt;
    if (has) { float d = std::hypot(p.x - at.x, p.z - at.z); if (d < 3.f) cur.dist += d; }
    at = p; has = true;
    if (day > cur.day) cur.day = day;
    if (danger >= 0) {
        if (cur.nearest < 0 || danger < cur.nearest) cur.nearest = danger;
        if (!close && danger < 4) { close = true; ++cur.meets; }
        else if (close && danger > 8) close = false;
    }
    if ((wait -= dt) <= 0) {
        wait = step;
        curve.push_back(danger);
        if (curve.size() >= 960) {                 // half as detailed, twice as long
            for (size_t i = 0; i < curve.size() / 2; ++i) { float a = curve[i * 2], b = curve[i * 2 + 1]; curve[i] = a < 0 ? b : b < 0 ? a : std::min(a, b); }
            curve.resize(curve.size() / 2); step *= 2;
        }
    }
}
std::vector<float> Log::Curve(int n) const {
    if ((int)curve.size() <= n) return curve;
    std::vector<float> v(n, -1.f);
    for (size_t i = 0; i < curve.size(); ++i) { float& o = v[i * n / curve.size()]; if (curve[i] >= 0 && (o < 0 || curve[i] < o)) o = curve[i]; }
    return v;
}
bool Log::End() {
    if (!on) return false;
    on = false;
    if (cur.time < 20) return false;
    std::vector<float> v = Curve(kGraph);
    for (int i = 0; i < kGraph; ++i) { float d = v.empty() ? -1.f : v[(size_t)i * v.size() / kGraph]; cur.graph[i] = d < 0 ? -1 : (int)std::min(999.f, d * 10); }
    runs.insert(runs.begin(), cur);
    if (runs.size() > 200) runs.resize(200);
    return true;
}
bool Log::Save(const std::string& path) const {
    std::string t = "zenruns 1\n";
    char b[256];
    for (auto& r : runs) {
        snprintf(b, sizeof b, "%lld %.1f %.1f %.2f %d %d %d %d %d", r.start, r.time, r.dist, r.nearest, r.meets, r.caught, r.day, r.rewinds, r.jumps);
        t += b;
        for (int g : r.graph) t += " " + std::to_string(g);
        t += "\n";
    }
    return WriteAll(path, t);
}
void Log::Load(const std::string& path) {
    runs.clear();
    std::string t;
    if (!ReadFileU8(path, t)) return;
    auto l = Lines(t);
    if (l.empty() || l[0] != "zenruns 1") return;
    for (size_t i = 1; i < l.size() && runs.size() < 200; ++i) {
        Run r; int n = 0;
        if (sscanf(l[i].c_str(), "%lld %f %f %f %d %d %d %d %d%n", &r.start, &r.time, &r.dist, &r.nearest, &r.meets, &r.caught, &r.day, &r.rewinds, &r.jumps, &n) != 9) continue;
        if (!(r.time >= 0 && r.time < 1e7f && r.dist >= 0 && r.dist < 1e7f)) continue;
        const char* p = l[i].c_str() + n;
        for (int& g : r.graph) { char* e; long v = strtol(p, &e, 10); g = e == p ? -1 : (int)std::clamp(v, -1L, 999L); p = e; }
        runs.push_back(r);
    }
}

} // namespace world
