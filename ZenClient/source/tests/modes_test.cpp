// Rules of the game modes and the items without the game: the real features_pvp.inl and features_items.inl run against a small imitation of the level.
// The imitation follows what the game's methods do (death, new day, return of the enemies); it says nothing about
// how the real level behaves.
//   g++ -O1 -std=c++20 -DNOMINMAX -DUNICODE -Isrc -static tests/modes_test.cpp src/state.cpp src/log.cpp src/nav.cpp src/guide.cpp src/world.cpp -luser32 -lole32 -lshell32 -lcomdlg32 -o modes_test.exe
#include "../src/il2cpp.hpp"
#include "../src/unity.hpp"
#include "../src/state.hpp"
#include "../src/log.hpp"
#define steam steam_fake                      // the Steam of the test: a wire to the other player
#include "../src/steam.hpp"
#include "../src/features.hpp"
#include "../src/version.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <climits>
#include <unordered_map>
using U::V3;

// ---------------------------------------------------------------- the runtime
struct Obj { Il2CppObject o{}; void* alive = this; char data[16384] = {}; std::string name; Obj* go = nullptr; bool active = true; V3 pos{0, 0, 0}; std::vector<Obj*> parts;
    Obj* parent = nullptr; std::vector<Obj*> kids; bool enabled = true; int layer = 0; bool scene = false, joined = false, drawn = true; V3 seen{0, 0, 0}; };      // scene: a node of the level; joined: drawn as a part of a joined mesh, seen: where
static Obj* Of(void* p) { return reinterpret_cast<Obj*>(p); }
static Il2CppObject* Raw(Obj* o) { return reinterpret_cast<Il2CppObject*>(o); }
static std::map<std::string, int> g_off;
static int Off(const std::string& n) { auto it = g_off.find(n); return it != g_off.end() ? it->second : g_off[n] = 0x20 + (int)g_off.size() * 16; }
template <typename T> static T& F(Obj* o, const char* n) { return il2::At<T>(o, Off(n)); }
static std::set<std::string> g_names;
static const char* Keep(const std::string& s) { return g_names.insert(s).first->c_str(); }
static std::vector<Il2CppObject*> g_handles{nullptr};
static std::map<std::string, int> g_calls;
static std::function<void(const std::string&, Obj*)> g_invoke; static Obj* g_tagged = nullptr;
static void** g_args = nullptr;

namespace il2 {
void* Class(const char*, const char*, const char* n) { return (void*)Keep(n); }
int FieldOffset(void*, const char* n) { return Off(n); }
const MethodInfo* Method(void* k, const char* n, int) { static std::map<std::string, MethodInfo> m; std::string key = std::string((const char*)k) + "." + n; MethodInfo& i = m[key]; i.name = Keep(key); i.methodPointer = (void*)Keep(key + "/0"); return &i; }
void* Fn(void* k, const char* n, int argc) { return (void*)Keep(std::string((const char*)k) + "." + n + "/" + std::to_string(argc)); }
extern Obj* g_material; Obj* g_material = nullptr;
Il2CppObject* Invoke(const MethodInfo* m, void* o, void** args, bool* ok) { g_args = args; if (ok) *ok = true; ++g_calls[m->name]; if (strstr(m->name, "get_sharedMaterial")) return Raw(g_material); if (strstr(m->name, "FindWithTag")) return g_tagged ? Raw(g_tagged) : nullptr; if (g_invoke) g_invoke(m->name, Of(o)); return nullptr; }
void* Unbox(Il2CppObject* o) { return o; }
uint32_t GcNew(Il2CppObject* o) { g_handles.push_back(o); return (uint32_t)g_handles.size() - 1; }
Il2CppObject* GcGet(uint32_t h) { return g_handles[h]; }
void GcFree(uint32_t h) { if (h) g_handles[h] = nullptr; }
Il2CppString* Str(const char* s) { static std::vector<char> b; size_t n = strlen(s); b.assign(sizeof(Il2CppString) + n * 2, 0); auto* r = reinterpret_cast<Il2CppString*>(b.data()); r->length = (int)n; for (size_t i = 0; i < n; ++i) r->chars[i] = (unsigned char)s[i]; return r; }
void* ResolveICall(const char* n);
bool MethodReturnsVoid(const MethodInfo*) { return true; }
std::string ToUtf8(Il2CppString* s) { std::string r; if (s) for (int i = 0; i < s->length; ++i) r += (char)s->chars[i]; return r; }
bool HasArrays() { return true; }
Il2CppArray* ArrayNew(void*, size_t n) { static std::vector<uint64_t> keep[4]; static int k = 0; auto& b = keep[k++ % 4]; b.assign((sizeof(Il2CppArray) + n * 12) / 8 + 2, 0); auto* a = reinterpret_cast<Il2CppArray*>(b.data()); a->max_length = n; return a; }
Il2CppObject* TypeObject(void* k) { return (Il2CppObject*)k; }
const char* ObjClassName(Il2CppObject* o) { return *(const char**)o; }
int g_made = 0;
Il2CppObject* New(void* k) { Obj* o = new Obj; o->name = (const char*)k; ++g_made; return Raw(o); }
}
struct Arr { Il2CppArray* a; std::vector<char> b; Arr(const std::vector<Obj*>& v) : b(sizeof(Il2CppArray) + v.size() * 8) { a = reinterpret_cast<Il2CppArray*>(b.data()); a->max_length = v.size(); for (size_t i = 0; i < v.size(); ++i) a->items[i] = v[i]; } };
static Il2CppArray* Array(const std::vector<Obj*>& v) { static Arr keep[8] = {Arr({}), Arr({}), Arr({}), Arr({}), Arr({}), Arr({}), Arr({}), Arr({})}; static int n = 0; Arr& k = keep[n++ % 8]; k = Arr(v); k.a = reinterpret_cast<Il2CppArray*>(k.b.data()); return k.a; }

