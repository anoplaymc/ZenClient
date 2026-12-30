// ZenClient - see nav.hpp.
#include "nav.hpp"
#include "items.hpp"
#include "state.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace nav {

Shared g_nav;
static bool Sane(P3 p) { return std::fabs(p.x) < 5000 && std::fabs(p.y) < 5000 && std::fabs(p.z) < 5000; }      // false for NaN as well
static float Flat(P3 a, P3 b) { return std::hypot(a.x - b.x, a.z - b.z); }
static P3 Mix(P3 a, P3 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }

// ======================================================================== the floor
static const int kDirs[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};      // the opposite of k is k + 4
int Square(float v) { return (int)std::floor(v / kStep); }
static float Middle(int i) { return (i + 0.5f) * kStep; }
static uint64_t Key(int x, int z) { return (uint64_t)(uint32_t)x << 32 | (uint32_t)z; }

void Grid::Clear() { n.clear(); extra.clear(); at.clear(); ++rev; }
int Grid::Find(int ix, int iz, float y) const {
    auto it = at.find(Key(ix, iz));
    if (it == at.end()) return -1;
    int best = -1; float d = kLayer;
    for (int i : it->second) if (float e = std::fabs(n[i].p.y - y); e < d) { d = e; best = i; }
    return best;
}
int Grid::Add(P3 p, bool& fresh) {
    fresh = false;
    if (!Sane(p)) return -1;
    int ix = Square(p.x), iz = Square(p.z), i = Find(ix, iz, p.y);
    if (i >= 0) return i;
    if ((int)n.size() >= kMaxNodes) return -1;
    fresh = true; ++rev;
    n.push_back({}); n.back().p = p;
    at[Key(ix, iz)].push_back((int)n.size() - 1);
    return (int)n.size() - 1;
}
int Grid::Near(P3 p, float reach) const {
    if (!Sane(p)) return -1;
    int best = -1, ix = Square(p.x), iz = Square(p.z), r = (int)std::ceil(reach / kStep);
    float d = reach;
    for (int x = -r; x <= r; ++x) for (int z = -r; z <= r; ++z) {
        auto it = at.find(Key(ix + x, iz + z));
        if (it == at.end()) continue;
        for (int i : it->second) {
            float up = p.y - n[i].p.y;                          // things lie above the floor, never under it
            if (up < -1.2f || up > 4.f) continue;
            float e = Flat(n[i].p, p) + (up < 0 ? -up * 2 : up * 0.35f);
            if (e < d) { d = e; best = i; }
        }
    }
    return best;
}
void Grid::Link(int a, int b) {
    if (a < 0 || b < 0 || a == b) return;
    int dx = Square(n[b].p.x) - Square(n[a].p.x), dz = Square(n[b].p.z) - Square(n[a].p.z);
    for (int k = 0; k < 8; ++k) if (kDirs[k][0] == dx && kDirs[k][1] == dz) {
        if (n[a].link[k] != b) ++rev;
        n[a].link[k] = b; n[b].link[k ^ 4] = a;
        return;
    }
    auto add = [&](int x, int y) { auto& v = extra[x]; if (std::find(v.begin(), v.end(), y) == v.end()) { v.push_back(y); ++rev; } n[x].more = true; };
    add(a, b); add(b, a);
}
void Grid::Walked(P3 a, P3 b) {
    if (!Sane(a) || !Sane(b)) return;
    float d = world::Dist(a, b);
    int k = std::max(1, (int)std::ceil(d / (kStep * 0.7f)));
    bool f; int was = Add(a, f);
    for (int i = 1; i <= k; ++i) { int now = Add(Mix(a, b, (float)i / k), f); Link(was, now); was = now; }
}
bool Grid::Clear(P3 a, P3 b) const {
    float d = Flat(a, b);
    int k = std::max(1, (int)std::ceil(d / (kStep * 0.35f))), was = Find(Square(a.x), Square(a.z), a.y);
    if (was < 0) return false;
    const float sx = d > 0.01f ? (b.z - a.z) / d * 0.2f : 0, sz = d > 0.01f ? (a.x - b.x) / d * 0.2f : 0;       // a strip of 40 cm: the corners are not cut
    for (int i = 1; i <= k; ++i) {
        P3 p = Mix(a, b, (float)i / k);
        if (Find(Square(p.x + sx), Square(p.z + sz), p.y) < 0 || Find(Square(p.x - sx), Square(p.z - sz), p.y) < 0) return false;
        int now = Find(Square(p.x), Square(p.z), p.y);
        if (now < 0) return false;
        if (now == was) continue;
        bool ok = false;
        for (int l : n[was].link) ok |= l == now;
        if (!ok) return false;
        was = now;
    }
    return true;
}

