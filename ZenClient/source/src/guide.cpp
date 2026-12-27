// ZenClient - see guide.hpp.
#include "guide.hpp"
#include "items.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace guide {

Shared g_guide;

static std::string Letters(const char* s) {
    std::string o;
    for (; *s; ++s) if (isalpha((unsigned char)*s)) o += (char)tolower((unsigned char)*s);
    return o;
}
int ItemOfKey(const std::string& key) {
    for (int i = 0; i < kGameItemCount; ++i) if (key == kGameItems[i].key) return i;
    return -1;
}
int ItemOfObject(const std::string& label) {
    std::string n = Letters(label.c_str());
    for (const char* pre : {"main", "extra"}) if (n.rfind(pre, 0) == 0 && n.size() > strlen(pre) + 2) { n.erase(0, strlen(pre)); break; }
    // names of the level that differ from the names of the hands (the typing error is the game's own)
    static const struct { const char* object; const char* key; } other[] = {
        {"birdseedbox", "BirdSeed"}, {"gasoline", "Gas"}, {"spidermeat", "Meat"}, {"electriccoilkey", "CabinetKey"}, {"robodatacontrainer", "RoboData"},
        {"robodatacontainer", "RoboData"}, {"doublebarrelshotgun", "H_DSH"}, {"freezetrap", "H_FT"}, {"poisontrap", "H_PTRAP"}};
    for (auto& o : other) if (n == o.object) return ItemOfKey(o.key);
    for (int i = 0; i < kGameItemCount; ++i) if (n == Letters(kGameItems[i].key)) return i;
    for (int i = 0; i < kGameItemCount; ++i) if (n == Letters(kGameItems[i].en)) return i;
    return -1;
}

std::string StepName(const Step& s) {
    if (s.kind == SK_Item) { int i = ItemOfKey(s.item); return i < 0 ? s.item : kGameItems[i].name; }
    return !s.text.empty() ? s.text : s.kind == SK_Place ? "Место" : "Заметка";
}
std::string Clean(std::string s, size_t most) {
    std::string o;
    for (char c : s) o += (unsigned char)c < 32 || c == 127 ? ' ' : c;
    if (o.size() > most) { o.resize(most); }
    // a letter cut in the middle
    size_t k = o.size(), back = 0;
    while (k > 0 && back < 3 && ((unsigned char)o[k - 1] & 0xC0) == 0x80) { --k; ++back; }
    if (k > 0 && (unsigned char)o[k - 1] >= 0xC0) {
        unsigned char c = (unsigned char)o[k - 1];
        size_t need = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
        if (back < need) o.resize(k - 1);
    }
    size_t a = o.find_first_not_of(' '), b = o.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : o.substr(a, b - a + 1);
}

// route <name> / item <key> <text> / place <x> <y> <z> <text> / note <text>
std::string RouteText(const Route& r) {
    std::string o = "route " + r.name + "\n";
    for (auto& s : r.steps) {
        if (s.kind == SK_Item) o += "item " + s.item + (s.text.empty() ? "" : " " + s.text) + "\n";
        else if (s.kind == SK_Place) { char b[96]; snprintf(b, sizeof b, "place %.2f %.2f %.2f ", s.p.x, s.p.y, s.p.z); o += b + s.text + "\n"; }
        else o += "note " + s.text + "\n";
    }
    return o;
}
std::vector<Route> RoutesParse(const std::string& text) {
    std::vector<Route> v;
    for (size_t at = 0; at < text.size();) {
        size_t e = text.find('\n', at);
        std::string line = Clean(text.substr(at, e == std::string::npos ? e : e - at), 400);
        at = e == std::string::npos ? text.size() : e + 1;
        size_t sp = line.find(' ');
        std::string word = line.substr(0, sp), rest = sp == std::string::npos ? "" : line.substr(sp + 1);
        if (word == "route") {
            if ((int)v.size() >= kMaxRoutes) break;
            Route r; r.name = Clean(rest, 60);
            if (r.name.empty()) r.name = "Маршрут";
            v.push_back(r);
            continue;
        }
        if (v.empty() || (int)v.back().steps.size() >= kMaxSteps) continue;
        Step s;
        if (word == "item") {
            size_t q = rest.find(' ');
            s.kind = SK_Item; s.item = rest.substr(0, q);
            if (ItemOfKey(s.item) < 0) continue;
            if (q != std::string::npos) s.text = rest.substr(q + 1);
        } else if (word == "place") {
            s.kind = SK_Place;
            const char* p = rest.c_str(); bool ok = true;
            for (float* f : {&s.p.x, &s.p.y, &s.p.z}) { char* n; *f = strtof(p, &n); ok = ok && n != p && std::fabs(*f) < 10000.f; p = n; }
            if (!ok) continue;
            s.text = p;
        } else if (word == "note") s.text = rest;
        else continue;
        s.text = Clean(s.text, 160);
        if (s.kind == SK_Note && s.text.empty()) continue;
        v.back().steps.push_back(s);
    }
    return v;
}
bool RoutesSave(const std::string& path, const std::vector<Route>& r) {
    CreateDirectoryW(WidePath(g_baseDir + "configs").c_str(), nullptr);        // a route can be made before the first run
    CreateDirectoryW(WidePath(world::Dir()).c_str(), nullptr);
    std::string all;
    for (auto& x : r) all += RouteText(x);
    return WriteFileUtf8(path, all);
}

