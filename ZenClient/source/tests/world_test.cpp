// The map, the rewind, the rules and the log without the game: world.cpp, and the real features_world.inl and features_guide.inl against a small
// imitation of a level. It checks our logic; it says nothing about how the real level behaves.
//   g++ -O1 -std=c++20 -DNOMINMAX -DUNICODE -Isrc -static tests/world_test.cpp src/world.cpp src/guide.cpp src/nav.cpp src/timer.cpp src/state.cpp src/log.cpp -luser32 -o world_test.exe
//   world_test <empty folder>
#include "../src/il2cpp.hpp"
#include "../src/unity.hpp"
#include "../src/features.hpp"
#include "../src/log.hpp"
#include "../src/items.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <unordered_map>
using U::V3;

static int g_checks = 0, g_failed = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

// ---------------------------------------------------------------- the runtime and the engine
struct Obj { Il2CppObject o{}; void* alive = this; char data[2048] = {}; V3 pos{0, 0, 0}; bool active = true, enabled = true; };
static Obj* Of(void* p) { return reinterpret_cast<Obj*>(p); }
static Il2CppObject* Raw(Obj* o) { return reinterpret_cast<Il2CppObject*>(o); }
static std::vector<Il2CppObject*> g_handles{nullptr};
static int g_live = 0, g_warps = 0, g_moves = 0, g_scene = 1, g_frame = 0, g_badMove = 0;
static float g_ts = 1, g_half = 1;
static Obj *g_body, *g_playerO, *g_status;
static Obj g_cam;
static std::string g_toast; static int g_toasts = 0;
void Toast(const std::string& t, int, int) { g_toast = t; ++g_toasts; }
int NpcTypeCount() { return 15; }
namespace il2 {
uint32_t GcNew(Il2CppObject* o) { if (!o) return 0; ++g_live; g_handles.push_back(o); return (uint32_t)g_handles.size() - 1; }
Il2CppObject* GcGet(uint32_t h) { return h ? g_handles[h] : nullptr; }
void GcFree(uint32_t h) { if (h) { if (g_handles[h]) --g_live; g_handles[h] = nullptr; } }
void* Class(const char*, const char*, const char* n) { static std::unordered_map<std::string, int*> m; auto& p = m[n]; if (!p) p = new int(0); return p; }
}
namespace U {
int ActiveSceneIndex() { return g_scene; }
int FrameCount() { return g_frame; }
float TimeScale() { return g_ts; }
Il2CppObject* TransformOf(Il2CppObject* o) { return o; }
Il2CppObject* GameObjectOf(Il2CppObject* o) { return o; }
bool ActiveInHierarchy(Il2CppObject* o) { return o && Of(o)->active; }
bool Enabled(Il2CppObject* o) { return Of(o)->enabled; }
Il2CppObject* MainCamera() { return Raw(&g_cam); }
V3 Forward(Il2CppObject*) { return {1, 0, 0}; }
V3 Right(Il2CppObject*) { return {0, 0, -1}; }                                   // the camera looks along x
int ScreenW() { return 1000; }
int ScreenH() { return 500; }
V3 WorldToScreen(Il2CppObject*, V3 p) { V3 v = p - g_cam.pos; return {500 - v.z / std::max(0.01f, std::fabs(v.x)) * 250, 250 + v.y / std::max(0.01f, std::fabs(v.x)) * 250, v.x}; }
V3 Pos(Il2CppObject* o) { return Of(o)->pos; }
void SetPos(Il2CppObject* o, V3 p) { if (g_body->enabled) ++g_badMove; Of(o)->pos = p; ++g_moves; }       // with the collider on, the game would put the player back
bool ColliderEnabled(Il2CppObject* o) { return Of(o)->enabled; }
void SetColliderEnabled(Il2CppObject* o, bool on) { Of(o)->enabled = on; }
Bounds ColliderBounds(Il2CppObject* o) { V3 p = Of(o) == g_body ? g_playerO->pos : Of(o)->pos; return {p, {0.3f, g_half, 0.3f}}; }
void AgentWarp(Il2CppObject* a, V3 p) { Of(a)->pos = p; ++g_warps; }
static std::unordered_map<Il2CppObject*, V3> g_dest; static bool g_hasFloor = true; static int g_asked = 0;
static std::unordered_map<std::string, int> g_prefs; static std::unordered_map<void*, std::vector<Obj*>> g_found;
V3 AgentDestination(Il2CppObject* a) { return g_dest[a]; }
static std::unordered_map<Il2CppObject*, std::vector<Obj*>> g_parts;
void SetEnabled(Il2CppObject* o, bool on) { Of(o)->enabled = on; }
Il2CppArray* ComponentsIn(Il2CppObject* go, void*, bool, bool) { static std::vector<char> v; auto& p = g_parts[go]; v.assign(sizeof(Il2CppArray) + 8 * (p.size() + 1), 0); auto* a = reinterpret_cast<Il2CppArray*>(v.data()); a->max_length = p.size(); for (size_t i = 0; i < p.size(); ++i) a->items[i] = p[i]; return a; }
bool AgentOnMesh(Il2CppObject* a) { return g_dest.count(a) > 0; }
bool HasFloor() { return g_hasFloor; }
Il2CppObject* AnyTransform(Il2CppObject* o) { return il2::Alive(o) ? o : nullptr; }
Il2CppObject* AnyGameObject(Il2CppObject* o) { return o; }
Il2CppObject* FindGameObject(const char*) { return nullptr; }
bool ActiveSelf(Il2CppObject* o) { return o && Of(o)->active; }
int PrefGetInt(const char* k, int def) { auto i = g_prefs.find(k); return i == g_prefs.end() ? def : i->second; }
Il2CppArray* FindObjectsOfType(void* k) {
    if (auto it = g_found.find(k); it != g_found.end()) { static std::vector<char> v; v.assign(sizeof(Il2CppArray) + 8 * (it->second.size() + 1), 0); auto* a = reinterpret_cast<Il2CppArray*>(v.data()); a->max_length = it->second.size(); for (size_t i = 0; i < it->second.size(); ++i) a->items[i] = it->second[i]; return a; }
    if (k != (void*)1) return nullptr;
    static char b[sizeof(Il2CppArray) + 16]; auto* a = reinterpret_cast<Il2CppArray*>(b); a->max_length = g_status ? 1 : 0; a->items[0] = g_status; return a; }
}
static bool g_keys[256];
namespace {
int off_cc = 0x40, off_moveDir = 0x50, off_killed = 0x60;
uint32_t g_playerH = 0;
bool g_inGame = false;
void* k_PlayerStatus = (void*)1;
bool Key(int vk) { return g_keys[vk]; }
bool GameFocused() { return true; }
struct NpcCache { uint32_t obj, agent, anim; std::vector<uint32_t> rends; uint32_t col; const char* label; int type; };
struct ItemCache { uint32_t col; uint32_t go; std::string label; int cat; };
std::vector<NpcCache> g_npcs;
std::vector<ItemCache> g_items;
unsigned g_autoMask = 0;
namespace pvp { bool on = false, over = false, cheated = false; bool On() { return on; } }
bool g_needItems = false;
const char *GAME = "", *UI_DLL = "";
bool God() { return g_cfg.god; }
bool Invis() { return g_cfg.invisible; }
bool Frozen() { return g_cfg.freezeEnemies; }
bool Fast() { return g_cfg.speed; }
template <typename T> bool Hook(void* t, void*, T**) { return t != nullptr; }
namespace co { static int escaped = -1; void Escaped(int e) { escaped = e; } bool Wants() { return false; } }
#include "../src/features_timer.inl"
#include "../src/features_world.inl"
int g_inHand = -1, g_gives = 0;
namespace items { int HeldNow() { return g_inHand; } void Give(int i) { g_inHand = i; ++g_gives; } }
}
static int g_game = -1, g_games = 0;
void ActionGame(int act) { g_game = act; ++g_games; }
namespace {
#include "../src/features_guide.inl"
#include "../src/features_nav.inl"
}
using namespace world;