bool Flood::Seed(Grid& g, const Probe& ask, P3 p) {
    P3 h;
    if (!Sane(p) || !ask(p, 3.f, h) || !Sane(h)) return false;
    bool fresh; int i = g.Add(h, fresh);
    if (fresh) open.push_back(i);
    return i >= 0;
}
bool Flood::Step(Grid& g, const Probe& ask) {
    if (open.empty()) return false;
    const int i = open.front(); open.pop_front();
    const P3 p = g.n[i].p;
    const int ix = Square(p.x), iz = Square(p.z);
    for (int k = 0; k < 8; ++k) {
        if (g.n[i].link[k] >= 0) continue;
        const int jx = ix + kDirs[k][0], jz = iz + kDirs[k][1];
        P3 c{Middle(jx), p.y, Middle(jz)}, h;
        int j = -1; bool fresh = false;
        if (!ask(c, 1.1f, h)) continue;
        if (Flat(h, c) > 0.1f) { c.y = h.y; if (!ask(c, 0.6f, h)) continue; }            // stairs: once more from the right height
        if (Flat(h, c) > kStep * 0.45f || std::fabs(h.y - p.y) > 1.3f || Square(h.x) != jx || Square(h.z) != jz) continue;
        // no wall between: there is floor all along the step
        bool open1 = true;
        for (float at : {0.5f, 0.25f, 0.75f}) { P3 m = Mix(p, h, at), q; if (!ask(m, 0.6f, q) || Flat(q, m) > 0.1f) { open1 = false; break; } }
        if (!open1) continue;
        j = g.Add(h, fresh);
        if (j < 0) continue;
        if (fresh) open.push_back(j);
        g.Link(i, j);
    }
    return !open.empty();
}

