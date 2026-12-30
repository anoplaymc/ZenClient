// ZenClient - the timer of a run: records and splits (see timer.hpp).
#include "timer.hpp"
#include "nav.hpp"
#include "state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace tmr {
Shared g_timer;
static const float kLongest = 86400.f;
static bool Good(float t) { return std::isfinite(t) && t >= 0 && t < kLongest; }

const Split* Run::At(int step) const { for (auto& x : s) if (x.step == step) return &x; return nullptr; }

std::string Clock(float t, int digits) {
    if (!(t > 0)) t = 0;
    const long long ms = (long long)std::floor(std::min(t, 359999.f) * 1000.0 + 0.01), sec = ms / 1000;
    char b[48]; int n = sec >= 3600 ? snprintf(b, sizeof b, "%lld:%02lld:%02lld", sec / 3600, sec / 60 % 60, sec % 60) : snprintf(b, sizeof b, "%02lld:%02lld", sec / 60, sec % 60);
    const int part = (int)(ms % 1000);
    if (digits == 1) snprintf(b + n, sizeof b - n, ".%d", part / 100); else if (digits == 2) snprintf(b + n, sizeof b - n, ".%02d", part / 10); else if (digits >= 3) snprintf(b + n, sizeof b - n, ".%03d", part);
    return b;
}
std::string Gap(float d, int digits) {
    if (!std::isfinite(d)) d = 0;
    const float a = std::min(std::fabs(d), 359999.f); char b[48];
    if (a >= 60) return std::string(d < 0 ? "–" : "+") + Clock(a, digits);
    snprintf(b, sizeof b, "%.*f", std::clamp(digits, 1, 3), a);
    return std::string(d < 0 ? "–" : "+") + b;
}

std::string BookPath() { return world::Dir() + "timer.txt"; }

// "zentimer 1", then "r exit difficulty time when" and its "s flag time". Steps are kept by the game's flag: the order of the list may change.
bool Book::Parse(const std::string& text) {
    best.clear();
    size_t at = 0; std::string line;
    auto next = [&] { if (at >= text.size()) return false; const size_t e = std::min(text.find('\n', at), text.size()); line = text.substr(at, e - at); at = e + 1; return true; };
    if (!next() || line.rfind("zentimer ", 0) != 0) return false;
    bool open = false; Run r;
    auto close = [&] { if (open) Add(r); open = false; };
    while (next()) {
        char flag[64]; float t; int e, d; long long w;
        if (line.rfind("r ", 0) == 0) {
            close();
            if (sscanf(line.c_str(), "r %d %d %f %lld", &e, &d, &t, &w) == 4 && e >= 0 && e < nav::EX_Stash && d >= 0 && d < 100 && Good(t) && t > 0) { r = Run(); r.exit = e; r.diff = d; r.time = t; r.when = w; open = true; }
        } else if (open && sscanf(line.c_str(), "s %63s %f", flag, &t) == 2 && Good(t))
            for (int i = 0; i < nav::kStepCount; ++i) if (!strcmp(nav::kSteps[i].flag, flag) && !r.At(i)) { r.s.push_back({i, t}); break; }
    }
    close();
    return true;
}
std::string Book::Text() const {
    std::string o = "zentimer 1\n"; char b[128];
    for (auto& r : best) {
        snprintf(b, sizeof b, "r %d %d %.3f %lld\n", r.exit, r.diff, r.time, r.when); o += b;
        for (auto& x : r.s) if (x.step >= 0 && x.step < nav::kStepCount) { snprintf(b, sizeof b, "s %s %.3f\n", nav::kSteps[x.step].flag, x.t); o += b; }
    }
    return o;
}
const Run* Book::Find(int exit, int diff) const { for (auto& r : best) if (r.exit == exit && r.diff == diff) return &r; return nullptr; }
const Run* Book::Fastest(int diff) const { const Run* f = nullptr; for (auto& r : best) if (r.diff == diff && (!f || r.time < f->time)) f = &r; return f; }
bool Book::Add(const Run& r) {
    for (auto& b : best) if (b.exit == r.exit && b.diff == r.diff) { if (r.time >= b.time) return false; b = r; return true; }
    best.push_back(r);
    std::stable_sort(best.begin(), best.end(), [](const Run& a, const Run& b) { return a.exit != b.exit ? a.exit < b.exit : a.diff < b.diff; });
    return true;
}
bool Book::Remove(int exit, int diff) { return std::erase_if(best, [&](const Run& r) { return r.exit == exit && r.diff == diff; }) > 0; }

int Watch::Step(float t, bool stopped) {
    if (!Good(t)) return EV_None;
    int e = EV_None;
    if (!on || t < time - 0.01f || (done && !stopped)) {
        Clear(); on = true; e = EV_New;
        dirty = t > 3;                                          // the beginning was not seen
        done = stopped;                                         // over before it was seen: nothing to count
    }
    time = t;
    if (stopped && !done) { done = true; return t > 1 ? EV_Done : e; }
    return e;
}
void Watch::Passed(int step) {
    if (!on || done) return;
    for (auto& x : s) if (x.step == step) return;
    s.push_back({step, time});
}
} // namespace tmr