static float Rnd(float a, float b) { return a + (b - a) * (rand() / (float)RAND_MAX); }

static void Logic() {
    // ---- map
    Map m; P3 out;
    CHECK(m.Add({0.1f, 0, 0.1f}, false) && !m.Add({0.2f, 0, 0.2f}, false) && !m.Nearest({0, 0, 0}, 9, out));       // an enemy's step is no place to go
    CHECK(m.Add({0.3f, 0, 0.3f}, true) && m.Nearest({1, 0.9f, 1}, 2.5f, out) && out.x == 0.3f);
    CHECK(!m.Nearest({0.3f, 3, 0.3f}, 2.5f, out) && !m.Nearest({9, 0, 9}, 2.5f, out));                             // another storey, too far
    CHECK(!m.Add({NAN, 0, 0}, true) && !m.Add({0, INFINITY, 0}, true) && m.cells.size() == 1);
    for (int f = 0; f < 3; ++f) for (int x = -20; x < 20; ++x) for (int z = -10; z < 10; ++z) m.Add({x * 0.5f + 0.2f, f * 3.2f - 3, z * 0.5f + 0.2f}, true);
    for (int i = 0; i < 12; ++i) m.Add({30 + i * 0.5f, i * 0.27f, 0}, true);
    std::vector<Cell> c; for (auto& [k, v] : m.cells) c.push_back(v);
    auto fl = Floors(c); CHECK(fl.size() == 3 && std::fabs(fl[0] + 3) < 0.6f && std::fabs(fl[2] - 3.4f) < 0.6f && FloorOf(fl, 0.4f) == 1 && FloorOf(fl, 99) == 2 && Floors({}).empty() && FloorOf({}, 1) == 0);
    m.marks = {{"Кухня | у печи", {1, 2, 3}}, {"", {0, 0, 0}}};
    size_t n = m.cells.size(); std::string path = Dir() + "map_t.txt";
    CHECK(m.Save(path)); Map k; CHECK(k.Load(path) && k.cells.size() == n && k.marks.size() == 2 && k.marks[0].name == "Кухня | у печи" && k.marks[0].p.z == 3);
    WriteFileUtf8(path, "zenmap 1\nc 1 2\nc nan 0 0 1 1\nc 1 1 1 -5 1\nm\nm 1 2\nc 1 0 1 3 1\n\xff\xfe\n"); CHECK(k.Load(path) && k.cells.size() == 1 && k.marks.empty());
    WriteFileUtf8(path, "мусор"); CHECK(!k.Load(path) && k.cells.empty()); CHECK(!k.Load(Dir() + "нет.txt"));
    for (int i = 0; i < 70000; ++i) k.Add({(float)(i % 300), 0, (float)(i / 300)}, true);
    CHECK(k.cells.size() <= 60000);

    // ---- history
    History h; Sample s; CHECK(!h.Back(1, s));
    for (int i = 0; i < 6000; ++i) h.Push(1 / 60.f, {i / 60.f, 0, 0}, -1, {{7, {i / 60.f, 0, 5}}});
    CHECK(h.Length() <= 60.2f && h.Length() > 59 && h.s.size() < 640);
    CHECK(h.Back(5, s) && std::fabs(s.p.x - 95) < 0.3f && s.foes[0].p.x == s.p.x);
    float last = s.p.x; int steps = 0; while (h.Back(0.05f, s)) { CHECK(s.p.x <= last); last = s.p.x; if (++steps > 3000) break; }
    CHECK(steps > 900 && steps < 1300 && h.s.size() == 1 && h.Length() < 0.01f);                                   // stops at the beginning
    h.Push(-1, {0, 0, 0}, 0, {}); h.Push(1, {NAN, 0, 0}, 0, {}); CHECK(h.s.size() == 1);

    // ---- rules: text
    std::vector<Rule> r = {{true, WC_Near, 2, 4.5f, WD_Slow}, {false, WC_Day, 0, 3, WD_Return}};
    auto q = RulesParse(RulesText(r)); CHECK(q.size() == 2 && q[0].val == 4.5f && q[0].who == 2 && !q[1].on && q[1].act == WD_Return && RulesText(q) == RulesText(r));
    CHECK(RulesParse("").empty() && RulesParse("abc;1,2;;;").empty() && RulesParse("1,99,0,1,0;1,0,0,1,99;").empty());
    q = RulesParse("1,0,-4,1e9,0;1,0,999,-7,0;1,0,0,nan,0"); CHECK(q.size() == 3 && q[0].val == 40 && q[0].who == 0 && q[1].val == 1 && q[1].who == 30 && q[2].val == 5);
    std::string many; for (int i = 0; i < 40; ++i) many += "1,0,0,5,0;"; CHECK((int)RulesParse(many).size() == kMaxRules && RulesText(RulesParse(many)).size() < 600);
    // ---- rules: work
    Brain b; Senses e; e.dist.assign(15, -1.f); std::vector<int> f;
    b.Set({{true, WC_Near, 0, 5, WD_Invisible}, {true, WC_Near, 2, 5, WD_God}, {true, WC_Near, 0, 5, WD_Tell}});
    CHECK(b.Step(0.1f, e, f) == 0 && f.empty());
    e.dist[0] = 4; CHECK(b.Step(0.1f, e, f) == 1u << WD_Invisible && f == std::vector<int>{2} && b.Active() == 5);          // Granny, not Grandpa
    CHECK(b.Step(0.1f, e, f) == 1u << WD_Invisible && f.empty());                                                           // tells once
    e.dist[0] = 6; for (int i = 0; i < 30; ++i) b.Step(0.1f, e, f);
    CHECK(b.Step(0.1f, e, f) == 1u << WD_Invisible);                                                                        // 1.5 m of slack
    e.dist[0] = 7; CHECK(b.Step(0.1f, e, f) == 0);
    e.dist[1] = 1; CHECK(b.Step(0.1f, e, f) == (1u << WD_Invisible | 1u << WD_God));
    e.dist[1] = -1; CHECK(b.Step(0.1f, e, f) != 0); for (int i = 0; i < 12; ++i) b.Step(0.1f, e, f); CHECK(b.Step(0.1f, e, f) == 0);    // at least a second
    b.Set({{true, WC_Near, 0, 5, WD_Rewind}}); int fires = 0; for (int i = 0; i < 100; ++i) { e.dist[0] = i % 20 < 10 ? 2 : 30; b.Step(0.1f, e, f); fires += (int)f.size(); } CHECK(fires == 2);   // not more often than in 5 seconds
    b.Set({{true, WC_Rush, 0, 3, WD_Speed}}); e.dist[0] = 15; bool on = false; for (int i = 0; i < 25; ++i) { e.dist[0] -= 0.4f; on |= b.Step(0.1f, e, f) != 0; } CHECK(on);
    b.Reset(); e.dist[0] = 15; on = false; for (int i = 0; i < 40; ++i) { e.dist[0] -= 0.1f; on |= b.Step(0.1f, e, f) != 0; } CHECK(!on);
    b.Reset(); e.dist[0] = 40; b.Step(0.1f, e, f); e.dist[0] = 3; CHECK(b.Step(0.1f, e, f) == 0);                            // a teleport is not a rush
    b.Set({{true, WC_Far, 0, 20, WD_Speed}, {true, WC_Still, 0, 10, WD_Freeze}, {true, WC_Time, 0, 5, WD_Slow}, {true, WC_Day, 0, 3, WD_God}}); e = {}; e.dist.assign(15, -1.f);
    CHECK(b.Step(0.1f, e, f) == 1u << WD_Speed); e.still = 11; e.time = 301; e.day = 3; CHECK(b.Step(0.1f, e, f) == (1u << WD_Speed | 1u << WD_Freeze | 1u << WD_Slow | 1u << WD_God));
    b.rules[0].on = false; CHECK(!(b.Step(0.1f, e, f) >> WD_Speed & 1)); b.Set({}); CHECK(b.Step(0.1f, e, f) == 0 && b.Active() == 0);

    // ---- log
    Log g; CHECK(!g.End()); g.Begin(1000); g.Step(1, {0, 0, 0}, -1, 1); CHECK(!g.End() && g.runs.empty());
    g.Begin(2000); for (int i = 0; i < 6000; ++i) g.Step(0.1f, {i * 0.1f, 0, 0}, i % 1000 < 100 ? 2.f : 20.f, i / 3000 + 1);
    g.Step(0.1f, {5000, 0, 0}, 20, 2); g.Caught();
    CHECK(std::fabs(g.cur.time - 600) < 1 && std::fabs(g.cur.dist - 600) < 1 && g.cur.meets == 6 && g.cur.nearest == 2 && g.cur.day == 2);
    CHECK(g.Curve(160).size() == 160 && g.End() && g.runs.size() == 1 && g.runs[0].caught == 1);
    CHECK(*std::min_element(g.runs[0].graph, g.runs[0].graph + kGraph) == 20);
    g.Begin(3000); for (int i = 0; i < 30000; ++i) g.Step(0.5f, {0, 0, 0}, 9, 1); CHECK(g.Curve(9999).size() < 960 && g.End() && g.runs[0].start == 3000);
    path = Dir() + "runs_t.txt"; CHECK(g.Save(path)); Log l; l.Load(path); CHECK(l.runs.size() == 2 && l.runs[1].meets == 6 && !memcmp(l.runs[1].graph, g.runs[1].graph, sizeof g.runs[1].graph));
    WriteFileUtf8(path, "zenruns 1\n1 2 3\n5 nan 1 1 1 1 1 1 1\n7 30 10 1 1 0 1 0 0 5 99999\n"); l.Load(path); CHECK(l.runs.size() == 1 && l.runs[0].graph[0] == 5 && l.runs[0].graph[1] == 999 && l.runs[0].graph[2] == -1);
}