// ======================================================================== the way
void Field::Begin(const Grid& g, const std::vector<P3>& to, const std::vector<Danger>& foes, int stopAt) {
    const size_t k = g.n.size();
    cost.assign(k, 1e9f); next.assign(k, -1); shut.assign(k, 0); risk.assign(k, 0.f);
    heap.clear(); goals = to; goalNode.clear(); stop = stopAt; done = false;
    for (auto& d : foes) for (size_t i = 0; i < k; ++i) {
        const P3& p = g.n[i].p;
        if (std::fabs(p.y - d.p.y) > 3.f) continue;
        float e = Flat(p, d.p);
        if (e < d.reach) risk[i] = std::max(risk[i], d.k * (1 - e / d.reach));
    }
    for (auto& p : goals) {
        int i = g.Near(p, 4.f);
        goalNode.push_back(i);
        if (i >= 0 && cost[i] > 0) { cost[i] = 0; heap.push_back({0.f, i}); }
    }
    std::make_heap(heap.begin(), heap.end(), std::greater<>());
}
bool Field::Step(const Grid& g, int budget) {
    while (!done) {
        if (heap.empty()) { done = true; break; }
        if (budget-- <= 0) return false;
        std::pop_heap(heap.begin(), heap.end(), std::greater<>());
        auto [c, i] = heap.back(); heap.pop_back();
        if (shut[i]) continue;
        shut[i] = 1;
        if (i == stop) { done = true; break; }
        auto to = [&](int j) {
            if (j < 0 || j >= (int)cost.size() || shut[j]) return;
            float v = c + world::Dist(g.n[i].p, g.n[j].p) * (1 + (risk[i] + risk[j]) * 0.5f);
            if (v < cost[j]) { cost[j] = v; next[j] = i; heap.push_back({v, j}); std::push_heap(heap.begin(), heap.end(), std::greater<>()); }
        };
        for (int j : g.n[i].link) to(j);
        if (g.n[i].more) if (auto e = g.extra.find(i); e != g.extra.end()) for (int j : e->second) to(j);
    }
    return true;
}
std::vector<P3> Field::Path(const Grid& g, P3 from, int node, int* which) const {
    std::vector<P3> out;
    if (!Reached(node)) return out;
    std::vector<int> way;
    for (int i = node, k = 0; i >= 0 && k < kMaxNodes; i = next[i], ++k) way.push_back(i);
    // straight pieces instead of steps from square to square; near an enemy the way stays as it was found
    out.push_back(from);
    for (size_t a = 0; a < way.size();) {
        size_t b = a;
        for (size_t t = a + 1; t < way.size() && t <= a + 26 && risk[way[t]] <= 0; ++t) if (g.Clear(g.n[way[a]].p, g.n[way[t]].p)) b = t;
        if (a == 0 && Flat(from, g.n[way[0]].p) > 0.9f) out.push_back(g.n[way[0]].p);
        if (b == a) b = a + 1;
        if (b >= way.size()) break;
        // the heights in between: a straight piece over stairs would hang in the air
        for (size_t t = a + 1; t < b; ++t) {
            float k = (float)(t - a) / (b - a), y = g.n[way[a]].p.y + (g.n[way[b]].p.y - g.n[way[a]].p.y) * k;
            if (std::fabs(g.n[way[t]].p.y - y) > 0.25f && (t - a) % 2 == 0) { P3 p = Mix(g.n[way[a]].p, g.n[way[b]].p, k); p.y = g.n[way[t]].p.y; out.push_back(p); }
        }
        out.push_back(g.n[way[b]].p);
        a = b;
    }
    int goal = -1;
    for (size_t i = 0; i < goalNode.size(); ++i) if (goalNode[i] == way.back()) { goal = (int)i; break; }
    if (which) *which = goal;
    if (goal >= 0) { P3 e = goals[goal]; e.y = g.n[way.back()].p.y; if (Flat(e, out.back()) > 0.2f) out.push_back(e); }
    return out;
}
float Length(const std::vector<P3>& v) { float d = 0; for (size_t i = 1; i < v.size(); ++i) d += world::Dist(v[i - 1], v[i]); return d; }
std::vector<P3> Resample(const std::vector<P3>& v, float step, float most) {
    std::vector<P3> o;
    if (v.empty() || step <= 0) return o;
    o.push_back(v[0]);
    float left = step, all = 0;
    for (size_t i = 1; i < v.size(); ++i) {
        float d = world::Dist(v[i - 1], v[i]), at = 0;
        while (d - at >= left) {
            at += left; all += left; left = step;
            if (all > most) return o;
            o.push_back(Mix(v[i - 1], v[i], at / d));
        }
        left -= d - at;
    }
    if (left < step * 0.6f) o.push_back(v.back());
    return o;
}
static float Turned(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
Turn NextTurn(const std::vector<P3>& path, float yaw) {
    if (path.empty()) return {};
    const float all = Length(path);
    if (all < 1.5f) return {TN_Here, all};
    const auto v = Resample(path, 0.5f, 40.f);
    const int n = (int)v.size();
    auto head = [&](int i, int j) { return std::atan2(v[j].x - v[i].x, v[j].z - v[i].z); };
    if (n >= 4) {
        float a = Turned(head(0, 3) - yaw);
        if (std::fabs(a) > 2.1f) return {TN_Back, 0};
        if (std::fabs(a) > 0.9f) return {a > 0 ? TN_Right : TN_Left, 0};
    }
    for (int i = 0; i < n; ++i) {
        int f = std::min(n - 1, i + 6);                         // stairs: more than 1.4 m up or down within 3 m
        float dy = v[f].y - v[i].y;
        if (std::fabs(dy) > 1.4f) return {dy > 0 ? TN_Up : TN_Down, i * 0.5f};
        if (i >= 3 && i + 3 < n) {
            float a = Turned(head(i, i + 3) - head(i - 3, i));
            if (std::fabs(a) > 0.75f) return {a > 0 ? TN_Right : TN_Left, i * 0.5f};
        }
    }
    return {TN_Ahead, all};
}

// ======================================================================== the screen
static float Dot(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
P3 Camera::View(P3 p) const { P3 d{p.x - pos.x, p.y - pos.y, p.z - pos.z}; return {Dot(d, r), Dot(d, u), Dot(d, f)}; }
bool Camera::Point(P3 p, float& x, float& y) const {
    P3 v = View(p);
    if (!ok || v.z < 0.1f) return false;
    x = 0.5f + 0.5f * v.x / (v.z * tx); y = 0.5f - 0.5f * v.y / (v.z * ty);
    return true;
}
int Camera::Poly(const P3* in, int n, float (*out)[2]) const {
    if (!ok || n < 1) return 0;
    const float nz = 0.1f;
    int k = 0;
    P3 was = View(in[n - 1]);
    auto put = [&](P3 v) { out[k][0] = 0.5f + 0.5f * v.x / (v.z * tx); out[k][1] = 0.5f - 0.5f * v.y / (v.z * ty); ++k; };
    for (int i = 0; i < n; ++i) {
        P3 now = View(in[i]);
        if ((was.z < nz) != (now.z < nz)) { P3 c = Mix(was, now, (nz - was.z) / (now.z - was.z)); c.z = nz; put(c); }
        if (now.z >= nz) put(now);
        was = now;
        if (k > n) return k;
    }
    return k;
}

// ======================================================================== the escapes
const char* const kExitNames[EX_Count] = {"Главная дверь", "Машина", "Робот", "Паучий подвал", "Тайники"};
#define NO3 {nullptr, nullptr, nullptr}
const StepDef kSteps[] = {
    // ---- the front door
    {EX_Door, "Сбить доску с двери", {"Hammer"}, {"PlankDoor"}, "PlankHit", 2, 0, false},
    {EX_Door, "Открыть навесной замок", {"PDKey"}, {"HanglockDoor"}, "UsedPadlockKey", 0, 0, false},
    {EX_Door, "Перерезать первый провод", {"Pliers", "ChainCutter"}, {"Cable1"}, "CutWire1", 0, 0, false},
    {EX_Door, "Перерезать второй провод", {"Pliers", "ChainCutter"}, {"Cable2"}, "CutWire2", 0, 0, false},
    {EX_Door, "Ввести код", {"Code"}, {"CodeLock"}, "UsedCode", 0, 0, false},
    {EX_Door, "Вставить батарейку", {"Battery"}, {"BatteryPlaced"}, "UsedBattery", 0, 0, false},
    {EX_Door, "Открутить панель рубильника", {"Screwdriver"}, {"PanelSwitch"}, "ScrewedSwitchEX", 0, 0, false},
    {EX_Door, "Опустить рубильник", NO3, {"PanelSwitch"}, "OpenedExLock", 0, 1, false},
    {EX_Door, "Открыть дверь мастер-ключом", {"MasterKey"}, {"HanglockDoor"}, "UsedMaster", 0, 2, false},
    // ---- the car
    {EX_Car, "Поставить деталь двигателя", {"Engine"}, {"EnginePartPlace"}, "PlacedEnginePart", 0, 0, false},
    {EX_Car, "Затянуть болты двигателя", {"Wrench"}, {"EnginePartPlace"}, "SkruvEngine", 6, 1, false},
    {EX_Car, "Поставить аккумулятор", {"CarBattery"}, {"CarBatteryInPlace"}, "PlacedCarBattery", 0, 0, false},
    {EX_Car, "Вкрутить свечу", {"SparkPlug"}, {"PlacedSparkplug"}, "usedSparkPlug", 0, 0, false},
    {EX_Car, "Залить бензин", {"Gas"}, {"FuelTank"}, "TankFuelled", 0, 0, false},
    {EX_Car, "Снять замок с ворот гаража", {"PDKey"}, {"HangLockPort"}, "usedPadlockForPort", 0, 0, false},
    {EX_Car, "Открыть ворота гаража", NO3, {"AudioGP"}, "openedPort", 0, 1, false},
    {EX_Car, "Сесть в машину с ключом и завести", {"CarKey"}, {"EnginePartPlace"}, "@CarOn", 0, 2, false},
    // ---- the robot
    {EX_Robot, "Открыть электрошкаф", {"CabinetKey"}, {"DoorPanel"}, "usedElecKey", 0, 0, false},
    {EX_Robot, "Вставить предохранитель", {"Fuse"}, {"FusePlaced"}, "fuseInPlace", 0, 0, false},
    {EX_Robot, "Зарядить четыре катушки дубинкой", {"ElectricBaton"}, {"Sparking1", "Sparking2", "Sparking3", "Sparking4"}, "RechargedSites", 4, 0, false},
    {EX_Robot, "Подключить данные робота", {"RoboData"}, {"DataUSBPlaced"}, "PlacedUSB", 0, 0, false},
    {EX_Robot, "Запустить зарядку и дождаться конца", NO3, {"DataUSBPlaced"}, "RechargedRobot", 0, 2, false},
    // ---- the cellar of the spiders
    {EX_Spider, "Открыть люк", {"SpiderKey"}, {"HatchSpiderCellar"}, "SpiderCellarDone", 0, 0, true},
    {EX_Spider, "Поставить вентиль", {"WheelCrank"}, {"@WheelCrankCollider"}, "WheelCrankPlaced", 0, 0, true},
    {EX_Spider, "Вставить палку в запор решётки", {"WoodenStick"}, {"PadlockRusty"}, "PlacedStick", 0, 0, false},
    {EX_Spider, "Перекусить цепь", {"ChainCutter"}, {"PadlockRusty"}, "UsedChainCutter", 0, 0, false},
    {EX_Spider, "Снять ржавый замок", {"RustyKey"}, {"PadlockRusty"}, "UsedRustyPadlock", 0, 0, false},
    {EX_Spider, "Открыть решётку и выйти", NO3, {"TriggerLeave"}, "OpenedIronDoors", 0, 2, false},
    // ---- where things are hidden
    {EX_Stash, "Оружейный шкаф", {"WPKey"}, {"CrossBowDoor"}, "UsedWPKey", 0, 0, false},
    {EX_Stash, "Сейф", {"SafeKey"}, {"SafeDoorAnim"}, "UsedSafeKey", 0, 0, false},
    {EX_Stash, "Детский домик", {"PlayKey"}, {"LekhusPadlock"}, "usedPlayhouseKey", 0, 0, false},
    {EX_Stash, "Механизм с шестерёнками", {"RedCog", "OrangeCog"}, {"CollLekhus"}, "PlacedCogwheels", 0, 0, false},
    {EX_Stash, "Дверь особого ключа", {"SPKey"}, {"AtticLockPlace"}, "UsedSpecialKey", 0, 0, false},
    {EX_Stash, "Дверца с пультом", {"Remote"}, {"HandleIn"}, "usedRemote", 0, 0, false},
    {EX_Stash, "Место для арбуза", {"Melon"}, {"MelonPlace"}, "PlacedMelon", 0, 0, false},
    {EX_Stash, "Поднять колючую проволоку", {"Winch"}, {"WinchHandleThere"}, "IsUpFully", 0, 0, false},
    {EX_Stash, "Книжный шкаф", {"Book"}, {"BookPlaced"}, "@Book", 0, 0, false},
    {EX_Stash, "Мостик из доски", {"Plank"}, {"PlankPL"}, "usedPlank", 0, 0, false},
    {EX_Stash, "Багажник машины", {"CarKey"}, {"CarTrunk"}, "UsedCarKey", 0, 0, false},
    {EX_Stash, "Собрать дробовик", {"Shotgun_Barrel", "Shotgun_Trigger", "Shotgun_Buttstock"}, {"P1", "P2", "P3"}, "GotShotgun", 0, 0, false},
    {EX_Stash, "Ржавая решётка", {"Screwdriver"}, {"MetalRust"}, "ScrewedOldHouse", 0, 0, false},
    {EX_Stash, "Вентилятор на чердаке", {"Pliers", "ChainCutter"}, {"AtticCable"}, "CutAtticWire", 0, 0, false},
    {EX_Stash, "Люк в подвале пауков", {"Screwdriver"}, {"ScrewPlattaSpiderCellar"}, "ScrewedPlattaSpiderCellar", 0, 0, true},
};
#undef NO3
const int kStepCount = (int)std::size(kSteps);
static_assert(std::size(kSteps) <= kMaxEscape);

bool Needed(const Facts& f, int i) {
    if (i < 0 || i >= kStepCount || kSteps[i].extra || !f.known[i]) return false;
    if (kSteps[i].exit != EX_Door) return true;
    const std::string flag = kSteps[i].flag;
    // the same conditions as in the game (HandlePuzzles.Update)
    bool code, battery, lock;
    if (f.el == 1 && f.version > 2) code = battery = lock = true;
    else if (f.version >= 0 && f.version <= 2) { code = true; battery = lock = false; }
    else { code = f.diff >= 1; battery = f.diff >= 2; lock = f.diff >= 3; }
    if (flag == "UsedCode") return code;
    if (flag == "UsedBattery") return battery;
    if (flag == "ScrewedSwitchEX" || flag == "OpenedExLock") return lock;
    return true;
}
void Count(const Facts& f, int exit, int& done, int& all) {
    done = all = 0;
    for (int i = 0; i < kStepCount; ++i) if (kSteps[i].exit == exit && Needed(f, i)) { ++all; done += f.done[i]; }
}
bool Ready(const Facts& f, int i) {
    if (i < 0 || i >= kStepCount) return false;
    const StepDef& s = kSteps[i];
    if (s.after == 1) return i > 0 && (f.done[i - 1] || !f.known[i - 1]);
    if (s.after == 2) {
        if (s.exit == EX_Door && f.doorFree) return true;       // the game itself says so
        for (int k = 0; k < kStepCount; ++k) if (k != i && kSteps[k].exit == s.exit && Needed(f, k) && !f.done[k]) return false;
    }
    return true;
}
bool Fits(int step, int item) {
    if (item < 0 || item >= kGameItemCount || step < 0 || step >= kStepCount) return false;
    for (auto k : kSteps[step].item) if (k && !strcmp(k, kGameItems[item].key)) return true;
    return false;
}
bool PlaceOf(const Facts& f, int step, P3 me, P3& out) {
    if (step < 0 || step >= kStepCount) return false;
    float best = 1e9f; bool ok = false, on = false;
    for (auto& s : f.place[step]) {
        if (!s.has || (on && !s.active)) continue;
        float d = world::Dist(s.p, me);
        if ((s.active && !on) || d < best) { best = d; out = s.p; ok = true; on |= s.active; }
    }
    return ok;
}
int BestExit(const Facts& f) {
    int best = EX_Door; float most = 0.001f;
    for (int e = 0; e < EX_Stash; ++e) { int d, a; Count(f, e, d, a); if (a && (float)d / a > most) { most = (float)d / a; best = e; } }
    return best;
}
std::vector<int> UsesOf(const Facts& f, int item) {
    std::vector<int> v;
    for (int i = 0; i < kStepCount; ++i) {
        if (!f.known[i] || f.done[i] || !Fits(i, item)) continue;
        if (kSteps[i].exit == EX_Door && !Needed(f, i)) continue;       // this run does not have that lock
        v.push_back(i);
    }
    std::stable_sort(v.begin(), v.end(), [&](int a, int b) { return Ready(f, a) > Ready(f, b); });
    return v;
}
Advice Advise(const Facts& f, int exit, int held, const std::vector<guide::Thing>& things, P3 me) {
    Advice a;
    if (!f.live) return a;
    a.exit = exit < 0 || exit >= EX_Count ? BestExit(f) : exit;
    int done, all; Count(f, a.exit, done, all);
    if (!all) return a;
    auto open = [&](int i) { return kSteps[i].exit == a.exit && Needed(f, i) && !f.done[i]; };
    if (done == all) { a.kind = AD_Done; return a; }
    // what is in the hands goes to its place first
    float best = 1e9f;
    for (int i = 0; i < kStepCount; ++i) if (open(i) && Ready(f, i) && Fits(i, held)) {
        P3 p; bool has = PlaceOf(f, i, me, p); float d = has ? world::Dist(p, me) : 1e8f;
        if (d < best) { best = d; a.kind = AD_Use; a.step = i; a.item = held; a.has = has; a.p = p; }
    }
    if (a.kind) return a;
    // something to do by hand, or the nearest thing that is needed; going upstairs counts more than metres
    for (int i = 0; i < kStepCount; ++i) {
        if (!open(i) || !Ready(f, i)) continue;
        if (!kSteps[i].item[0]) { P3 p; bool has = PlaceOf(f, i, me, p); a.kind = AD_Do; a.step = i; a.item = -1; a.has = has; a.p = p; return a; }
        for (auto& t : things) if (Fits(i, t.item)) {
            float d = t.dist + 3 * std::fabs(t.p.y - me.y);
            if (d < best) { best = d; a.kind = AD_Take; a.step = i; a.item = t.item; a.has = true; a.p = t.p; }
        }
    }
    if (a.kind) return a;
    for (int i = 0; i < kStepCount; ++i) if (open(i) && Ready(f, i)) { a.kind = AD_Search; a.step = i; a.item = guide::ItemOfKey(kSteps[i].item[0]); return a; }
    return a;
}
std::string AdviceText(const Advice& a) {
    const std::string item = a.item >= 0 && a.item < kGameItemCount ? kGameItems[a.item].name : "", step = a.step >= 0 && a.step < kStepCount ? kSteps[a.step].name : "";
    switch (a.kind) {
    case AD_Take: return "Возьмите: " + item;
    case AD_Use: case AD_Do: return step;
    case AD_Search: return "Найдите: " + item;
    case AD_Done: return "Всё готово, выходите";
    }
    return "";
}

// ======================================================================== the ghost
float Ghost::Metres() const { float d = 0; for (size_t i = 1; i < s.size(); ++i) if (float e = world::Dist(s[i - 1].p, s[i].p); e < 3) d += e; return d; }
std::string GhostText(const Ghost& g) {
    char b[96];
    snprintf(b, sizeof b, "zenghost 1 %d %lld %d %.0f ", g.scene, g.when, (int)g.s.size(), g.Metres());
    std::string t = b + guide::Clean(g.name, 80) + "\n";
    for (auto& q : g.s) { snprintf(b, sizeof b, "%.2f %.2f %.2f %.2f\n", q.p.x, q.p.y, q.p.z, q.yaw); t += b; }
    return t;
}
static bool GhostHead(const std::string& head, GhostInfo& g) {
    int n = 0, count = 0;
    if (sscanf(head.c_str(), "zenghost 1 %d %lld %d %f %n", &g.scene, &g.when, &count, &g.metres, &n) < 4 || !n || count < 2 || count > kMostPoses || !(g.metres >= 0 && g.metres < 1e7f)) return false;
    g.time = (count - 1) * kPose;
    g.name = guide::Clean(head.substr(std::min((size_t)n, head.size())), 80);
    if (g.name.empty()) g.name = "Забег";
    return true;
}
bool GhostParse(const std::string& t, Ghost& g) {
    g = {};
    size_t e = t.find('\n');
    GhostInfo i;
    if (e == std::string::npos || !GhostHead(t.substr(0, e), i)) return false;
    g.scene = i.scene; g.when = i.when; g.name = i.name;
    for (const char* p = t.c_str() + e + 1; *p && (int)g.s.size() < kMostPoses;) {
        Pose q; float* f[4] = {&q.p.x, &q.p.y, &q.p.z, &q.yaw}; bool ok = true;
        const char* end = strchr(p, '\n');
        for (auto v : f) { char* c; *v = strtof(p, &c); ok = ok && c != p && (!end || c <= end); p = c; }
        if (ok && Sane(q.p) && std::fabs(q.yaw) < 100) g.s.push_back(q);
        if (!end) break;
        p = end + 1;
    }
    return g.s.size() > 1;
}
static bool PlainName(const std::string& f) { return !f.empty() && f.size() < 80 && f.find_first_of("\\/:*?\"<>|") == std::string::npos && f.rfind("ghost_", 0) == 0; }
bool GhostSave(const std::string& file, const Ghost& g) {
    if (!PlainName(file) || g.s.size() < 2) return false;
    CreateDirectoryW(WidePath(g_baseDir + "configs").c_str(), nullptr);
    CreateDirectoryW(WidePath(world::Dir()).c_str(), nullptr);
    return WriteFileUtf8(world::Dir() + file, GhostText(g));
}
bool GhostLoad(const std::string& file, Ghost& g) { std::string t; return PlainName(file) && ReadFileU8(world::Dir() + file, t) && GhostParse(t, g); }
bool GhostDelete(const std::string& file) { return PlainName(file) && DeleteFileW(WidePath(world::Dir() + file).c_str()); }
std::vector<GhostInfo> GhostList() {
    std::vector<GhostInfo> v;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(WidePath(world::Dir() + "ghost_*.txt").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return v;
    do {
        GhostInfo g; g.file = Utf8Path(fd.cFileName);
        char b[256] = "";                                       // only the first line: the files are long
        if (FILE* q = _wfopen(WidePath(world::Dir() + g.file).c_str(), L"rb")) { b[fread(b, 1, sizeof b - 1, q)] = 0; fclose(q); }
        std::string head = b;
        if (PlainName(g.file) && head.find('\n') != std::string::npos && GhostHead(head.substr(0, head.find('\n')), g)) v.push_back(g);
    } while (v.size() < 200 && FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.when != b.when ? a.when > b.when : a.file < b.file; });
    return v;
}
void Recorder::Push(float dt, P3 p, float yaw) {
    if (!(dt >= 0) || !Sane(p) || !(std::fabs(yaw) < 100) || (int)s.size() >= kMostPoses) return;
    wait -= dt;
    if (!s.empty() && wait > 0) return;
    wait = s.empty() ? kPose : std::max(0.f, wait + kPose);
    s.push_back({p, yaw});
}
void Replay::Set(Ghost g) {
    ghost = std::move(g); t = 0; way.clear();
    float d = 0;
    for (size_t i = 0; i < ghost.s.size(); ++i) { if (i) { float e = world::Dist(ghost.s[i - 1].p, ghost.s[i].p); if (e < 3) d += e; } way.push_back(d); }
}
Pose Replay::At(float when) const {
    if (ghost.s.empty()) return {};
    float k = std::clamp(when / kPose, 0.f, (float)(ghost.s.size() - 1));
    size_t i = (size_t)k, j = std::min(i + 1, ghost.s.size() - 1);
    const Pose &a = ghost.s[i], &b = ghost.s[j];
    k -= i;
    if (world::Dist(a.p, b.p) >= 3) return k < 0.5f ? a : b;    // a teleport is not a walk
    return {Mix(a.p, b.p, k), a.yaw + Turned(b.yaw - a.yaw) * k};
}
std::vector<P3> Replay::Trail(float sec) const {
    std::vector<P3> v;
    if (ghost.s.empty()) return v;
    v.push_back(Now().p);
    for (int i = (int)std::min(t / kPose, (float)(ghost.s.size() - 1)), n = (int)(sec / kPose); i >= 0 && n-- > 0; --i) {
        if (world::Dist(v.back(), ghost.s[i].p) >= 3) break;
        v.push_back(ghost.s[i].p);
    }
    return v;
}
int Replay::NearestTo(P3 me, float reach) const {
    int best = -1; float d = 1e9f; const float now = t / kPose;
    for (size_t i = 0; i < ghost.s.size(); ++i) {
        float e = world::Dist(ghost.s[i].p, me);
        if (e > reach) continue;
        float v = e + std::fabs((float)i - now) * 0.01f;        // a place passed twice: the time closer to the ghost
        if (v < d) { d = v; best = (int)i; }
    }
    return best;
}
bool Replay::Ahead(P3 me, float& m) const {
    int i = NearestTo(me, 2.5f);
    if (i < 0 || way.empty()) return false;
    m = way[i] - way[(size_t)std::clamp(t / kPose, 0.f, (float)(way.size() - 1))];
    return true;
}

const char* const kFoeStates[FS_Count] = {"", "Стоит", "Обходит дом", "Идёт на звук", "Ищет", "Гонится", "Ослеплён", "Выведен из строя"};

} // namespace nav