// ---------------------------------------------------------------- the level
static int g_scene = 0, g_frame = 0;
struct Level { Obj ps, ec, pick, days, player, hand, drop, gun, rat, go[2], ai[2], text[2]; float dayT = -1; bool dead = false; };
static Level* L = nullptr;
static Obj g_cam; static std::vector<Obj*> g_items;
static bool OnTree(Obj* o) { for (; o; o = o->parent) if (!o->active) return false; return true; }
static void MoveTree(Obj* o, V3 d) { o->pos = o->pos + d; for (Obj* k : o->kids) MoveTree(k, d); }
static void Tree(Obj* o, std::vector<Obj*>& v) { v.push_back(o); for (Obj* k : o->kids) Tree(k, v); }
// for coop_test.inl
static std::map<std::string, std::vector<Obj*>> g_world; static std::map<std::string, void*> g_detour; static std::vector<Obj*> g_made_things; static bool g_generic = false, g_wall = false, g_canPause = false;
static Il2CppObject* MakeOne(Il2CppObject* w, V3* p, void*) { Obj* o = new Obj; o->name = Of(w)->name + "(Clone)"; o->layer = Of(w)->layer; o->pos = *p; for (Obj* c : Of(w)->parts) { Obj* n = new Obj; n->name = c->name; n->go = o; o->parts.push_back(n); } g_made_things.push_back(o); g_world["Collider"].push_back(o); return Raw(o); }
static bool RayAny(int*, V3*, float, int, int) { return g_wall; }
static bool HasProp(Il2CppObject*, int) { return true; } static int PropId(Il2CppString*) { return 5; } static void CopyMat(Il2CppObject*, Il2CppObject*) {} static void SetCol(Il2CppObject*, int, void*) {} static void SetTex(Il2CppObject*, int, Il2CppObject*) {} static void KeyWord(Il2CppObject*, Il2CppString*) {}
namespace il2 { void* ResolveICall(const char* n) {
    if (!g_generic) return nullptr;
    const std::string s = n; auto has = [&](const char* p) { return s.find(p) != std::string::npos; };
    return has("InstantiateSingle") ? (void*)&MakeOne : has("RaycastTest") ? (void*)&RayAny : has("CreateWithMaterial") ? (void*)&CopyMat : has("HasProperty") ? (void*)&HasProp : has("SetColorImpl") ? (void*)&SetCol : has("SetTextureImpl") ? (void*)&SetTex : has("EnableKeyword") ? (void*)&KeyWord : has("PropertyToID") ? (void*)&PropId : has("::Random") || has("Random::") || has("Animation::") ? (void*)Keep(s) : nullptr; } }
namespace U {
int ActiveSceneIndex() { return g_scene; }
int FrameCount() { return g_frame; }
Il2CppObject* TransformOf(Il2CppObject* o) { return o; }
Il2CppObject* GameObjectOf(Il2CppObject* o) { return Of(o)->go ? Raw(Of(o)->go) : o; }
V3 Pos(Il2CppObject* o) { return (Of(o)->go ? Of(o)->go : Of(o))->pos; }
Il2CppObject* MainCamera() { return Raw(&g_cam); }
std::string Name(Il2CppObject* o) { return Of(o)->name; }
bool ActiveSelf(Il2CppObject* o) { return o && Of(o)->active; }
bool ActiveInHierarchy(Il2CppObject* o) { return o && OnTree(Of(o)); }
Il2CppObject* Parent(Il2CppObject* o) { return Of(o)->parent ? Raw(Of(o)->parent) : nullptr; }
int PrefGetInt(const char* k, int d) { return !strcmp(k, "EL") ? 1 : !strcmp(k, "CURVERSION") ? 0 : d; }
bool ColliderIsTrigger(Il2CppObject*) { return false; }
bool ColliderEnabled(Il2CppObject*) { return true; }
void SetColliderEnabled(Il2CppObject*, bool) {}
Bounds ColliderBounds(Il2CppObject* o) { const V3 p = Of(o)->pos; return {{p.x + 0.1f, p.y + 0.3f, p.z}, {0.2f, 0.15f, 0.25f}}; }      // the middle is not where the object is
Bounds RendererBounds(Il2CppObject* o) { return {Of(o)->seen, {1, 1, 1}}; }
void SetActive(Il2CppObject* o, bool on) { if (o) Of(o)->active = on; }
void SetTextOf(Il2CppObject* o, const char* s) { Of(o)->name = s; }
Il2CppArray* ComponentsIn(Il2CppObject* go, void* k, bool deep, bool) { std::vector<Obj*> v; const std::string kn = (const char*)k;
    if (go && Of(go)->scene) { std::vector<Obj*> t; if (deep) Tree(Of(go), t); else t = {Of(go)}; for (Obj* o : t) if (kn == "Transform" || (kn == "Collider" && !o->joined) || (kn == "Renderer" && o->joined)) v.push_back(o); return Array(v); }
    if (go) for (Obj* p : Of(go)->parts) if (p->name == (const char*)k) v.push_back(p); return Array(v); }
Classes C;
static Obj g_mat;
void SetPos(Il2CppObject* o, V3 p) { if (o) { Obj* q = Of(o)->go ? Of(o)->go : Of(o); MoveTree(q, p - q->pos); } }
Il2CppObject* AnyTransform(Il2CppObject* o) { return il2::Alive(o) ? o : nullptr; }
bool Enabled(Il2CppObject* o) { return Of(o)->enabled; }
void SetEnabled(Il2CppObject* o, bool on) { Of(o)->enabled = on; }
int Layer(Il2CppObject* o) { return Of(o)->layer; }
int NameToLayer(const char*) { return 11; }
static std::string g_absent; bool PrefHasKey(const char* k) { return g_absent != k; }
V3 Forward(Il2CppObject*) { return {0, 0, 1}; }
float TimeScale() { return 1; }
static int g_warps = 0;
void AgentWarp(Il2CppObject* o, V3 p) { SetPos(o, p); ++g_warps; }
bool HasFloor() { return true; }
static bool g_noFloor = false;
bool FloorAt(V3 p, float, V3& h) { h = p; return !g_noFloor; }
void ButtonClick(Il2CppObject*) { ++g_calls["click"]; }
Il2CppArray* FindAll(void* k) { return Array(g_world[(const char*)k]); }
Il2CppArray* FindObjectsOfType(void* k) {
    if (k == C.Renderer) { static Obj r; return Array({&r}); }
    std::string n = (const char*)k; if (!L) return Array({});
    if (auto it = g_world.find(n); g_generic && it != g_world.end()) { std::vector<Obj*> v; for (Obj* o : it->second) if (o->alive && o->active) v.push_back(o); return Array(v); }
    if (n == "PlayerStatus") return Array({&L->ps});
    if (n == "RatEnemy") return Array({&L->rat});
    if (n == "AI_Granny") return Array({&L->ai[0]});
    return Array({});
}
}