static Obj player, body, status_, granny, agent, item;
static void Step(float dt, int n = 1) {
    for (int i = 0; i < n; ++i) { ++g_frame; wr::Moved(Raw(&player)); wr::tick = GetTickCount64() - (unsigned long long)(dt * 1000); wr::Tick(dt); }
}
static void Walk(P3 to, float speed = 3) {      // the point the game moves is half a body above the soles
    V3 d = V3{to.x, to.y + g_half, to.z} - player.pos; int n = std::max(1, (int)(U::Len(d) / speed / 0.05f));
    for (int i = 0; i < n; ++i) { player.pos = player.pos + d * (1.f / n); Step(0.05f); }
}

static void Game() {
    g_playerO = &player; g_body = &body; g_status = &status_;
    il2::At<Obj*>(Raw(&player), off_cc) = &body;
    player.pos = {0, 1, 0}; granny.pos = {30, 0, 0};
    g_snap.day = 1; g_disclaimerOpen = false;
    Step(0.05f, 3); CHECK(!world::g_world.live);
    wr::Do(WA_Goto, 0, 0, 0, ""); CHECK(g_toasts == 1);                                // not in a run: a message, nothing else
    g_playerH = il2::GcNew(Raw(&player)); g_inGame = true;
    g_npcs.push_back({il2::GcNew(Raw(&granny)), il2::GcNew(Raw(&agent)), 0, {}, 0, "Гренни", 0});
    Step(0.05f, 5); CHECK(world::g_world.live && world::g_world.control && std::fabs(wr::half - 1) < 0.01f && std::fabs(wr::me.y) < 0.01f);
    Walk({10, 0, 0}); Walk({10, 0, 10});
    CHECK(wr::map.cells.size() > 30 && std::fabs(wr::runs.cur.dist - 20) < 1 && wr::runs.cur.meets == 0);
    // ---- map in the menu
    g_menuOpen = true; g_cfg.tab = kWorldTab; g_items.push_back({il2::GcNew(Raw(&item)), il2::GcNew(Raw(&item)), "Молоток", 1}); Step(0.05f, 20);
    CHECK(world::g_world.cells.size() == wr::map.cells.size() && world::g_world.items.size() == 1 && world::g_world.foes.size() == 1 && !world::g_world.danger.empty());
    int rev = world::g_world.cellsRev; Step(0.05f, 20); CHECK(world::g_world.cellsRev == rev);                      // nothing new: not copied again
    // ---- teleport
    wr::Do(WA_Goto, 5, 0, 0.4f, ""); CHECK(std::fabs(player.pos.x - 5) < 0.6f && std::fabs(player.pos.y - 1.03f) < 0.01f && body.enabled && g_badMove == 0 && wr::runs.cur.jumps == 1);
    float dist = wr::runs.cur.dist; Step(0.05f, 3); CHECK(std::fabs(wr::runs.cur.dist - dist) < 0.1f);
    int t = g_toasts, mv = g_moves; wr::Do(WA_Goto, 100, 0, 100, ""); CHECK(g_toasts == t + 1 && g_moves == mv);
    body.enabled = false; Step(0.05f); wr::Do(WA_Goto, 5, 0, 0, ""); CHECK(g_moves == mv && !body.enabled); body.enabled = true;      // in a hiding place
    il2::At<bool>(Raw(&status_), off_killed) = true; Step(0.05f, 15); wr::Do(WA_Goto, 5, 0, 0, ""); CHECK(g_moves == mv && wr::runs.cur.caught == 1 && !world::g_world.control);
    il2::At<bool>(Raw(&status_), off_killed) = false; Step(0.05f, 15); g_menuOpen = false;
    CHECK(wr::hist.Length() < 1.5f);                                                    // no way back to before being caught
    // ---- marks
    wr::Do(WA_GoMark, -1, 0, 0, ""); CHECK(g_moves == mv);
    wr::Do(WA_Mark, 0, 0, 0, "Дом"); wr::Do(WA_Mark, 0, 0, 0, ""); CHECK(wr::map.marks.size() == 2 && wr::map.marks[0].name == "Дом" && wr::map.marks[1].name == "Метка 1");
    P3 home = wr::map.marks[1].p; Walk({0, 0, 0}); wr::Do(WA_GoMark, -1, 0, 0, ""); CHECK(world::Dist(wr::me, home) < 0.05f);
    wr::Do(WA_DelMark, 5, 0, 0, ""); wr::Do(WA_DelMark, 0, 0, 0, ""); CHECK(wr::map.marks.size() == 1);
    // ---- crouching: the soles stay where they are
    g_half = 0.5f; player.pos.y = home.y + 0.5f; Step(0.05f, 3); wr::Do(WA_GoMark, -1, 0, 0, ""); CHECK(std::fabs(player.pos.y - home.y - 0.53f) < 0.02f); g_half = 1; player.pos.y = home.y + 1; Step(0.05f, 3);
    // ---- rewind by a button
    wr::hist.Clear(); player.pos = {0, 1, 0}; Step(0.05f); granny.pos = agent.pos = {20, 0, 0};
    for (int i = 0; i < 400; ++i) { player.pos.x += 0.05f; granny.pos.z += 0.02f; Step(0.05f); }                    // 20 seconds, 1 m/s
    float x = player.pos.x; wr::Do(WA_Rewind, 5, 0, 0, ""); CHECK(wr::rewindLeft > 0); Step(0.05f, 60);
    CHECK(wr::rewindLeft <= 0 && std::fabs(x - player.pos.x - 5) < 1.6f && g_warps > 10 && std::fabs(agent.pos.z - 6) < 0.8f && g_badMove == 0);
    // ---- by a held key: goes on while it is held, ends at the beginning
    g_cfg.binds[BA_Rewind] = 'Z'; g_keys['Z'] = true; x = player.pos.x; Step(0.05f, 20); CHECK(world::g_world.rewinding && player.pos.x < x - 1);
    g_keys['Z'] = false; Step(0.05f, 2); x = player.pos.x; Step(0.05f, 5); CHECK(player.pos.x == x && !world::g_world.rewinding);
    g_keys['Z'] = true; Step(0.05f, 300); CHECK(player.pos.x < 1.f && wr::rewindLeft <= 0); g_keys['Z'] = false; Step(0.05f, 2);
    agent.enabled = false; int wp = g_warps; Step(0.05f, 60); wr::Do(WA_Rewind, 2, 0, 0, ""); Step(0.05f, 30); CHECK(g_warps == wp); agent.enabled = true;
    // ---- a pause stops everything
    Step(0.05f, 60); wr::Do(WA_Rewind, 2, 0, 0, ""); g_ts = 0; float left = wr::rewindLeft; Step(0.05f, 20); CHECK(wr::rewindLeft == left); g_ts = 1; Step(0.05f, 40);
    float tm = wr::runs.cur.time; g_ts = 0; Step(0.05f, 20); CHECK(wr::runs.cur.time == tm); g_ts = 1;
    // ---- rules
    wr::brain.Set({{true, WC_Near, 1, 5, WD_Invisible}, {true, WC_Near, 0, 2, WD_Rewind}}); granny.pos = {player.pos.x + 4, 0, player.pos.z};
    Step(0.05f, 3); CHECK(g_autoMask == 1u << WD_Invisible && world::g_world.hold == g_autoMask); CHECK(!g_cfg.invisible);      // the user's switch is not touched
    g_cfg.autoOn = false; Step(0.05f, 2); CHECK(g_autoMask == 0); g_cfg.autoOn = true;
    Step(0.05f, 60); granny.pos = {player.pos.x + 1, 0, player.pos.z}; int rw = wr::runs.cur.rewinds; Step(0.05f); CHECK(wr::runs.cur.rewinds == rw + 1); Step(0.05f, 5); CHECK(wr::rewindLeft > 0 && g_autoMask == 1u << WD_Invisible); Step(0.05f, 60);
    body.enabled = false; Step(0.05f, 2); CHECK(g_autoMask == 0); body.enabled = true;
    pvp::on = true; wr::Do(WA_GoMark, -1, 0, 0, ""); CHECK(pvp::cheated); pvp::on = false;
    // ---- a restart is another run, the map stays; leaving writes the files
    size_t cells = wr::map.cells.size(), kept = wr::runs.runs.size(); static Obj next = player; il2::At<Obj*>(Raw(&next), off_cc) = &body; g_playerO = &next; il2::GcFree(g_playerH); g_playerH = il2::GcNew(Raw(&next));
    ++g_frame; wr::Moved(Raw(&next)); wr::Tick(0.05f); CHECK(wr::runs.runs.size() == kept + 1 && wr::map.cells.size() >= cells && wr::runs.cur.time < 1 && wr::map.marks.size() == 1);
    g_inGame = false; wr::Tick(0.05f); CHECK(!world::g_world.live && g_autoMask == 0 && wr::player == 0);
    Map saved; CHECK(saved.Load(Dir() + "map_1.txt") && saved.cells.size() == wr::map.cells.size() && saved.marks.size() == 1);
    Log log; log.Load(Dir() + "runs.txt"); CHECK(log.runs.size() == kept + 1 && log.runs[0].caught == 1);
    wr::Do(WA_DelMark, 0, 0, 0, ""); saved.Load(Dir() + "map_1.txt"); CHECK(saved.marks.empty());                 // also from the main menu
    // ---- another level has its own map
    g_scene = 3; g_inGame = true; ++g_frame; wr::Moved(Raw(&next)); wr::Tick(0.05f); CHECK(wr::map.cells.size() <= 2);
    wr::Do(WA_ClearMap, 0, 0, 0, ""); wr::Do(WA_ClearRuns, 0, 0, 0, ""); CHECK(wr::runs.runs.empty() && wr::map.cells.empty());
    // ---- things that vanish between two frames
    g_npcs[0].obj = 0; next.alive = nullptr; ++g_frame; wr::Tick(0.05f); CHECK(!world::g_world.live); next.alive = &next; g_status = nullptr; il2::At<Obj*>(Raw(&next), off_cc) = nullptr;
    ++g_frame; wr::Moved(Raw(&next)); wr::Tick(0.05f); CHECK(!world::g_world.control); wr::Do(WA_Goto, 0, 0, 0, "");
    // ---- anything in any order
    static Obj p2; il2::At<Obj*>(Raw(&p2), off_cc) = &body; g_playerO = &p2; g_playerH = il2::GcNew(Raw(&p2)); g_status = &status_; g_npcs[0].obj = il2::GcNew(Raw(&granny)); srand(5);
    int live = g_live;
    for (int i = 0; i < 20000; ++i) {
        ++g_frame; p2.pos = p2.pos + V3{Rnd(-0.3f, 0.3f), Rnd(-0.02f, 0.02f), Rnd(-0.3f, 0.3f)}; granny.pos = {Rnd(-20, 20), 0, Rnd(-20, 20)};
        if (rand() % 40 == 0) body.enabled = rand() % 4; if (rand() % 60 == 0) g_inGame = rand() % 5; if (rand() % 90 == 0) il2::At<bool>(Raw(&status_), off_killed) = rand() % 5 == 0; if (rand() % 50 == 0) g_ts = rand() % 4 ? 1.f : 0.f;
        if (rand() % 30 == 0) g_keys['Z'] = rand() % 3 == 0; if (rand() % 25 == 0) wr::Do(rand() % 7, Rnd(-5, 30), Rnd(-1, 3), Rnd(-5, 5), rand() % 2 ? "x" : ""); if (rand() % 70 == 0) g_menuOpen = rand() % 2;
        if (rand() % 300 == 0) { std::vector<Rule> r; for (int k = rand() % 6; k-- > 0;) r.push_back({rand() % 4 != 0, rand() % WC_Count, rand() % 4, Rnd(1, 20), rand() % WD_Count}); wr::brain.Set(r); g_autoMask = 0; }
        bool was = body.enabled;
        if (rand() % 8) wr::Moved(Raw(&p2)); wr::tick = GetTickCount64() - rand() % 60; wr::Tick(0.02f);
        if (body.enabled != was || !(std::fabs(p2.pos.x) < 1e4f)) { ++g_failed; printf("FAIL: step %d\n", i); break; }
    }
    CHECK(g_live <= live + 2 && g_badMove == 0);                                                                  // no handles are lost
}