static const struct { const char* name; std::vector<const char*> items; } kTemplates[] = {
    {"Главная дверь", {"Pliers", "Hammer", "Code", "PDKey", "MasterKey"}},
    {"Машина", {"Engine", "SparkPlug", "CarBattery", "Wrench", "Gas", "CarKey"}},
    {"Дробовик", {"Shotgun_Barrel", "Shotgun_Trigger", "Shotgun_Buttstock"}},
};
int TemplateCount() { return (int)std::size(kTemplates); }
Route Template(int i) {
    Route r;
    if (i < 0 || i >= TemplateCount()) return r;
    r.name = kTemplates[i].name;
    for (auto k : kTemplates[i].items) { Step s; s.kind = SK_Item; s.item = k; r.steps.push_back(s); }
    return r;
}

static float Way(P3 a, P3 b) { return std::hypot(a.x - b.x, a.z - b.z) + 4.f * std::fabs(a.y - b.y); }
std::vector<int> ShortWay(P3 from, const std::vector<P3>& at) {
    std::vector<int> left, o;
    for (int i = 0; i < (int)at.size(); ++i) left.push_back(i);
    for (P3 p = from; !left.empty();) {                       // always the nearest one
        auto b = std::min_element(left.begin(), left.end(), [&](int x, int y) { return Way(p, at[x]) < Way(p, at[y]); });
        o.push_back(*b); p = at[*b]; left.erase(b);
    }
    // then pieces of the way are turned round while it gets shorter
    const int n = (int)o.size();
    auto pt = [&](int k) { return k < 0 ? from : at[o[k]]; };
    for (int pass = 0, better = 1; better && pass < 30; ++pass) {
        better = 0;
        for (int a = 0; a < n - 1; ++a) for (int b = a + 1; b < n; ++b) {
            float now = Way(pt(a - 1), pt(a)) + (b + 1 < n ? Way(pt(b), pt(b + 1)) : 0.f), then = Way(pt(a - 1), pt(b)) + (b + 1 < n ? Way(pt(a), pt(b + 1)) : 0.f);
            if (then < now - 0.01f) { std::reverse(o.begin() + a, o.begin() + b + 1); better = 1; }
        }
    }
    return o;
}

void Walk::Reset() { cur = 0; taken.assign(kGameItemCount, 0); last = -1; used = false; armed = true; }
void Walk::Set(const Route& r, bool keep) {
    int at = keep ? cur : 0;
    route = r;
    if (!keep || taken.empty()) Reset();
    cur = std::clamp(at, 0, (int)route.steps.size());
}
void Walk::Jump(int i) { cur = std::clamp(i, 0, (int)route.steps.size()); armed = false; used = true; if (const auto* s = Now()) if (s->kind == SK_Item) { int k = ItemOfKey(s->item); if (k >= 0 && !taken.empty()) taken[k] = 0; } }
int Walk::Step(int held, P3 me, bool control, const Rules& u) {
    if (taken.empty()) Reset();
    if (held < 0 || held >= kGameItemCount) held = -1;
    if (held != last) { last = held; used = false; if (held >= 0 && u.early) taken[held] = 1; }
    int done = 0;
    while (u.automatic) {
        const auto* s = Now();
        if (!s) break;
        if (s->kind == SK_Item) {
            int k = ItemOfKey(s->item);
            if (k < 0 || !(taken[k] || (held == k && !used))) break;
            taken[k] = 0;
            if (held == k) used = true;
        } else if (s->kind == SK_Place) {
            if (!control) break;
            float d = world::Dist(me, s->p);
            if (d > u.reach + 0.5f) armed = true;
            if (!armed || d > u.reach) break;
        } else break;
        ++cur; ++done; armed = true;
    }
    return done;
}

} // namespace guide