// ---------------------------------------------------------------- the rest of the client
static bool g_keys[256];
void Toast(const std::string&, int, int) { ++g_calls["toast"]; }
namespace {
const char* GAME = "Assembly-CSharp.dll";
using UpdateFn = void (*)(Il2CppObject*, const MethodInfo*);
void *k_MainMenu, *k_PlayerStatus;
int off_killed = -1, off_curDay = -1, off_extraDay = -1; uint32_t g_playerH = 0;
uint32_t g_mainMenuH = 0;
unsigned g_autoMask = 0;
bool God() { return g_cfg.god; }
bool Invis() { return g_cfg.invisible; }
bool Frozen() { return g_cfg.freezeEnemies; }
bool Fast() { return g_cfg.speed; }
bool g_inMenu = false, g_inGame = false;
struct NpcClass { void* klass; const char* label; int type; };
std::vector<NpcClass> g_npcClasses;
bool Key(int vk) { return g_keys[vk]; }
bool GameFocused() { return true; }
namespace pz { bool shown = false, leaving = false, again = false; int lastFrame = 0; uint32_t selfH = 0; std::vector<std::function<void()>> after; int done = -1; void Do(int a) { done = a; } }
bool g_modeGod = false, g_modeInvis = false, g_modeFreeze = false; float g_modeSpeed = 1.f;
bool Helped() { return g_cfg.god || g_cfg.invisible || g_cfg.freezeEnemies || g_cfg.fly || g_cfg.noclip || g_cfg.speed || g_cfg.timeOn || g_autoMask; }
struct Color { float r, g, b, a; }; struct Quat { float x, y, z, w; };
int g_gone = 0;
namespace fb {
void Destroy(Il2CppObject* o, float) { ++g_gone; Of(o)->alive = nullptr; }
void (*destroy)(Il2CppObject*, float) = nullptr;
void CreateGo(Il2CppObject* o, Il2CppString*) { Of(o)->pos = V3{0, 0, 0}; } void (*createGo)(Il2CppObject*, Il2CppString*) = &CreateGo;
Il2CppObject* AddComp(Il2CppObject* go, Il2CppObject* k) { Obj* c = new Obj; c->name = (const char*)k; c->go = Of(go); Of(go)->parts.push_back(c); return Raw(c); } Il2CppObject* (*addComp)(Il2CppObject*, Il2CppObject*) = &AddComp;
void L1(Il2CppObject*, int) {} void L2(Il2CppObject*, float) {} void L3(Il2CppObject*, Color*) {} void L4(Il2CppObject*, Quat*) {} void E1(int) {} void E2(Color*) {} void E3(float) {} bool E4() { return false; } void E5(bool) {}
void (*lightType)(Il2CppObject*, int) = &L1, (*lightShadows)(Il2CppObject*, int) = &L1, (*lightRenderMode)(Il2CppObject*, int) = &L1, (*lightCulling)(Il2CppObject*, int) = &L1; void (*lightIntensity)(Il2CppObject*, float) = &L2;
void (*lightColor)(Il2CppObject*, Color*) = &L3; void (*trSetRot)(Il2CppObject*, Quat*) = &L4; void (*setAmbMode)(int) = &E1; void (*setAmb)(Color*) = &E2; void (*setAmbInt)(float) = &E3; bool (*getFog)() = &E4; void (*setFog)(bool) = &E5;
void* kLight = (void*)"Light"; bool ok = true;
int E6() { return 0; } void E7(Color* c) { *c = Color{0.2f, 0.2f, 0.2f, 1}; } float E8() { return 1; } int (*getAmbMode)() = &E6; void (*getAmb)(Color*) = &E7; float (*getAmbInt)() = &E8; void (*trGetRot)(Il2CppObject*, Quat*) = &L4;
template <typename T> void R(T& f, const char* n) { f = reinterpret_cast<T>(il2::ResolveICall(n)); }
}
namespace wr {
world::P3 me{1, 12, 1}; float yaw = 0; bool away = false; int floorRev = 0, places = 0;
struct { void Clear() {} } hist; struct { void Jumped() {} } runs;
world::P3 To(V3 v) { return {v.x, v.y, v.z}; }
bool Control() { return L && !F<bool>(&L->ps, "Killed") && !F<bool>(&L->ps, "IsJumpscared"); }
void Place(world::P3 p) { me = p; ++places; }
Il2CppObject* Body(Il2CppObject*) { static Obj b; return Raw(&b); }
}

// the originals the detours call
int PrefReal1(Il2CppString*, const MethodInfo*) { return 77; }
int PrefReal2(Il2CppString*, int d, const MethodInfo*) { return d; }
int g_sets = 0;
void PrefSet(Il2CppString*, int, const MethodInfo*) { ++g_sets; }
void Nothing(Il2CppObject*, const MethodInfo*) {}
void SleepReal(Il2CppObject*, int, const MethodInfo*) { ++g_calls["sleep"]; }
void FoeDies(int i) { F<bool>(&L->ec, i ? "GrandpaKilled" : "GrannyKilled") = true; F<float>(&L->ec, i ? "MaxTimerRecoverGrandpa" : "MaxTimerRecoverGranny") = 60; L->go[i].active = false; }
void GrannyDies(Il2CppObject*, const MethodInfo*) { FoeDies(0); }
void GrandpaDies(Il2CppObject*, const MethodInfo*) { FoeDies(1); }
void PlayerDies(Il2CppObject*, const MethodInfo*) { F<bool>(&L->ps, "Killed") = true; F<bool>(&L->ec, "GrandpaKilled") = F<bool>(&L->ec, "GrannyKilled") = false; L->dayT = 3; }
void SpeedByLevel(Il2CppObject* self, const MethodInfo*);
void GrandpaShoots(Il2CppObject*, const MethodInfo*);

template <typename T> bool Hook(void* target, void* detour, T** orig) {
    std::string n = (const char*)target;
    static const std::map<std::string, void*> real = {
        {"PlayerPrefs.GetInt/1", (void*)&PrefReal1}, {"PlayerPrefs.GetInt/2", (void*)&PrefReal2}, {"PlayerPrefs.SetInt/2", (void*)&PrefSet},
        {"EnemyController.GrannyDeathS/0", (void*)&GrannyDies}, {"EnemyController.GrandpaDeathS/0", (void*)&GrandpaDies}, {"EnemyController.GrandpaySleep/1", (void*)&SleepReal},
        {"AI_Granny.Start/0", (void*)&SpeedByLevel}, {"AI_Grandpa.Start/0", (void*)&SpeedByLevel}, {"Eyes_Granny.FixedUpdate/0", (void*)&Nothing},
        {"Eyes_Grandpa.FixedUpdate/0", (void*)&Nothing}, {"ShootLogic.Update/0", (void*)&GrandpaShoots}};
    auto it = real.find(n);
    if (g_generic) { g_detour[n] = detour; static void (*nothing)(Il2CppObject*, const MethodInfo*) = &Nothing; *orig = reinterpret_cast<T*>(nothing); return true; }
    if (it == real.end()) { printf("unexpected hook %s\n", n.c_str()); return false; }
    *orig = reinterpret_cast<T*>(it->second);
    return true;
}
#include "../src/modes.hpp"
namespace co { bool HostOnly(); void Refused(); bool Forced(Il2CppString*, int&); void Wrote(Il2CppString*, int); void Called(int, Il2CppObject*); }
#include "../src/features_pvp.inl"
#include "../src/items.hpp"
namespace ti { static int cheats = 0; void Cheat() { ++cheats; } }        // the timer has its own test
#include "../src/features_items.inl"
int g_itemLayer = -2, off_crouched = -1;

int Pref(const char* k) { return pvp::hk_GetInt1(il2::Str(k), nullptr); }
void SpeedByLevel(Il2CppObject* self, const MethodInfo*) { F<int>(Of(self), "testLevel") = Pref("Diff"); }
void GrandpaShoots(Il2CppObject*, const MethodInfo*) { pvp::hk_NormalDeath(Raw(&L->ps), nullptr); }

int g_checks = 0, g_failed = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { if (++g_failed < 60) printf("FAIL %d (mode %d): %s\n", __LINE__, pvp::mode, #x); } } while (0)

Level* NewLevel() {
    Level* l = new Level;
    auto put = [](Obj& o, const char* f, Obj* v) { F<Obj*>(&o, f) = v; };
    put(l->ps, "PickRay", &l->pick); put(l->ps, "EC", &l->ec); put(l->ps, "Days", &l->days);
    put(l->pick, "H_DSH", &l->hand); put(l->pick, "Drop1", &l->drop); l->hand.active = l->drop.active = false;
    for (int i = 0; i < 2; ++i) {
        put(l->ec, i ? "Grandpa" : "Granny", &l->go[i]); put(l->ec, i ? "GrandpaGoneText" : "GrannyGoneText", &l->text[i]);
        l->ai[i].name = i ? "AI_Grandpa" : "AI_Granny"; l->ai[i].go = &l->go[i]; l->go[i].parts = {&l->ai[i]}; l->go[i].pos = V3{0, 0, 3};
        put(l->ai[i], "Player", &l->player); F<float>(&l->ai[i], "DistanceJumpscare") = 1.5f;
    }
    put(l->ai[1], "Shotgun", &l->gun); l->gun.active = false;
    Obj* an = new Obj; an->name = "Animation"; l->hand.parts = {an};
    for (int i = 0; i < 2; ++i) {       // patrol points, places of return
        put(l->ai[i], "Agent", new Obj); F<Obj*>(&l->ai[i], "Agent")->go = &l->go[i];
        F<float>(&l->ai[i], "Walk_Speed") = 4; F<float>(&l->ai[i], "Run_Speed") = 8;
        auto* list = new uint64_t[8]{}; list[0] = (uint64_t)"List`1"; std::vector<Obj*> v; for (int k = 0; k < 12; ++k) { v.push_back(new Obj); v[k]->pos = V3{20.f + k * 6, 12.f + (k % 2) * 7, 5.f + i * 9}; }
        Arr* a = new Arr(v); a->a = reinterpret_cast<Il2CppArray*>(a->b.data()); list[2] = (uint64_t)a->a; list[3] = 12; F<uint64_t*>(&l->ai[i], "Waypoints") = list;
        for (int k = 0; k < 4; ++k) put(l->ec, (std::string("Pos") + char('1' + k) + (i ? "Grandpa" : "Granny")).c_str(), new Obj);
    }
    l->player.pos = V3{9, 0, 9};
    return l;
}
void Step(float sec) {
    for (float t = 0; t < sec; t += 0.05f) {
        ++g_frame; pz::lastFrame = g_frame;
        if (L) {
            for (int i = 0; i < 2; ++i) {       // EnemyController.Update
                bool& k = F<bool>(&L->ec, i ? "GrandpaKilled" : "GrannyKilled"); float& tm = F<float>(&L->ec, i ? "TimerGrandpaRecover" : "TimerGrannyRecover");
                if (!k) tm = 0; else if ((tm += 0.05f) >= F<float>(&L->ec, i ? "MaxTimerRecoverGrandpa" : "MaxTimerRecoverGranny")) { tm = 0; k = false; L->go[i].active = true; }
            }
            if (L->dayT > 0 && (L->dayT -= 0.05f) <= 0) {      // Days.StartNew
                F<bool>(&L->ps, "Killed") = F<bool>(&L->ps, "IsJumpscared") = false; L->hand.active = L->drop.active = false;
                for (int i = 0; i < 2; ++i) if (!F<bool>(&L->ec, i ? "GrandpaKilled" : "GrannyKilled")) L->go[i].active = true;
                pvp::DayStarted(Raw(&L->days));
            }
        }
        pvp::Tick(0.05f);
        if (!pz::after.empty()) { auto a = pz::after; pz::after.clear(); for (auto& f : a) f(); }
    }
}
void Play(int m) {      // from the main menu
    static Obj menu;
    if (L) L->ps.alive = nullptr;
    L = nullptr; g_scene = 0; g_inMenu = true; g_inGame = false; pz::selfH = 0; Step(0.2f);
    CHECK(!pvp::On());
    g_mainMenuH = il2::GcNew(Raw(&menu)); g_cfg.pvpMode = m;
    int n = g_calls["MainMenu.PlayLoad"]; pvp::Start(false); CHECK(g_calls["MainMenu.PlayLoad"] == n + 1 && pvp::On());
    Step(1);
    L = NewLevel(); g_scene = 1; g_inMenu = false; g_inGame = true; static Obj pause; pz::selfH = il2::GcNew(Raw(&pause));
    for (int i = 0; i < 2; ++i) if (i || Pref("Granny")) (i ? pvp::hk_AiStart<1> : pvp::hk_AiStart<0>)(Raw(&L->ai[i]), nullptr);
    if (!Pref("Granny")) L->go[0].active = false;
    Step(0.1f); pvp::DayStarted(Raw(&L->days)); Step(0.2f);
}
void Hit(int i) { (i ? pvp::hk_DeathS<1> : pvp::hk_DeathS<0>)(Raw(&L->ec), nullptr); Step(0.1f); }
void Kill(int i) { for (int n = 0; n < 100 && !F<bool>(&L->ec, i ? "GrandpaKilled" : "GrannyKilled"); ++n) Hit(i); }
void Shoot() { pvp::hk_ShootUpdate(nullptr, nullptr); Step(0.1f); }
void Caught() { F<bool>(&L->ps, "IsJumpscared") = true; L->dayT = 3; F<bool>(&L->ec, "GrannyKilled") = false; Step(0.1f); }
bool Dead(int i) { return F<bool>(&L->ec, i ? "GrandpaKilled" : "GrannyKilled"); }
int SpeedOf(int i) { return F<int>(&L->ai[i], "testLevel"); }
const PvpSnap& S() { return g_snap.pvp; }
} // namespace
// ---- the wire between the two players: A is the client that is tested, B the other one
static net::Id g_room = 0; static bool g_hostA = true, g_together = false; static std::deque<net::Packet> g_toA, g_toB; static std::deque<steam::Event> g_events;
struct FakeWire : net::Wire {
    net::Id me, other; std::deque<net::Packet>&in, &out; FakeWire(net::Id m, net::Id o, std::deque<net::Packet>& i, std::deque<net::Packet>& u) : me(m), other(o), in(i), out(u) {}
    bool In() const { return g_room && (me == 1 || g_together); }
    net::Id Me() const override { return me; }
    net::Id Host() const override { return !In() ? 0 : !g_together ? me : g_hostA ? 1 : 2; }
    std::vector<net::Id> Members() const override { if (!In()) return {}; if (!g_together) return {me}; return {1, 2}; }
    std::string NameOf(net::Id id) const override { return id == 1 ? "Me" : "Peer"; }
    void Send(net::Id, const std::string& d, bool) override { if (g_together) out.push_back({me, d}); }
    bool Take(net::Packet& p) override { if (in.empty()) return false; p = in.front(); in.pop_front(); return true; }
};
static FakeWire g_wireA(1, 2, g_toA, g_toB), g_wireB(2, 1, g_toB, g_toA);
namespace steam {
bool Attach(Finder, std::string&) { return true; } void* NextTarget() { return nullptr; } bool (*o_Next)(int, void*) = nullptr; bool hk_Next(int, void*) { return false; } void Tick(double) {} int State() { return net::SS_Ready; } std::string Why() { return ""; } std::string MyName() { return "Me"; }
bool Busy() { return false; } bool Create(int, int) { return true; } bool Join(Id) { return true; } void Leave() { g_room = 0; g_together = false; } Id Room() { return g_room; } bool Invite(Id) { return true; } bool InviteWindow() { return true; } bool Friends(std::vector<net::FriendView>& v, int) { v.clear(); return true; } int Size() { return 4; } std::shared_ptr<const net::Picture> PictureOf(Id) { return nullptr; }
bool Take(Event& e) { if (g_events.empty()) return false; e = g_events.front(); g_events.pop_front(); return true; } net::Wire& Line() { return g_wireA; }
}
namespace {
#include "coop_test.inl"
} // namespace

int main(int argc, char** argv) {
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    U::C.GameObject = il2::Class("", "", "GameObject"); U::C.Renderer = il2::Class("", "", "Renderer"); U::C.Transform = il2::Class("", "", "Transform"); U::C.Collider = il2::Class("", "", "Collider");
    k_MainMenu = il2::Class("", "", "MainMenu"); k_PlayerStatus = il2::Class("", "", "PlayerStatus");
    off_killed = Off("Killed"); off_curDay = Off("CurrentDay");
    g_npcClasses = {{il2::Class("", "", "AI_Granny"), "", 0}, {il2::Class("", "", "AI_Grandpa"), "", 1}, {il2::Class("", "", "RatEnemy"), "", 5}};
    pvp::o_NormalDeath = &PlayerDies;
    pvp::Init(); CHECK(pvp::ready);
    g_invoke = [](const std::string& n, Obj* o) {
        if (n == "AI_Granny.Start") pvp::hk_AiStart<0>(Raw(o), nullptr);
        if (n == "AI_Grandpa.Start") pvp::hk_AiStart<1>(Raw(o), nullptr);
    };
    CHECK(Pref("Grandpa") == 77 && Pref("Diff") == 77);                 // nothing is replaced outside the modes

    for (int m = 0; m < GM_Count; ++m) {        // what every mode has to do
        g_cfg = Config(); Play(m);
        CHECK(S().fight && S().mode == m && pvp::dayReady);
        CHECK(Pref("Diff") == 1 && Pref("Granny") == kGameModes[m].granny && Pref("Grandpa") == (kGameModes[m].gun ? 2 : 1) && Pref("Dark") == (m == GM_Fog ? 1 : 77) && Pref("Coins") == 77);
        int sets = g_sets; pvp::hk_SetInt(il2::Str("Diff"), 5, nullptr); CHECK(g_sets == sets); pvp::hk_SetInt(il2::Str("Coins"), 5, nullptr); CHECK(g_sets == sets + 1);
        CHECK(L->hand.active == kGameModes[m].gun && L->gun.active == kGameModes[m].gun && !L->rat.active);
        CHECK(L->go[0].active == (m == GM_Duo || m == GM_Survive) && L->go[1].active);
        CHECK((F<float>(&L->ai[1], "DistanceJumpscare") < 0) == kGameModes[m].gun);
        Step(6); CHECK(F<bool>(&L->ai[1], "IsWalking") && F<V3>(&L->ai[1], "CurrentTarget").x == 9);       // he looks for the player
        g_cfg.god = true; Shoot(); CHECK(!F<bool>(&L->ps, "Killed")); g_cfg.god = false;
        g_scene = 0; CHECK(Pref("Diff") == 77); g_scene = 1;                // the main menu reads the real settings
    }


    // ---- duel: health, score, respawn, a new day, the end, once more
    g_cfg = Config(); g_cfg.pvpRounds = 2; Play(GM_Duel);
    Hit(1); CHECK(!Dead(1) && S().foe[1].hp == 90 && S().hits == 1 && g_calls["AI_Grandpa.ChaseAction"] > 0);
    Shoot(); CHECK(S().hp == 66 && S().hurts == 1);
    Kill(1); CHECK(Dead(1) && S().mine == 1 && S().hp == 100 && S().foe[1].respawn > 3 && L->text[1].name.find("4 seconds") != std::string::npos);
    Step(4.5f); CHECK(!Dead(1) && S().foe[1].hp == 150 && L->go[1].active);
    Shoot(); Shoot(); Shoot(); CHECK(F<bool>(&L->ps, "Killed") && S().his == 1 && !S().over && S().hp == 0); Step(4); CHECK(S().hp == 100 && L->hand.active && S().foe[1].hp == 150);
    F<float>(&L->pick, "AmmoAmount") = 0; Step(0.3f); CHECK(S().ammo == 0); Step(2); CHECK(S().ammo == 2);
    L->hand.active = false; L->drop.active = true; Step(2); CHECK(!L->hand.active); L->drop.active = false; Step(1); CHECK(L->hand.active);     // another item, then the gun again
    L->go[1].pos = V3{0, 0, 40}; Hit(1); CHECK(std::fabs(S().foe[1].hp - 126) < 0.1f); L->go[1].pos = V3{0, 0, 3};
    int slept = g_calls["sleep"]; pvp::hk_Sleep(Raw(&L->ec), 1, nullptr); CHECK(g_calls["sleep"] == slept);
    Kill(1); CHECK(S().over && S().won && !S().record); Step(20); CHECK(Dead(1)); Shoot(); CHECK(!F<bool>(&L->ps, "Killed"));
    g_cfg.pvpMode = GM_Time; g_keys[VK_RETURN] = true; Step(0.2f); g_keys[VK_RETURN] = false; CHECK(pz::done == BA_Restart && pvp::mode == GM_Duel && pvp::phase == pvp::PH_Loading);
    { Level* old = L; L = NewLevel(); old->ps.alive = nullptr; Step(0.1f); pvp::DayStarted(Raw(&L->days)); Step(0.2f); CHECK(S().fight && S().mine == 0 && !S().over); }
    for (int i = 0; i < 2; ++i) { Shoot(); Shoot(); Shoot(); Step(4); } CHECK(S().over && !S().won && !L->go[1].active);
    g_keys[VK_BACK] = true; Step(0.2f); g_keys[VK_BACK] = false; CHECK(pz::done == BA_ToMenu);

    // ---- one shot
    g_cfg = Config(); Play(GM_OneShot); L->go[1].pos = V3{0, 0, 60}; Hit(1); CHECK(Dead(1) && S().mine == 1); Step(5); Shoot(); CHECK(F<bool>(&L->ps, "Killed") && S().his == 1);

    // ---- two on one: both give points, both return on their own
    g_cfg = Config(); Play(GM_Duo); Kill(0); CHECK(Dead(0) && !Dead(1) && S().mine == 1); Kill(1); CHECK(S().mine == 2); Step(5); CHECK(!Dead(0) && !Dead(1) && S().foe[0].hp == 150);
    Caught(); CHECK(S().his == 1); Step(4); CHECK(S().hp == 100 && L->hand.active);

    // ---- waves
    g_cfg = Config(); Play(GM_Waves);
    for (int w = 1; w <= 6; ++w) {
        CHECK(S().wave == w && std::fabs(S().foe[1].hpMax - 150 * (1 + 0.15f * (w - 1))) < 0.5f && SpeedOf(1) == std::min(5, 1 + (w - 1) / 2) && L->go[0].active == (w >= kGrannyWave));
        Kill(1);
        if (w >= kGrannyWave) { CHECK(S().wave == w); Step(10); CHECK(Dead(1) && S().wave == w); Kill(0); }      // the wave lasts until both are dead
        Step(0.2f); CHECK(S().wave == w + 1); Step(5); CHECK(!Dead(0) && !Dead(1));
    }
    Kill(1); Caught(); CHECK(S().lives == 2 && !S().over); Step(4); Step(5); CHECK(!Dead(1) && S().wave == 7);      // caught in the middle of a wave
    Kill(1); Kill(0); Step(5); CHECK(S().wave == 8);
    Shoot(); Shoot(); Shoot(); Step(4); CHECK(S().lives == 1); Shoot(); Shoot(); Shoot(); CHECK(S().over && !S().won && S().record && g_cfg.pvpBestWave == 8);
    Play(GM_Waves); g_cfg.fly = true; Step(0.1f); g_cfg.fly = false; g_cfg.pvpBestWave = 0; for (int i = 0; i < 3; ++i) { Shoot(); Shoot(); Shoot(); Step(4); } CHECK(S().over && S().cheated && !S().record && g_cfg.pvpBestWave == 0);

    // ---- three minutes
    g_cfg = Config(); Play(GM_Time); Kill(1); Step(5); Kill(1); Step(5); Shoot(); Shoot(); Shoot(); Step(4); CHECK(!S().over && S().his == 1 && S().clock < 168 && S().clock > 160);
    Step(170); CHECK(S().over && S().record && g_cfg.pvpBestKills == 2 && !L->go[1].active);

    // ---- survival
    g_cfg = Config(); g_cfg.pvpHunt = false; Play(GM_Survive); Step(30); float t = S().clock; CHECK(t > 29 && t < 32 && SpeedOf(0) == 1 && !L->hand.active);
    F<bool>(&L->ps, "HidingInClosets") = true; Step(20); CHECK(S().hidden && S().clock - t < 0.2f); F<bool>(&L->ps, "HidingInClosets") = false;
    Step(32); CHECK(SpeedOf(0) == 2 && SpeedOf(1) == 2); Caught(); CHECK(S().over && S().record && std::fabs(g_cfg.pvpBestTime - S().clock) < 0.1f);

    // ---- items: every one gets into the hands, the one before is dropped, weapons are charged
    pvp::Off("test"); g_cfg = Config();
    items::Init(); CHECK(items::ready);
    {
        L = NewLevel(); g_scene = 1; g_inGame = true; g_inMenu = false;
        Obj inv, list; std::vector<Obj*> defs; std::map<std::string, Obj*> hands; std::vector<std::vector<char>> names; int drops = 0;
        for (auto& d : kGameItems) {
            Obj* h = hands[d.key] = new Obj; h->active = false;
            if (!strncmp(d.key, "H_", 2)) { F<Obj*>(&L->pick, d.key) = h; continue; }
            Obj* e = new Obj; names.emplace_back(sizeof(Il2CppString) + 64); auto* n = reinterpret_cast<Il2CppString*>(names.back().data());
            n->length = (int)strlen(d.key); for (int i = 0; i < n->length; ++i) n->chars[i] = d.key[i];
            F<Il2CppString*>(e, "itemName") = n; F<Obj*>(e, "handObject") = h; defs.push_back(e);
        }
        CHECK(defs.size() == 52 && hands.size() == 56);
        Arr arr(defs); arr.a = reinterpret_cast<Il2CppArray*>(arr.b.data());
        il2::At<Il2CppArray*>(&list, 0x10) = arr.a; il2::At<int>(&list, 0x18) = (int)defs.size();
        F<Obj*>(&inv, "ItemDefs") = &list; F<Obj*>(&L->pick, "Inventory") = &inv;
        g_invoke = [&](const std::string& n, Obj*) {
            if (n == "PickRay.CheckItemDropping") { for (auto& [k, h] : hands) if (h->active) { h->active = false; ++drops; } L->drop.active = false; }
            if (n == "Inventory.PickupItem") { auto* s = (Il2CppString*)g_args[0]; std::string k; for (int i = 0; i < s->length; ++i) k += (char)s->chars[i]; CHECK(hands.count(k)); hands[k]->active = true; }
        };
        for (int i = 0; i < kGameItemCount; ++i) {
            items::Give(i); int on = 0; for (auto& [k, h] : hands) on += h->active;
            CHECK(on == 1 && hands[kGameItems[i].key]->active && L->drop.active && drops == i);
            g_menuOpen = true; items::Tick(1); CHECK(g_snap.held == i); g_menuOpen = false; items::Tick(1); CHECK(g_snap.held == -1);
        }
        auto at = [](const char* k) { int i = 0; while (strcmp(kGameItems[i].key, k)) ++i; return i; };
        CHECK(F<float>(&L->pick, "AmmoAmount") == 2 && F<bool>(&L->pick, "IsCharged") && F<bool>(&L->pick, "LoadedGun") && F<float>(&L->pick, "SprayLeft") == 6 && F<float>(&L->pick, "ChargePoints") == 2);
        items::Give(at("H_CR")); F<bool>(&L->pick, "IsCharged") = false; int was = drops; items::Give(at("H_CR")); CHECK(F<bool>(&L->pick, "IsCharged") && drops == was);       // again: only charged
        auto refused = [&](int i) { int d = drops, t = g_calls["toast"]; bool h = hands[kGameItems[i].key]->active; items::Give(i); return drops == d && g_calls["toast"] == t + 1 && hands[kGameItems[i].key]->active == h; };
        F<bool>(&L->ps, "Killed") = true; CHECK(refused(at("Hammer"))); F<bool>(&L->ps, "Killed") = false;
        F<bool>(&L->ps, "IsJumpscared") = true; CHECK(refused(at("Hammer"))); F<bool>(&L->ps, "IsJumpscared") = false;
        L->pick.active = false; CHECK(refused(at("Hammer"))); L->pick.active = true;
        il2::At<int>(&list, 0x18) = 3; CHECK(refused(at("Rat"))); il2::At<int>(&list, 0x18) = (int)defs.size();      // a level without it
        g_inGame = false; CHECK(refused(at("Hammer"))); g_inGame = true;
        items::Give(-1); items::Give(kGameItemCount);
        pvp::phase = pvp::PH_Run; pvp::over = pvp::cheated = false; items::Give(at("Hammer")); CHECK(pvp::cheated); pvp::phase = pvp::PH_Off;
        g_invoke = nullptr;
    }

    // ---- a failed start does not leave the replaced settings behind
    g_cfg = Config(); pvp::Off("test"); L->ps.alive = nullptr; L = nullptr; g_scene = 0; g_inMenu = true; g_inGame = false; pvp::Start(false); CHECK(pvp::On());
    pvp::loadAt -= 200000; Step(0.1f); CHECK(!pvp::On() && Pref("Diff") == 77);
    printf("modes and items: %d checks, %d failed\n", g_checks, g_failed); const int was = g_checks;
    coop::Hall();
    printf("together: %d checks, %d failed in all\n", g_checks - was, g_failed);
    return g_failed != 0;
}