static void GuideLogic() {
    using namespace guide;
    // ---- names of the level (taken from the files of the game)
    static const std::pair<const char*, const char*> names[] = {{"Battery", "Battery"}, {"Bird Seed Box", "BirdSeed"}, {"Car Battery", "CarBattery"}, {"Car Key", "CarKey"}, {"Chain Cutter", "ChainCutter"}, {"Cutting Pliers", "Pliers"},
        {"Engine Part", "Engine"}, {"Gasoline", "Gas"}, {"Hammer", "Hammer"}, {"Master Key", "MasterKey"}, {"Orange Cogwheel", "OrangeCog"}, {"Padlock Code", "Code"}, {"Padlock Key", "PDKey"}, {"Play House Key", "PlayKey"}, {"Red Cogwheel", "RedCog"},
        {"Remote Control", "Remote"}, {"Rusty Padlock Key", "RustyKey"}, {"Safe Key", "SafeKey"}, {"Shotgun Barrel", "Shotgun_Barrel"}, {"Shotgun Buttstock", "Shotgun_Buttstock"}, {"Shotgun Trigger", "Shotgun_Trigger"}, {"Spark Plug", "SparkPlug"},
        {"Special Key", "SPKey"}, {"Teddy", "Teddy"}, {"Watermelon", "Melon"}, {"Weapon Key", "WPKey"}, {"Wheel Crank", "WheelCrank"}, {"Winch Handle", "Winch"}, {"Wooden Stick", "WoodenStick"}, {"Wrench", "Wrench"}, {"Book", "Book"},
        {"Extra Electric Baton", "ElectricBaton"}, {"Extra Electric Coil Key", "CabinetKey"}, {"Extra Robo Data Contrainer", "RoboData"}, {"Extra Stabilizer Fuse", "Fuse"}, {"Spider Meat", "Meat"}, {"Main_Hammer", "Hammer"}, {"Screwdriver", "Screwdriver"}, {"Crossbow", "H_CR"}};
    for (auto& n : names) { int i = ItemOfObject(n.first); CHECK(i >= 0 && !strcmp(kGameItems[i].key, n.second)); if (i < 0 || strcmp(kGameItems[i].key, n.second)) printf("   %s -> %s\n", n.first, i < 0 ? "?" : kGameItems[i].key); }
    CHECK(ItemOfObject("House Walls") == -1 && ItemOfObject("") == -1 && ItemOfObject("Main") == -1 && ItemOfKey("нет") == -1);
    // ---- text
    guide::Route r; r.name = "Дверь"; r.steps = {{SK_Item, "Hammer", "в шкафу", {}}, {SK_Place, "", "Сейф", {1.5f, -2, 3.25f}}, {SK_Note, "", "Открыть", {}}, {SK_Item, "Code", "", {}}};
    auto q = RoutesParse(RouteText(r) + RouteText(guide::Template(1))); CHECK(q.size() == 2 && q[0].steps.size() == 4 && RouteText(q[0]) == RouteText(r) && q[0].steps[1].p.z == 3.25f && q[1].name == "Машина");
    for (int i = 0; i < TemplateCount(); ++i) { auto x = guide::Template(i); CHECK(!x.steps.empty()); for (auto& s : x.steps) CHECK(ItemOfKey(s.item) >= 0 && StepName(s) != s.item); }
    CHECK(RoutesParse("").empty() && RoutesParse("item Hammer\nnote x").empty() && RoutesParse("route\r\nitem Нет\nplace 1 2\nplace nan 0 0 a\nplace 1e9 0 0\nnote\nmusor\n\xff\xfe").size() == 1 && RoutesParse("route\nplace nan 0 0 a\nplace 1 2")[0].steps.empty());
    { std::string big; for (int i = 0; i < 100; ++i) { big += "route r\n"; for (int k = 0; k < 100; ++k) big += "note текст\n"; } auto b = RoutesParse(big); CHECK((int)b.size() == kMaxRoutes && (int)b[0].steps.size() == kMaxSteps); }
    CHECK(Clean("  a\nb\t ", 50) == "a b" && Clean("Привет", 5) == "Пр" && Clean("Привет", 6) == "При" && Clean("я", 1).empty() && Clean("я", 2) == "я");
    srand(3); for (int i = 0; i < 4000; ++i) { std::string s = "route a\nitem Hammer x\nplace 1 2 3 y\n"; for (int k = 0; k < 6; ++k) s[rand() % s.size()] = (char)rand(); for (auto& x : RoutesParse(s)) { auto again = RoutesParse(RouteText(x)); CHECK(again.size() == 1 && again[0].steps.size() == x.steps.size()); } }
    // ---- the short way: a permutation, never longer than the order of the input
    for (int i = 0; i < 300; ++i) {
        std::vector<P3> at; for (int k = rand() % 25; k-- > 0;) at.push_back({Rnd(-20, 20), 3.f * (rand() % 3), Rnd(-20, 20)});
        auto o = ShortWay({0, 0, 0}, at); auto s = o; std::sort(s.begin(), s.end()); bool ok = o.size() == at.size(); for (size_t k = 0; ok && k < s.size(); ++k) ok = s[k] == (int)k; CHECK(ok);
        auto len = [&](auto idx) { P3 p{}; float d = 0; for (size_t k = 0; k < at.size(); ++k) { P3 n = at[idx(k)]; d += std::hypot(p.x - n.x, p.z - n.z) + 4 * std::fabs(p.y - n.y); p = n; } return d; };
        CHECK(len([&](size_t k) { return o[k]; }) <= len([](size_t k) { return (int)k; }) + 0.05f);
    }
    { auto o = ShortWay({0, 0, 0}, {{9, 0, 0}, {3, 0, 0}, {6, 0, 0}}); CHECK(o == std::vector<int>({1, 2, 0})); }
    // ---- walking
    const int H = ItemOfKey("Hammer"), C = ItemOfKey("Code"), K = ItemOfKey("MasterKey"); Rules u;
    guide::Walk w; w.Set(r, false);
    CHECK(w.Step(-1, {}, true, u) == 0 && w.Step(H, {}, true, u) == 1 && w.cur == 1 && w.Step(H, {1.5f, -2, 9}, true, u) == 0);
    CHECK(w.Step(-1, {1.5f, -2, 4}, false, u) == 0 && w.Step(-1, {1.5f, -2, 4}, true, u) == 1 && w.cur == 2 && w.Step(C, {}, true, u) == 0);      // the note waits; the code is taken early
    w.Jump(3); CHECK(w.cur == 3); CHECK(w.Step(-1, {}, true, u) == 0 && w.Step(C, {}, true, u) == 1 && !w.Now()); CHECK(w.Step(H, {}, true, u) == 0);
    w.Jump(99); CHECK(w.cur == 4); w.Jump(-5); CHECK(w.cur == 0);
    guide::Route two; for (auto k : {"Hammer", "Code", "Hammer", "Hammer", "MasterKey"}) two.steps.push_back({SK_Item, k, "", {}});
    w.Set(two, false); w.Step(K, {}, true, u); CHECK(w.cur == 0); w.Step(H, {}, true, u); w.Step(C, {}, true, u); CHECK(w.cur == 2); w.Step(C, {}, true, u); w.Step(H, {}, true, u); CHECK(w.cur == 3); w.Step(H, {}, true, u); CHECK(w.cur == 3);   // the same item twice: taken twice
    w.Step(-1, {}, true, u); w.Step(H, {}, true, u); CHECK(w.cur == 5);                       // the key taken at the start counts now
    u.early = false; w.Set(two, false); w.Step(C, {}, true, u); w.Step(H, {}, true, u); CHECK(w.cur == 1); w.Step(-1, {}, true, u); CHECK(w.cur == 1); w.Step(C, {}, true, u); CHECK(w.cur == 2);
    u.automatic = false; w.Set(two, false); CHECK(w.Step(H, {}, true, u) == 0);
    u = {}; w.Set(r, false); w.Jump(1); CHECK(w.Step(-1, r.steps[1].p, true, u) == 0 && w.Step(-1, {9, 9, 9}, true, u) == 0 && w.Step(-1, r.steps[1].p, true, u) == 1);     // chosen by hand while standing there
    w.Set(r, true); CHECK(w.cur == 2); guide::Route small; small.steps = {r.steps[0]}; w.Set(small, true); CHECK(w.cur == 1);
}

static Obj hero, foe2, agent2, box, box2;
static void GStep(float dt, int n = 1) {
    LARGE_INTEGER f, q; QueryPerformanceFrequency(&f);
    for (int i = 0; i < n; ++i) { ++g_frame; g_cam.pos = hero.pos; wr::Moved(Raw(&hero)); wr::tick = GetTickCount64() - (unsigned long long)(dt * 1000); wr::Tick(dt); QueryPerformanceCounter(&q); gd::tick = q.QuadPart - (long long)(dt * f.QuadPart); gd::Tick(); }
}
static guide::Target Goal() { return guide::g_guide.target; }
static void GuideGame() {
    g_npcs.clear(); g_items.clear(); g_keys['Z'] = false; g_menuOpen = false; g_ts = 1; g_half = 1; body.enabled = true; pvp::on = false; wr::brain.Set({});
    g_inGame = false; g_playerH = 0; wr::Tick(0.05f); gd::Tick(); CHECK(!guide::g_guide.live);
    il2::At<Obj*>(Raw(&hero), off_cc) = &body; hero.pos = {0, 1, 0}; g_playerO = &hero; g_status = &status_; il2::At<bool>(Raw(&status_), off_killed) = false; g_playerH = il2::GcNew(Raw(&hero)); g_inGame = true; g_scene = 7;
    g_npcs.push_back({il2::GcNew(Raw(&foe2)), il2::GcNew(Raw(&agent2)), 0, {}, 0, "Гренни", 0}); foe2.pos = {40, 0, 0};
    g_cfg = Config(); gd::kit = {}; g_inHand = -1; g_gives = g_games = 0;
    const int H = guide::ItemOfKey("Hammer"), C = guide::ItemOfKey("Code");
    // ---- speed: 3 m/s, a teleport is not a speed, a standing player has none
    GStep(0.05f, 5); for (int i = 0; i < 40; ++i) { hero.pos.x += 0.15f; GStep(0.05f); } CHECK(std::fabs(guide::g_guide.speed - 3) < 0.2f && guide::g_guide.top < 3.3f);
    hero.pos.x += 50; GStep(0.05f); CHECK(guide::g_guide.top < 3.3f); GStep(0.05f, 20); CHECK(guide::g_guide.speed == 0); gd::Do(GA_TopSpeed, 0, ""); GStep(0.05f); CHECK(guide::g_guide.top == 0);
    // ---- search: nothing is collected until it is needed
    box.pos = {60, 1, 3}; box2.pos = {70, 4.5f, 0}; g_items.push_back({il2::GcNew(Raw(&box)), il2::GcNew(Raw(&box)), "Hammer", IT_Tool}); g_items.push_back({il2::GcNew(Raw(&box2)), il2::GcNew(Raw(&box2)), "Strange Thing", IT_Other});
    GStep(0.05f, 10); CHECK(gd::things.empty() && !g_needItems && !Goal().has);
    g_menuOpen = true; g_cfg.tab = kTabFindId; GStep(0.05f, 10); CHECK(g_needItems && guide::g_guide.things.size() == 2 && guide::g_guide.things[0].item == H && guide::g_guide.things[1].item == -1); g_menuOpen = false;
    gd::Do(GA_Find, H, ""); GStep(0.05f, 6); auto t = Goal(); CHECK(t.has && t.manual && t.name == "Молоток" && t.front && std::fabs(t.dist - world::Dist(wr::me, {60, 1, 3})) < 0.01f && t.sx < 0.5f && t.sy > 0 && t.sy < 1 && t.rz > 0 && t.rx < 0);
    hero.pos.x = 65; GStep(0.05f, 3); CHECK(!Goal().front && Goal().rz < 0);                         // behind the back
    box.active = false; GStep(0.05f, 8); CHECK(!Goal().has && Goal().missing); box.active = true; GStep(0.05f, 8); CHECK(Goal().has);
    int say = g_toasts; g_inHand = H; GStep(0.05f, 8); CHECK(!gd::Finding() && !Goal().has && g_toasts == say + 1);
    gd::Do(GA_Find, -1, "Strange Thing"); GStep(0.05f, 8); CHECK(Goal().has && Goal().dy > 2); box2.pos = {65.5f, 0.5f, 0}; GStep(0.05f, 8); CHECK(!gd::Finding());
    gd::Do(GA_Find, C, ""); GStep(0.05f, 8); CHECK(Goal().missing); gd::Do(GA_FindOff, -1, ""); GStep(0.05f, 8); CHECK(!Goal().missing && !g_needItems);
    // ---- a route goes on by itself
    guide::Route r; r.name = "т"; r.steps = {{guide::SK_Item, "Hammer", "", {}}, {guide::SK_Place, "", "Дверь", {80, 0, 0}}, {guide::SK_Note, "", "Открыть", {}}};
    g_inHand = -1; GStep(0.05f, 8); gd::walk.Set(r, false); GStep(0.05f, 8); CHECK(guide::g_guide.cur == 0 && Goal().has && Goal().name == "Молоток");
    g_inHand = H; GStep(0.05f, 8); CHECK(guide::g_guide.cur == 1 && Goal().name == "Дверь" && Goal().has && !g_needItems); hero.pos.x = 79; GStep(0.05f, 8); CHECK(guide::g_guide.cur == 2 && !Goal().has && Goal().name == "Открыть");
    gd::Do(GA_Next, -1, ""); GStep(0.05f, 2); CHECK(guide::g_guide.cur == 3 && Goal().name.empty()); gd::Do(GA_Prev, -1, ""); gd::Do(GA_Prev, -1, ""); GStep(0.05f, 2); CHECK(guide::g_guide.cur == 1);
    g_cfg.routeOn = false; GStep(0.05f, 8); CHECK(Goal().name.empty()); g_cfg.routeOn = true; gd::walk.Set({}, false);
    // ---- moments
    int mv = g_moves; gd::Do(GA_MomentLoad, 0, ""); CHECK(g_moves == mv); foe2.pos = agent2.pos = {90, 0, 0}; g_inHand = C; GStep(0.05f, 3); gd::Do(GA_MomentSave, 0, ""); P3 at = wr::me; GStep(0.05f); CHECK(guide::g_guide.moment[0] && guide::g_guide.momentItem[0] == C && !guide::g_guide.moment[1]);
    hero.pos.x = 10; agent2.pos = {0, 0, 0}; g_inHand = -1; GStep(0.05f, 3); gd::Do(GA_MomentLoad, 0, ""); CHECK(world::Dist(wr::me, at) < 0.05f && agent2.pos.x == 90 && g_inHand == C && g_gives == 1 && g_badMove == 0);
    g_cfg.momentFoes = g_cfg.momentItem = false; agent2.pos.x = 1; g_inHand = -1; gd::Do(GA_MomentLoad, 0, ""); CHECK(agent2.pos.x == 1 && g_gives == 1); g_cfg.momentFoes = g_cfg.momentItem = true;
    body.enabled = false; GStep(0.05f); mv = g_moves; gd::Do(GA_MomentLoad, 0, ""); gd::Do(GA_MomentSave, 1, ""); CHECK(g_moves == mv && !gd::moments[1].has); body.enabled = true;     // in a hiding place
    // ---- caught: nothing, the moment, a restart
    auto caught = [&] { il2::At<bool>(Raw(&status_), off_killed) = true; GStep(0.05f, 30); il2::At<bool>(Raw(&status_), off_killed) = false; hero.pos = {5, 1, 5}; GStep(0.05f, 30); };
    caught(); CHECK(std::fabs(hero.pos.x - 5) < 0.01f && g_games == 0); g_cfg.caughtAct = 2; caught(); CHECK(world::Dist(wr::me, at) < 0.05f && g_games == 0); g_cfg.caughtAct = 1; caught(); CHECK(g_games == 1 && g_game == BA_Restart);
    pvp::on = true; caught(); CHECK(g_games == 1); pvp::on = false; g_cfg.caughtAct = 0;
    // ---- the start of a run: once, after the player got up; each day only if asked
    wr::Do(WA_Mark, 0, 0, 0, "Старт"); P3 mark = wr::map.marks.back().p; gd::kit = {true, false, H, "Старт"}; g_gives = 0; GStep(0.05f, 20); CHECK(g_gives == 0);
    auto again = [&] { g_inGame = false; GStep(0.05f); CHECK(!guide::g_guide.live); g_inGame = true; body.enabled = false; hero.pos = {1, 1, 1}; GStep(0.05f, 30); CHECK(g_gives == 0); body.enabled = true; GStep(0.05f, 30); };
    again(); CHECK(g_gives == 1 && g_inHand == H && world::Dist(wr::me, mark) < 0.05f); GStep(0.05f, 40); CHECK(g_gives == 1); caught(); CHECK(g_gives == 1); gd::kit.day = true; caught(); CHECK(g_gives == 2);
    g_gives = 0; gd::kit.mark = "нет такой"; again(); CHECK(g_gives == 1 && std::fabs(hero.pos.x - 1) < 0.01f); g_gives = 0; pvp::on = true; again(); CHECK(g_gives == 0); pvp::on = false;
    g_scene = 8; g_inGame = false; GStep(0.05f); g_inGame = true; GStep(0.05f, 5); mv = g_moves; gd::Do(GA_MomentLoad, 0, ""); CHECK(g_moves == mv && !guide::g_guide.moment[0]);        // another level
    // ---- anything in any order
    srand(11); int live = g_live;
    for (int i = 0; i < 20000; ++i) {
        hero.pos = hero.pos + V3{Rnd(-0.3f, 0.3f), Rnd(-0.02f, 0.02f), Rnd(-0.3f, 0.3f)};
        if (rand() % 40 == 0) body.enabled = rand() % 4; if (rand() % 80 == 0) g_inGame = rand() % 5; if (rand() % 90 == 0) il2::At<bool>(Raw(&status_), off_killed) = rand() % 4 == 0; if (rand() % 50 == 0) g_ts = rand() % 4 ? 1.f : 0.f;
        if (rand() % 20 == 0) gd::Do(rand() % 9, rand() % 60 - 2, rand() % 2 ? "Strange Thing" : ""); if (rand() % 60 == 0) { g_menuOpen = rand() % 2; g_cfg.tab = rand() % 25; g_cfg.caughtAct = rand() % 3; g_cfg.momentSlot = rand() % 3; }
        if (rand() % 90 == 0) { guide::Route q; for (int k = rand() % 6; k-- > 0;) q.steps.push_back({rand() % 3, kGameItems[rand() % kGameItemCount].key, "", {Rnd(-5, 5), 0, Rnd(-5, 5)}}); gd::walk.Set(q, rand() % 2); }
        if (rand() % 15 == 0) g_inHand = rand() % (kGameItemCount + 1) - 1; if (rand() % 30 == 0) box.active = rand() % 2; if (rand() % 300 == 0) { box2.alive = rand() % 2 ? &box2 : nullptr; }
        bool was = body.enabled; GStep(0.03f); if (body.enabled != was || !(std::fabs(hero.pos.x) < 1e4f)) { ++g_failed; printf("FAIL: guide step %d\n", i); break; }
    }
    CHECK(g_live <= live + 2 && g_badMove == 0);
}

#include "nav_test.inl"
#include "timer_test.inl"

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) return 1;
    g_baseDir = std::string(argv[1]) + "\\";
    Logic();
    Game();
    GuideLogic();
    GuideGame();
    NavLogic();
    NavGame();
    TimerLogic();
    TimerGame();
    printf("world: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
