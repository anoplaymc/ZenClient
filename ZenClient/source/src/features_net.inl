// ZenClient - playing together: the game side (the messages: net.hpp, Steam: steam.hpp, the tab: ui_net.inl).
// Included from features.cpp inside its anonymous namespace, after features_nav.inl. Unity main thread only.
//
// Everybody runs the whole game. The host starts a run, the others load the same house: the same settings and the same
// seed are answered to PlayerPrefs.GetInt, nothing is written. From then on every change of the house (a door, a lock, an
// item that is taken) is told to the others, who make it with the game's own methods. Granny, Grandpa and the spider mother live at the
// host; in the other houses they only follow the messages.
namespace co {
using world::P3;
static_assert((int)nav::EX_Door == 0 && (int)nav::EX_Car == 1 && (int)nav::EX_Robot == 2 && (int)nav::EX_Spider == 3);      // the order of net::kExits
net::Session ses(steam::Line());
bool attached = false, inited = false, able = false;    // able: a run can be shared
int dayNo = 0, dayLast = 0;                             // with the endless days: the real number, the last one seen in the game
double now = 0, findAt = -10; float step = 0;           // step: seconds since the last frame
int nextSeed = 0, menuScene = -1, levelScene = -1;
// ---- the level
uint32_t levelH = 0, armed = 0;                         // armed: the run the level that is being loaded will belong to
bool armedHost = false, starting = false, pending = false, waits = false, based = false, solo = false;
double levelAt = 0, startAt = 0, calmAt = 0;
bool dead = false, hidden = false, low = false;         // low: I crouch
float tall = 3.4f, upright = 0;                         // from the soles to the eyes: people of this game are twice as high as they are in metres. Measured by Tick()
bool sizedOnce = false; float sized = 3.4f;                                     // the figures are built for this height: a step or a stoop is no reason to build them again
float settled = 0;                                       // seconds the height has stood still
float Size() { return sized / 1.67f; }                   // of the figures, whose eyes are at 1.67
uint32_t readRun = 0;                                   // the run whose seed the level has asked for
uint32_t told = 0;                                      // host: the run that has been announced and whose house is still being loaded
int tries = 0; double stuckAt = 0;                      // guest: how often the button was pressed for this run; since when it cannot be
std::vector<std::pair<std::string, int>> house;         // the settings the house around me was built with, when they are not mine: they hold as long as it stands
int Seed() { return ses.IsHost() && !(based && ses.run.id && !pz::leaving) ? nextSeed : ses.run.seed; }
int applying = 0, inCall = 0, carried = 0, missed = 0, matched = 0;
double doorT = 0, flagT = 0, itemT = 0, heldT = 0, viewT = 0, friendT = 0, seekT = 0;
// ---- what the interface is told
std::deque<net::ChatLine> chat; int chatRev = 0;
std::vector<net::PingView> pings;
std::vector<net::FriendView> friends;
net::Id inviteRoom = 0; std::string inviteFrom; double inviteAt = 0;
int access = 0;

void Say(const std::string& t, int kind = TK_Info) { if (kind != TK_Info || g_cfg.netToasts) Toast(t, kind, TC_Game); }
void Line(const std::string& name, const std::string& text, const uint8_t* col, bool mine, bool sys) {
    net::ChatLine l; l.name = name; l.text = text; l.at = now; l.mine = mine; l.sys = sys;
    if (col) memcpy(l.col, col, 3);
    chat.push_back(l); if (chat.size() > 60) chat.pop_front();
    ++chatRev;
}
void Event(const std::string& t, int kind = TK_Info) { Line("", t, nullptr, false, true); Say(t, kind); }
V3 To3(P3 p) { return {p.x, p.y, p.z}; }
P3 At3(Il2CppObject* o) { return wr::To(U::Pos(U::AnyTransform(o))); }
Il2CppObject* Ref(Il2CppObject* o, int off) { return pvp::Ref(o, off); }
bool Playing() { return based && ses.run.id && ses.mine == ses.run.id && !solo; }      // this house is one of the shared ones
bool Rule(int bit) { return ses.run.rules & bit; }
void MyLook() {
    const Config& c = g_cfg; net::Look l; l.shape = (uint8_t)c.netHat;
    for (int i = 0; i < 3; ++i) l.col[i] = (uint8_t)std::lround(std::clamp(c.netAccent ? c.accent[i] : c.netCol[i], 0.f, 1.f) * 255);
    if (l.shape != ses.look.shape || memcmp(l.col, ses.look.col, 3)) { ses.look = l; ses.Hello(); }
    if (ses.name != steam::MyName()) { ses.name = steam::MyName(); ses.Hello(); }
    ses.version = ZEN_VERSION;
}

// ================================================================== the same house
bool Is(Il2CppString* s, const char* t) { return items::Same(s, t); }
int Scene() { return U::ActiveSceneIndex(); }
// Asked for every setting the game reads. The main menu has to see the player's own ones.
bool FromSet(const std::vector<std::pair<std::string, int>>& set, Il2CppString* k, int& v) {
    for (auto& p : set) if (Is(k, p.first.c_str())) { v = p.second; return true; }
    return false;
}
bool Forced(Il2CppString* k, int& v) {
    if (!able || !k) return false;
    const bool host = ses.IsHost(), menu = menuScene < 0 || Scene() == menuScene;
    const bool shared = ses.InRoom() && (host || ses.run.id) && (starting || !menu) && !(starting && !g_inMenu && !g_inGame && now - startAt > 90);
    const bool mine = !host && levelH && !starting && !pz::leaving && armed != ses.run.id;       // a house of my own, or of a run that is over, still stands
    if (shared && !mine) {
        if (Is(k, "RandomSeed")) { v = 0; return true; }
        if (Is(k, "GameSeed")) { v = Seed(); if (!host && !menu) readRun = ses.run.id; return true; }
        if (!host && FromSet(ses.run.prefs, k, v)) return true;
    }
    // The enemies ask for the difficulty again and again: it must not change when the host leaves in the middle of the house.
    return !menu && !starting && levelH && !pz::leaving && FromSet(house, k, v);
}
// The house writes some of them itself while it is built (which preset was drawn, that Granny has come). My own settings are not touched, but the house has to read what it wrote.
void Wrote(Il2CppString* k, int v) {
    if (menuScene < 0 || Scene() == menuScene) return;
    if (ses.InRoom() && !ses.IsHost()) for (auto& p : ses.run.prefs) if (Is(k, p.first.c_str())) p.second = v;
    for (auto& p : house) if (Is(k, p.first.c_str())) p.second = v;
}
int RawPref(const char* k) { return pvp::o_GetInt1 ? pvp::o_GetInt1(il2::Str(k), nullptr) : U::PrefGetInt(k, 0); }

// The random numbers of the scripts that lay the things out are the same for everybody as well.
int (*o_RandInt)(int, int) = nullptr;
float (*o_RandFloat)(float, float) = nullptr;
bool randOn = false; uint32_t randS = 1;
uint32_t Next() { randS ^= randS << 13; randS ^= randS >> 17; randS ^= randS << 5; return randS; }
int hk_RandInt(int a, int b) { return randOn && b > a ? a + (int)(Next() % (uint32_t)(b - a)) : o_RandInt(a, b); }
float hk_RandFloat(float a, float b) { return randOn ? a + (b - a) * (float)(Next() / 4294967296.0) : o_RandFloat(a, b); }
const char* const kLayers[] = {"ObjectsManager", "SpawnItemVariety", "DynamicPuzzleItemSwitch"};
UpdateFn o_Layer[std::size(kLayers)] = {};
template <int I> void hk_Layer(Il2CppObject* self, const MethodInfo* mi) {
    const bool on = able && ses.InRoom() && !pvp::On() && (ses.IsHost() || ses.run.id) && !randOn;
    if (on) {
        uint32_t h = 2166136261u ^ (uint32_t)Seed();
        for (Il2CppObject* t = U::TransformOf(self); t; t = U::Parent(t)) for (char c : U::Name(t)) h = (h ^ (uint8_t)c) * 16777619u;
        randS = h | 1; randOn = true;
        for (int i = 0; i < 4; ++i) Next();
    }
    o_Layer[I](self, mi);
    if (on) randOn = false;
}

// ================================================================== the doors
struct { void* k = nullptr; int open = -1, closed = -1; const MethodInfo *mOpen = nullptr, *mClose = nullptr; } D;
struct Door { uint32_t h, go; P3 p; std::string open, closed; bool now = false; double quiet = 0, want = 0; };      // want: until when it is to be brought to what a friend has made of it
std::vector<Door> doors;
bool DoorState(const Door& d, bool& open) {
    Il2CppObject* go = il2::GcGet(d.go);
    if (!il2::Alive(go)) return false;
    const std::string n = U::Name(go);
    if (n != d.open && n != d.closed) return false;     // nailed up, locked: somebody else is in charge of it
    open = n == d.open;
    return true;
}
void FindDoors() {
    for (auto& d : doors) { il2::GcFree(d.h); il2::GcFree(d.go); }
    doors.clear();
    Il2CppArray* a = D.k ? U::FindObjectsOfType(D.k) : nullptr;
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        Il2CppObject *o = (Il2CppObject*)a->items[i], *go = U::GameObjectOf(o);
        Door d; d.open = il2::ToUtf8(il2::At<Il2CppString*>(o, D.open)); d.closed = il2::ToUtf8(il2::At<Il2CppString*>(o, D.closed));
        if (!go || d.open.empty() || d.closed.empty() || d.open == d.closed) continue;
        d.p = At3(o); d.h = il2::GcNew(o); d.go = il2::GcNew(go);
        DoorState(d, d.now); doors.push_back(std::move(d));
    }
}
void SetDoor(Door& d, bool open) {
    bool have; if (!DoorState(d, have) || have == open) return;
    ++applying; il2::Invoke(open ? D.mOpen : D.mClose, il2::GcGet(d.h), nullptr); --applying;
}
void WatchDoors() {
    if (!Rule(net::RB_Doors)) return;
    const bool calm = now > calmAt && !dead;
    for (auto& d : doors) {
        bool open; if (now < d.quiet || !DoorState(d, open)) continue;
        if (d.want) {                                   // it was moving or locked here when the friend opened it: that is no word of mine, theirs must not be shut by it
            if (open != d.now && now < d.want) { d.quiet = now + 0.3; SetDoor(d, d.now); continue; }
            d.want = 0; d.now = open; continue;
        }
        if (open == d.now) continue;
        if (!calm) { d.quiet = now + 1; SetDoor(d, d.now); continue; }      // the new day has shut it: in the shared house it stays as it is
        d.now = open;
        net::Event e; e.kind = net::WE_Door; e.v = open; e.p = d.p; e.name = d.open; ses.Tell(e); ++carried;
    }
}
// The game shuts all the doors when somebody begins a new day. In a shared house that would shut them in front of the others.
UpdateFn o_DoorsClose = nullptr;
void hk_DoorsClose(Il2CppObject* self, const MethodInfo* mi) { if (Playing() && Rule(net::RB_Doors)) return; o_DoorsClose(self, mi); }
void ApplyDoor(const net::Event& e) {
    Door* best = nullptr; float bd = 0.8f;
    for (auto& d : doors) if (d.open == e.name) if (float r = world::Dist(d.p, e.p); r < bd) { bd = r; best = &d; }
    if (!best) { LOG("net: no door '%s' at %.1f %.1f %.1f", e.name.c_str(), e.p.x, e.p.y, e.p.z); return; }
    best->now = e.v > 0.5f; best->quiet = now + 0.5; best->want = now + 20;
    SetDoor(*best, best->now); ++carried;
}

// ================================================================== locks, puzzles, things of the house (net::kFlags)
struct Flag { void* k = nullptr; int off = -1, gate = -1; const MethodInfo *on = nullptr, *no = nullptr; bool good = false; };
struct Spot { int def; uint32_t h; P3 p; float last = 0; double quiet = 0; };
std::vector<Flag> flags;
std::vector<Spot> spots;
float ReadFlag(int def, Il2CppObject* o) {
    const Flag& f = flags[def];
    switch (net::kFlags[def].type) {
    case 'b': return il2::At<bool>(o, f.off);
    case 'g': return U::ActiveSelf(Ref(o, f.off));
    }
    return il2::At<float>(o, f.off);
}
size_t spotTurn = 0;
void FindSpots(bool all) {                              // not all: the objects of one class, the next time those of the next one
    std::map<void*, std::vector<Il2CppObject*>> found;
    std::vector<void*> kinds; for (auto& f : flags) if (f.good && std::find(kinds.begin(), kinds.end(), f.k) == kinds.end()) kinds.push_back(f.k);
    void* only = all || kinds.empty() ? nullptr : kinds[spotTurn++ % kinds.size()];
    for (int i = 0; i < (int)flags.size(); ++i) {
        if (!flags[i].good || (only && flags[i].k != only)) continue;
        auto it = found.find(flags[i].k);
        if (it == found.end()) {
            it = found.emplace(flags[i].k, std::vector<Il2CppObject*>()).first;
            Il2CppArray* a = U::FindObjectsOfType(flags[i].k);
            for (int j = 0; j < il2::ArrayLen(a); ++j) it->second.push_back((Il2CppObject*)a->items[j]);
        }
        for (Il2CppObject* o : it->second) {
            if (std::any_of(spots.begin(), spots.end(), [&](auto& s) { return s.def == i && il2::GcGet(s.h) == o; })) continue;
            Spot s; s.def = i; s.h = il2::GcNew(o); s.p = At3(o); s.last = ReadFlag(i, o); spots.push_back(s);
        }
    }
}
void WatchFlags() {
    const bool calm = now > calmAt && !dead;
    for (auto& s : spots) {
        const net::FlagDef& d = net::kFlags[s.def];
        if (now < s.quiet || !(Rule(net::RB_Puzzles))) continue;
        Il2CppObject* o = il2::GcGet(s.h);
        if (!il2::Alive(o)) continue;
        const float v = ReadFlag(s.def, o);
        if (d.type == 'v') {
            if (std::fabs(v - s.last) < 0.0005f) continue;
            if (!il2::At<bool>(o, flags[s.def].gate)) { s.last = v; continue; }       // it goes back by itself, everywhere alike
        } else if (v == s.last) continue;
        else if (d.type == 'n' && v < s.last) { s.last = v; continue; }
        else if (v < s.last && d.type != 'n' && !flags[s.def].no && (d.on || d.type != 'g')) { s.last = v; continue; }
        s.last = v;
        if (!calm) continue;
        net::Event e; e.kind = net::WE_Flag; e.idx = s.def; e.v = v; e.p = s.p; ses.Tell(e); ++carried;
        LOG("net: told %s.%s = %.2f", d.cls, d.field, v);
    }
}
void ApplyFlag(const net::Event& e) {
    if (e.idx < 0 || e.idx >= (int)flags.size() || !flags[e.idx].good) return;
    const net::FlagDef& d = net::kFlags[e.idx]; const Flag& f = flags[e.idx];
    Spot* best = nullptr; float bd = 1e9f; int same = 0;
    for (auto& s : spots) if (s.def == e.idx && il2::Alive(il2::GcGet(s.h))) { ++same; if (float r = world::Dist(s.p, e.p); r < bd) { bd = r; best = &s; } }
    if (!best || (same > 1 && bd > 1.5f)) { LOG("net: nothing here for %s.%s", d.cls, d.field); return; }
    Il2CppObject* o = il2::GcGet(best->h);
    const float have = ReadFlag(e.idx, o);
    best->last = e.v; best->quiet = now + (d.type == 'v' ? 0.3 : 3);
    ++applying;
    if (d.type == 'n') {
        for (int i = 0; d.on && i < 4 && ReadFlag(e.idx, o) < e.v - 0.01f; ++i) il2::Invoke(f.on, o, nullptr);
        float& now_ = il2::At<float>(o, f.off); now_ = std::max(now_, std::min(e.v, 1000.f));
    } else if (d.type == 'v') il2::At<float>(o, f.off) = e.v;
    else if (have != e.v) {
        const MethodInfo* m = e.v > 0.5f ? f.on : f.no;
        if (m) il2::Invoke(m, o, nullptr);
        else if (d.type == 'g') U::SetActive(Ref(o, f.off), e.v > 0.5f);
        else if (!d.on || e.v > 0.5f) il2::At<bool>(o, f.off) = e.v > 0.5f;
    }
    --applying; ++carried;
    if (d.type != 'v') LOG("net: %s.%s = %.2f (was %.2f, is %.2f)", d.cls, d.field, e.v, have, ReadFlag(e.idx, o));
}

// ================================================================== things that only happen (net::kCalls)
struct CallAt { void* k = nullptr; const MethodInfo* m = nullptr; int guard = -1; bool good = false; };
std::vector<CallAt> calls;
bool FoeCall(int i) { return !strncmp(net::kCalls[i].cls, "AI_", 3) || !strcmp(net::kCalls[i].cls, "EnemyController"); }
void Called(int i, Il2CppObject* self) {                // after the game has done it
    if (applying || inCall || !Playing() || !Rule(FoeCall(i) ? net::RB_Foes : net::RB_Puzzles)) return;
    net::Event e; e.kind = net::WE_Call; e.idx = i; e.p = At3(self); ses.Tell(e); ++carried;
    LOG("net: told %s.%s", net::kCalls[i].cls, net::kCalls[i].method);
}
UpdateFn o_Call[64] = {};
template <int I> void hk_Call(Il2CppObject* self, const MethodInfo* mi) { ++inCall; o_Call[I](self, mi); --inCall; Called(I, self); }
template <int... I> void* CallHook(int i, std::integer_sequence<int, I...>) { static void* const t[] = {reinterpret_cast<void*>(&hk_Call<I>)...}; return t[i]; }
void ApplyCall(const net::Event& e) {
    if (e.idx < 0 || e.idx >= (int)calls.size() || !calls[e.idx].good) return;
    const CallAt& c = calls[e.idx];
    Il2CppArray* a = U::FindObjectsOfType(c.k); Il2CppObject* o = nullptr; float bd = 1e9f; const int n = il2::ArrayLen(a);
    for (int i = 0; i < n; ++i) if (float r = world::Dist(At3((Il2CppObject*)a->items[i]), e.p); r < bd) { bd = r; o = (Il2CppObject*)a->items[i]; }
    if (!o || (n > 1 && bd > 1.5f)) { LOG("net: nothing here for %s.%s", net::kCalls[e.idx].cls, net::kCalls[e.idx].method); return; }
    if (c.guard >= 0 && il2::At<bool>(o, c.guard)) return;
    bool ok = false; ++applying; il2::Invoke(c.m, o, nullptr, &ok); --applying; ++carried;
    LOG("net: %s.%s ok=%d", net::kCalls[e.idx].cls, net::kCalls[e.idx].method, ok);
}

// ================================================================== the things lying in the house
struct Thing { uint32_t go; std::string name; P3 p; double born; };      // born: when it turned up; -10: it was there, or it has been told already
std::vector<Thing> things;
struct Late { net::Event e; double until; };
std::vector<Late> late;                                 // taken by a friend, but not found here yet
struct Prefab { std::string name; uint32_t h; };
std::vector<Prefab> prefabs;
struct { int prefab = -1, number = -1, count = -1; void* spawn = nullptr; } I;
Il2CppObject* (*i_Make)(Il2CppObject*, V3*, Quat*) = nullptr;
Il2CppArray* (*i_Around)(int*, V3*, float, int, int) = nullptr;               // the colliders of some layers in a sphere
int heldNow = -1; double dropAt = -10; int dropTries = 0; P3 dropFrom;
P3 aliveAt; bool deathDrop = false;                     // where I last stood on my feet; the thing has fallen out of my hands because I was caught
struct Mine { uint32_t h; int id; std::string name; P3 at; float q[4]; double due; bool death; int saves; };
std::vector<Mine> mine; int mineId = 0;                 // what I have dropped a moment ago: the friends are told where it has come to rest
std::map<uint64_t, uint32_t> copies;                    // what friends have dropped: by the friend and the number of the thing
uint64_t CopyKey(const net::Event& e) { return (e.uid >> 32) << 32 | (uint32_t)e.v; }
Il2CppObject* TopOf(Il2CppObject* go) {
    Il2CppObject* top = U::AnyTransform(go);
    for (Il2CppObject* t = top; t; t = U::Parent(t)) top = t;
    return top;
}

void FreeThings() { for (auto& t : things) il2::GcFree(t.go); things.clear(); for (auto& p : prefabs) il2::GcFree(p.h); prefabs.clear(); late.clear();
    for (auto& m : mine) il2::GcFree(m.h); mine.clear(); for (auto& [k, h] : copies) il2::GcFree(h); copies.clear(); deathDrop = false; }
// fresh false: what turns up now is nothing to tell.
void ScanThings(bool fresh) {
    if (g_itemLayer == -2) g_itemLayer = U::NameToLayer("Item");
    if (g_itemLayer < 0) return;
    std::unordered_map<Il2CppObject*, int> known;
    for (int i = 0; i < (int)things.size(); ++i) if (Il2CppObject* go = il2::GcGet(things[i].go)) known[go] = i;
    // the physics knows the few things by their layer; without it all the thousands of colliders of the house have to be looked at
    int scene = 0; V3 mid = To3(wr::me);
    Il2CppArray* a = i_Around ? i_Around(&scene, &mid, 1000.f, 1 << g_itemLayer, 2) : U::FindObjectsOfType(U::C.Collider);
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        Il2CppObject* go = U::GameObjectOf((Il2CppObject*)a->items[i]);
        if (!go || U::Layer(go) != g_itemLayer) continue;
        if (auto it = known.find(go); it != known.end()) { things[it->second].p = At3(go); continue; }
        known[go] = (int)things.size();
        things.push_back({il2::GcNew(go), U::Name(go), At3(go), fresh ? now : -10});
        if (things.size() > 600) break;
    }
}
void FindPrefabs(Il2CppObject* pick) {
    static const char* const kNames[] = {"crossbow", "plier", "battery", "gas", "seed", "book", "winch", "carbattery", "carkey", "cutter", "code", "baton", "eckey", "hammer", "padlock", "mas", "kugg1", "kugg2", "meat",
        "melon", "spray", "plank", "playh", "remote", "data", "rusty", "safe", "screw", "shotgun", "sp1", "sp2", "sp3", "shotgun2", "spark", "special", "spider", "syringe", "t1", "t2", "t3", "t4", "teddy", "text", "topp", "wp",
        "vas", "vas2", "vas3", "wheel", "stick", "wrench", "rat", "ornamentbomb", "ornamentfreeze", "fuse"};
    auto add = [&](Il2CppObject* go) { if (il2::Alive(go)) prefabs.push_back({net::PlainName(U::Name(go)), il2::GcNew(go)}); };
    Il2CppObject* go = Ref(items::Ref(pick, items::O.inv), I.prefab);
    Il2CppArray* a = go && I.spawn ? U::ComponentsIn(go, I.spawn, true, true) : nullptr;
    if (il2::ArrayLen(a) > 0) for (const char* n : kNames) if (int off = il2::FieldOffset(I.spawn, n); off >= 0) add(il2::At<Il2CppObject*>(a->items[0], off));
    for (const char* n : {"O_FT", "O_PTRAP"}) if (int off = il2::FieldOffset(items::k_PickRay, n); off >= 0) add(il2::At<Il2CppObject*>(pick, off));
    LOG("net: %zu kinds of things can be put down", prefabs.size());
}
Il2CppObject* Make(Il2CppObject* what, P3 p, const float* q) {
    if (!i_Make || !il2::Alive(what)) return nullptr;
    V3 v = To3(p); Quat r{q[0], q[1], q[2], q[3]};
    const float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
    if (l < 0.5f || l > 2.f) r = {0, 0, 0, 1}; else r = {r.x / l, r.y / l, r.z / l, r.w / l};
    Il2CppObject* o = i_Make(what, &v, &r);
    if (!il2::Alive(o)) return nullptr;
    U::SetActive(o, true);                              // the patterns are switched off, ItemSpawn switches on the one it puts down: without this nobody could see or take it
    return o;
}
Il2CppObject* Pattern(const std::string& name) { for (auto& p : prefabs) if (p.name == name) return il2::GcGet(p.h); return nullptr; }
P3 Turned(Il2CppObject* top, float* q) {
    Quat r{0, 0, 0, 1}; if (fb::trGetRot) fb::trGetRot(top, &r);
    q[0] = r.x; q[1] = r.y; q[2] = r.z; q[3] = r.w; return At3(top);
}
void TellDrop(int i, int nth) {
    things[i].born = -10;
    Il2CppObject* top = TopOf(il2::GcGet(things[i].go)); if (!top) return;
    if (deathDrop) {                                    // on the floor where I stood: free of the walls and of the one who has caught me
        V3 v = To3(aliveAt), fl; if (U::FloorAt(v, 4.f, fl)) v = fl;
        v.x += 0.5f * nth; v.y += 0.5f; U::SetPos(top, v);
    }
    net::Event e; e.kind = net::WE_ItemDrop; e.name = net::PlainName(U::Name(top)); e.p = Turned(top, e.q); e.v = (float)++mineId;
    ses.Tell(e); ++carried;
    Mine m{il2::GcNew(U::GameObjectOf(top)), mineId, e.name, e.p, {e.q[0], e.q[1], e.q[2], e.q[3]}, now + 2.5, deathDrop, 0}; mine.push_back(m);
    LOG("net: told that '%s' lies at %.1f %.1f %.1f%s", e.name.c_str(), e.p.x, e.p.y, e.p.z, deathDrop ? ", dropped by the one who was caught" : "");
}
void WatchMine(bool calm) {
    for (size_t i = 0; i < mine.size();) {
        Mine& m = mine[i]; Il2CppObject* go = il2::GcGet(m.h);
        bool drop = false;
        if (!il2::Alive(go)) {
            Il2CppObject* made = m.death && !calm && m.saves < 3 ? Make(Pattern(m.name), m.at, m.q) : nullptr;      // I could not have taken it: what the caught one has dropped must not be lost
            if (made) { il2::GcFree(m.h); m.h = il2::GcNew(made); ++m.saves; m.due = now + 2.5; ScanThings(false); LOG("net: '%s' was gone, it is put back", m.name.c_str()); }
            else drop = true;
        } else if (now >= m.due) {
            Il2CppObject* t = U::AnyTransform(go); float q[4]; const P3 p = Turned(t, q);
            if (m.death && p.y < m.at.y - 2.5f && m.saves < 3) { ++m.saves; m.due = now + 2.5; U::SetPos(t, To3(m.at)); LOG("net: '%s' had fallen through the floor", m.name.c_str()); }
            else {
                if (world::Dist(p, m.at) > 0.3f) { net::Event e; e.kind = net::WE_ItemDrop; e.idx = 4; e.v = (float)m.id; e.name = m.name; e.p = p; memcpy(e.q, q, sizeof q); ses.Tell(e); }
                if (m.death && !calm) { m.at = p; memcpy(m.q, q, sizeof q); m.due = now + 2.5; } else drop = true;
            }
        }
        if (drop) { il2::GcFree(m.h); mine.erase(mine.begin() + i); } else ++i;
    }
}
void WatchThings() {
    if (!Rule(net::RB_Items)) return;
    const bool calm = now > calmAt && !dead;
    WatchMine(calm);
    // ---- what is not there any more has been taken or used
    for (size_t i = 0; i < things.size();) {
        Il2CppObject* go = il2::GcGet(things[i].go);
        if (il2::Alive(go)) { ++i; continue; }
        if (calm) { net::Event e; e.kind = net::WE_ItemGone; e.name = things[i].name; e.p = things[i].p; ses.Tell(e); ++carried; LOG("net: told that '%s' is taken", e.name.c_str()); }
        il2::GcFree(things[i].go); things.erase(things.begin() + i);
    }
    // ---- what was in the hands and is not: does it lie near?
    if (now >= heldT) {
        heldT = now + 0.15;
        const int h = items::HeldNow();
        if (heldNow >= 0 && h != heldNow) { dropAt = now; dropTries = 0; deathDrop = !calm; dropFrom = deathDrop ? aliveAt : wr::me; }
        heldNow = h;
    }
    static const double kAt[] = {0.12, 0.45, 1.0, 1.8};
    const bool look = dropTries < 4 && now - dropAt < 3 && now - dropAt > kAt[dropTries];
    if (!look && now < itemT) return;
    itemT = now + (i_Around ? 1.0 : 3.0);
    ScanThings(true);
    if (!look) return;
    ++dropTries;
    auto copied = [&](Il2CppObject* top) { for (auto& [k, h] : copies) if (Il2CppObject* go = il2::GcGet(h); il2::Alive(go) && U::AnyTransform(go) == top) return true; return false; };
    int best = -1; float bd = deathDrop ? 9.f : 5.f;
    for (int i = 0; i < (int)things.size(); ++i) if (things[i].born > dropAt - 0.4 && !copied(TopOf(il2::GcGet(things[i].go)))) if (float d = world::Dist(things[i].p, dropFrom); d < bd) { bd = d; best = i; }
    if (best < 0) return;
    dropTries = 4;
    // a loaded crossbow falls down together with its dart
    std::vector<int> all = {best}; const P3 at = things[best].p; Il2CppObject* first = TopOf(il2::GcGet(things[best].go));
    for (int i = 0; i < (int)things.size(); ++i) if (i != best && things[i].born > dropAt - 0.4 && world::Dist(things[i].p, at) < 3) {
        Il2CppObject* top = TopOf(il2::GcGet(things[i].go));
        if (top && top != first && !copied(top) && Pattern(net::PlainName(U::Name(top)))) all.push_back(i);
    }
    for (int k = 0; k < (int)all.size(); ++k) TellDrop(all[k], k);
}
bool TakeAway(const net::Event& e) {
    std::vector<std::pair<std::string, P3>> list;
    for (auto& t : things) { Il2CppObject* go = il2::GcGet(t.go); if (il2::Alive(go)) t.p = At3(go); list.push_back({il2::Alive(go) ? t.name : std::string(), t.p}); }
    const int i = net::NearestNamed(list, e.name, e.p);
    if (i < 0) return false;
    Il2CppObject* go = il2::GcGet(things[i].go);
    for (size_t k = 0; k < mine.size();) if (Il2CppObject* m = il2::GcGet(mine[k].h); il2::Alive(m) && U::AnyTransform(m) == TopOf(go)) { il2::GcFree(mine[k].h); mine.erase(mine.begin() + k); } else ++k;      // a friend has it now
    if (fb::destroy && il2::Alive(go)) fb::destroy(go, 0.f);
    il2::GcFree(things[i].go); things.erase(things.begin() + i);
    ++matched; ++carried;
    return true;
}
void ApplyDrop(const net::Event& e) {
    if (e.idx == 4) {                                   // it has come to rest over there
        auto it = copies.find(CopyKey(e)); Il2CppObject* go = it != copies.end() ? il2::GcGet(it->second) : nullptr;
        if (il2::Alive(go)) { Il2CppObject* t = U::AnyTransform(go); U::SetPos(t, V3{e.p.x, e.p.y + 0.05f, e.p.z}); Quat q{e.q[0], e.q[1], e.q[2], e.q[3]}; if (fb::trSetRot && std::fabs(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w - 1) < 0.1f) fb::trSetRot(t, &q); }
        return;
    }
    ScanThings(true);                                   // my own things that lie here since a moment are not to be mixed up with this one
    Il2CppObject* made = nullptr;
    if (e.idx == 3) {                                   // left behind by somebody who has gone: by the number of the game
        Il2CppObject *pick = Ref(items::Status(), items::O.pick), *box = Ref(items::Ref(pick, items::O.inv), I.prefab);
        made = Make(box, e.p, e.q);
        Il2CppArray* a = made && I.spawn ? U::ComponentsIn(made, I.spawn, true, true) : nullptr;
        if (il2::ArrayLen(a) > 0 && I.count >= 0) il2::At<float>(a->items[0], I.count) = std::round(e.v);
    } else {
        made = Make(Pattern(e.name), e.p, e.q);
        if (made && e.v > 0) { uint32_t& h = copies[CopyKey(e)]; il2::GcFree(h); h = il2::GcNew(made); }
    }
    LOG("net: '%s' put down at %.1f %.1f %.1f, ok=%d, seen %d", e.name.c_str(), e.p.x, e.p.y, e.p.z, made != nullptr, made && U::ActiveInHierarchy(made));
    if (made) { ++carried; ScanThings(false); }
}
void ApplyLate() {
    for (size_t i = 0; i < late.size();) {
        if (TakeAway(late[i].e)) { late.erase(late.begin() + i); continue; }
        if (now > late[i].until) {
            int same = 0; float gap = 999; for (auto& t : things) if (net::PlainName(t.name) == net::PlainName(late[i].e.name)) { ++same; gap = std::min(gap, world::Dist(t.p, late[i].e.p)); }
            ++missed; LOG("net: '%s' was not found here (%d missed, %d found); %d alike, the nearest %.1f away", late[i].e.name.c_str(), missed, matched, same, gap);
            late.erase(late.begin() + i); continue;
        }
        ++i;
    }
}
// The one who holds a key leaves the room: the key must not leave with them.
void LeaveBehind(int held, P3 p) {
    if (!ses.IsHost() || !Playing() || !Rule(net::RB_Items) || held < 0 || held >= kGameItemCount || items::apart[held]) return;
    Il2CppObject *pick = Ref(items::Status(), items::O.pick), *inv = Ref(pick, items::O.inv), *list = inv ? il2::At<Il2CppObject*>(inv, items::O.defs) : nullptr;
    Il2CppArray* arr = list ? il2::At<Il2CppArray*>(list, 0x10) : nullptr;
    const int n = arr ? std::min(il2::At<int>(list, 0x18), (int)il2::ArrayLen(arr)) : 0;
    for (int k = 0; k < n; ++k) {
        Il2CppObject* d = (Il2CppObject*)arr->items[k];
        if (!d || !items::Same(il2::At<Il2CppString*>(d, items::O.name), kGameItems[held].key)) continue;
        net::Event e; e.kind = net::WE_ItemDrop; e.idx = 3; e.v = (float)il2::At<int>(d, I.number); e.p = {p.x, p.y + 0.8f, p.z}; e.name = kGameItems[held].key;
        ses.Tell(e); ApplyDrop(e);
        Event(std::string("Предмет остался в доме: ") + kGameItems[held].name);
        return;
    }
}

// ================================================================== Granny, Grandpa, the spider mother (2)
struct FoeOff { int anim = -1, agent = -1, eyes = -1, reachBy = -1, ray = -1, seeing = -1, spot = -1, unseen = -1, keeps = -1, noise = -1, screen = -1, fear = -1;
    const MethodInfo *sensor = nullptr, *stop = nullptr, *halt = nullptr, *again = nullptr, *hush = nullptr; bool good = false; };
FoeOff F[net::kFoes];
// missing: since when here and at the host it is not the same
// hunting: a friend is chased; target: who is chased, me too; seen, last: when and where everybody was seen; spot: what the chase runs to, own: what it runs to by itself
// held: a friend is caught and the enemy stays there
struct Puppet { bool on = false, tamed = false, hunting = false, held = false; std::string anim, told; double missing = 0, heldTill = 0, paceT = 0; net::Id target = 0, victim = 0; float pace = 1, paced = 1, heldYaw = 0; P3 heldAt;
    std::map<net::Id, double> seen; std::map<net::Id, P3> last; uint32_t spot = 0, own = 0; net::Glide glide; };
Puppet pup[net::kFoes];
int catchBy = -1; double catchAt = -10, noiseT = 0;     // the enemy that has just caught me
const MethodInfo *m_FindTag = nullptr, *m_SetTag = nullptr, *m_PlayAt = nullptr, *m_Pace = nullptr;
void* animNow[net::kFoes] = {};                         // their Animation objects; what they were told to play
const MethodInfo* m_Fade = nullptr;
void (*o_Fade)(Il2CppObject*, Il2CppString*, float, int) = nullptr;
bool (*o_Play)(Il2CppObject*, Il2CppString*, int) = nullptr;
const MethodInfo *M_State = nullptr, *M_Speed = nullptr;      // the state of an animation, its speed
void SeenAnim(Il2CppObject* a, Il2CppString* n) { for (int i = 0; i < net::kFoes; ++i) if (a && a == animNow[i] && n && !applying) pup[i].told = il2::ToUtf8(n); }
void hk_Fade(Il2CppObject* a, Il2CppString* n, float len, int mode) { SeenAnim(a, n); o_Fade(a, n, len, mode); }
bool hk_Play(Il2CppObject* a, Il2CppString* n, int mode) { SeenAnim(a, n); return o_Play(a, n, mode); }

bool (*i_RayTest)(int*, V3*, float, int, int) = nullptr;                      // PhysicsScene, Ray (from, direction), metres, layers, triggers
bool (*i_Ray)(int*, V3*, float, void*, int, int) = nullptr;
bool Clear(P3 a, P3 b, float cut) {                     // nothing between; cut: metres left out at both ends, for the bodies themselves
    if (!i_RayTest) return true;
    V3 d = To3(b) - To3(a); const float l = U::Len(d);
    if (l < cut * 2 + 0.05f) return true;
    V3 ray[2] = {To3(a) + d * (cut / l), d * (1 / l)}; int scene = 0;
    return !i_RayTest(&scene, ray, l - cut * 2, ~(1 << 2), 1);                // all but "Ignore Raycast"; triggers are not walls
}
void Release(int i, Il2CppObject* ai) {                 // the enemy thinks again
    Puppet& p = pup[i];
    if (!p.tamed) return;
    p.on = p.tamed = false; p.anim.clear();
    if (!il2::Alive(ai)) return;
    if (Il2CppObject* ag = Ref(ai, F[i].agent)) { U::SetEnabled(ag, true); if (U::ActiveInHierarchy(U::GameObjectOf(ai))) U::AgentWarp(ag, U::Pos(U::TransformOf(ai))); }
    U::SetEnabled(ai, true);
    LOG("net: enemy %d is on its own", i);
}
void ClearFoe(int i) {
    Puppet& p = pup[i];
    if (Il2CppObject* o = il2::GcGet(p.spot); il2::Alive(o) && fb::destroy) fb::destroy(o, 0.f);
    il2::GcFree(p.spot); il2::GcFree(p.own); p = {};
}
// The host's enemy lets go of a friend. chase: and goes on after me.
void Calm(int i, Il2CppObject* ai, bool chase) {
    Puppet& p = pup[i];
    if (!p.hunting) return;
    p.hunting = false;
    if (!il2::Alive(ai)) return;
    if (Il2CppObject* o = il2::GcGet(p.own); il2::Alive(o)) il2::At<Il2CppObject*>(ai, F[i].spot) = o;
    if (!chase) il2::Invoke(F[i].stop, ai, nullptr);      // the game's own end of a chase: looks about, then goes on
}
P3 EyeOf(P3 at) { return {at.x, at.y + tall * 0.9f, at.z}; }
bool Touch(P3 at, float reach) {                        // so near that nobody has to look
    const P3 me = wr::me;
    return std::hypot(at.x - me.x, at.z - me.z) < reach && std::fabs(at.y - me.y) < 2.2f && Clear(EyeOf(at), {me.x, me.y + tall * (low ? 0.42f : 0.72f), me.z}, 0.45f);
}
bool SeesMe(int i, Il2CppObject* ai, P3 at) {           // the same question in every house, so that everybody is seen alike
    Il2CppObject* ey = Ref(ai, F[i].eyes);
    return (ey && F[i].seeing >= 0 && il2::At<bool>(ey, F[i].seeing)) || Touch(at, 4.5f);
}
const net::Member* Friend(net::Id id) {
    auto it = ses.members.find(id); if (it == ses.members.end()) return nullptr;
    const net::Member& m = it->second;
    return m.ready && m.run == ses.run.id && m.hasPose && now - m.seen < 3 && !(m.pose.flags & (net::PF_Dead | net::PF_Paused)) ? &m : nullptr;
}
// Whom he is after. All are alike: he stays with the one he chases as long as the game would (memory: seconds without seeing them), takes the nearest one if
// there is nobody, and changes over when somebody nearer comes into his sight. chasing: the game itself has him run after me.
net::Id Choose(Puppet& p, P3 at, int bit, bool seesMe, bool chasing, double memory) {
    const net::Id me = steam::Line().Me();
    if (seesMe) p.seen[me] = now;
    for (auto& [id, m] : ses.members) if (Friend(id) && !(m.pose.flags & net::PF_Hidden)) { if (m.pose.flags & bit) p.seen[id] = now; p.last[id] = m.pose.p; }      // hidden: where they went out of sight
    auto place = [&](net::Id id, P3& o) { if (id == me) { o = wr::me; return !dead; } if (!Friend(id) || !p.last.count(id)) return false; o = p.last[id]; return true; };
    net::Id cur = p.target; if (!cur && chasing) cur = me;
    if (cur == me && !chasing && !seesMe) cur = 0;
    if (cur && cur != me && now - p.seen[cur] > memory) cur = 0;
    P3 c, q; if (cur && !place(cur, c)) cur = 0;
    net::Id best = 0; float bd = 1e9f;
    for (auto& [id, t] : p.seen) if (now - t < 0.35 && place(id, q)) if (float d = world::Dist(q, at); d < bd) { bd = d; best = id; }
    if (best && best != cur && (!cur || bd < world::Dist(c, at) - 1.f)) cur = best;
    return p.target = cur;
}
// The point a friend stands at, for an enemy to run to.
Il2CppObject* SpotAt(Puppet& p, P3 to) {
    Il2CppObject* spot = il2::GcGet(p.spot);
    if (!il2::Alive(spot)) {
        il2::GcFree(p.spot); p.spot = 0;
        spot = fb::createGo ? il2::New(U::C.GameObject) : nullptr; if (!spot) return nullptr;
        fb::createGo(spot, il2::Str("ZenClient Spot")); if (!il2::Alive(spot)) return nullptr;
        p.spot = il2::GcNew(spot);
    }
    Il2CppObject* t = U::AnyTransform(spot);
    if (t) U::SetPos(t, V3{to.x, to.y + 0.1f, to.z});
    return t;
}
// He runs after a friend with the game's own chase: only the point it runs to is another one. The speed, the steps, the doors stay the game's.
bool Hunt(int i, Il2CppObject* ai, P3 to, bool seesMe) {
    Puppet& p = pup[i]; pvp::Foe& e = pvp::foes[i];
    Il2CppObject* t = SpotAt(p, to); if (!t) return false;
    if (!p.hunting) {
        if (il2::At<bool>(ai, e.chasing)) il2::Invoke(F[i].stop, ai, nullptr);      // the music of my chase
        il2::GcFree(p.own); p.own = il2::GcNew(Ref(ai, F[i].spot)); p.hunting = true;
        LOG("net: enemy %d goes for a friend", i);
    }
    il2::At<Il2CppObject*>(ai, F[i].spot) = t;
    il2::At<bool>(ai, e.chasing) = true;
    il2::At<bool>(ai, e.walking) = il2::At<bool>(ai, e.idle) = il2::At<bool>(ai, e.searching) = il2::At<bool>(ai, e.sound) = false;
    if (Il2CppObject* ey = Ref(ai, F[i].eyes); ey && F[i].unseen >= 0) il2::At<float>(ey, F[i].unseen) = 0;      // he does not see me, that is no reason to give up
    if (Il2CppObject* sc = !seesMe && F[i].screen >= 0 && F[i].fear >= 0 ? Ref(ai, F[i].screen) : nullptr) il2::At<bool>(sc, F[i].fear) = false;      // the fear on the screen is not mine
    return true;
}
void Fade(int i, Il2CppObject* ai, const std::string& name, float pace) {
    Il2CppObject* an = Ref(ai, F[i].anim); if (!an || !m_Fade || name.empty()) return;
    void* a[1] = {il2::Str(name.c_str())};
    ++applying; il2::Invoke(m_Fade, an, a); --applying;
    if (M_State && M_Speed) if (Il2CppObject* as = il2::Invoke(M_State, an, a)) { void* b[1] = {&pace}; il2::Invoke(M_Speed, as, b); }
}
float PaceOf(int i, Il2CppObject* ai) {                 // how fast the steps of the present animation are
    Puppet& p = pup[i];
    if (now < p.paceT || p.told.empty()) return p.pace;
    p.paceT = now + 0.1; Il2CppObject* an = Ref(ai, F[i].anim); if (!an || !M_State || !m_Pace) return p.pace;
    void* a[1] = {il2::Str(p.told.c_str())}; Il2CppObject *as = il2::Invoke(M_State, an, a), *v = as ? il2::Invoke(m_Pace, as, nullptr) : nullptr;
    if (v) if (const float x = il2::At<float>(v, 0x10); x > -10 && x < 10) p.pace = x;
    return p.pace;
}
void Tell(int i, Il2CppObject* ai, V3 at, V3 f, net::FoeState& out) { out.p = wr::To(at); out.yaw = std::atan2(f.x, f.z); out.anim = pup[i].told; out.pace = PaceOf(i, ai); }
// ---- a friend is caught: the enemy stays with them, as they see it themselves
constexpr double kHold = 4.5;
void Hold(int i, Il2CppObject* ai, const net::Event& e, net::Id who) {
    Puppet& p = pup[i];
    if (!il2::Alive(ai)) return;
    Calm(i, ai, true); p.seen.clear(); p.target = 0;
    if (i < 2) il2::Invoke(F[i].halt, ai, nullptr);
    else { U::SetEnabled(ai, false); if (Il2CppObject* ag = Ref(ai, F[i].agent)) U::SetEnabled(ag, false); }
    p.held = true; p.heldTill = now + kHold; p.heldAt = e.p; p.heldYaw = e.v; p.victim = who; p.told = e.name; p.pace = 1; p.paceT = now + 0.3;
    Fade(i, ai, e.name, 1);
    LOG("net: enemy %d has caught a friend", i);
}
void EndHold(int i, Il2CppObject* ai) {
    Puppet& p = pup[i];
    if (!p.held) return;
    p.held = false; p.victim = 0;
    if (!il2::Alive(ai)) return;
    if (i < 2) { if (!dead) { il2::Invoke(F[i].again, ai, nullptr); il2::At<bool>(ai, pvp::foes[i].searching) = true; } }      // a new day of the host sets him right by itself
    else {
        if (Il2CppObject* ag = Ref(ai, F[i].agent)) { U::SetEnabled(ag, true); if (U::ActiveInHierarchy(U::GameObjectOf(ai))) U::AgentWarp(ag, U::Pos(U::TransformOf(ai))); }
        U::SetEnabled(ai, true);
        Il2CppObject* ey = Ref(ai, F[i].eyes); if (!ey || !il2::At<bool>(ey, F[i].seeing)) il2::Invoke(F[i].stop, ai, nullptr);      // the chase is over, unless she sees me already
    }
}
bool Held(int i, Il2CppObject* ai, net::FoeState& out) {
    Puppet& p = pup[i];
    if (!p.held) return false;
    if (now >= p.heldTill) { EndHold(i, ai); return false; }
    Il2CppObject* t = U::TransformOf(ai); U::SetPos(t, To3(p.heldAt));
    if (fb::trSetRot) { Quat q{0, std::sin(p.heldYaw / 2), 0, std::cos(p.heldYaw / 2)}; fb::trSetRot(t, &q); }
    out.p = p.heldAt; out.yaw = p.heldYaw; out.anim = p.told; out.pace = PaceOf(i, ai); out.busy = true; out.target = p.victim;
    return true;
}
void HostFoe(int i, Il2CppObject* go, Il2CppObject* ai, bool killed, bool control, net::FoeState& out) {
    Puppet& p = pup[i]; pvp::Foe& e = pvp::foes[i];
    out.on = go && ai && !killed && U::ActiveInHierarchy(go);
    if (!out.on) { p.held = false; Calm(i, ai, true); p.target = 0; return; }
    if (Held(i, ai, out)) return;
    Il2CppObject* t = U::TransformOf(ai); const V3 at = U::Pos(t);
    const bool asleep = il2::At<bool>(ai, e.dying) || il2::At<bool>(ai, e.caught), can = !asleep && !il2::At<bool>(ai, e.blind) && !Frozen();
    if (can) {
        Il2CppObject* ey = Ref(ai, F[i].eyes); const P3 from = wr::To(at);
        const bool sees = control && !hidden && !God() && !Invis() && SeesMe(i, ai, from);
        const double memory = ey && F[i].keeps >= 0 ? std::clamp(il2::At<float>(ey, F[i].keeps), 3.f, 20.f) : 6.0;
        const net::Id id = Choose(p, from, i ? net::PF_SeenD : net::PF_SeenG, sees, il2::At<bool>(ai, e.chasing) && !p.hunting, memory), me = steam::Line().Me();
        if (!id || id == me || !Hunt(i, ai, p.last[id], sees)) Calm(i, ai, id == me);
    } else { if (p.hunting) { Calm(i, ai, true); il2::At<bool>(ai, e.chasing) = false; } p.target = 0; }
    out.chase = il2::At<bool>(ai, e.chasing); out.target = out.chase ? p.target : 0; out.busy = asleep;
    Tell(i, ai, at, U::Forward(t), out);
}// Goes where the host says. False: nothing is known yet.
bool Follow(int i, Il2CppObject* ai, P3& at) {
    Puppet& p = pup[i]; const net::FoeState& s = ses.foes[i]; float yaw;
    if (!ses.foeTrack[i].At(now, at, yaw)) return false;
    p.tamed = true;
    if (!p.on) { p.on = true; p.anim.clear(); p.glide = {}; LOG("net: enemy %d follows the host", i); }
    if (U::Enabled(ai)) U::SetEnabled(ai, false);
    if (Il2CppObject* ag = Ref(ai, F[i].agent); ag && U::Enabled(ag)) U::SetEnabled(ag, false);
    Il2CppObject* t = U::TransformOf(ai);
    p.glide.To(at, yaw, step);
    U::SetPos(t, To3(at));
    if (fb::trSetRot) { Quat q{0, std::sin(yaw / 2), 0, std::cos(yaw / 2)}; fb::trSetRot(t, &q); }
    if (!s.anim.empty() && (s.anim != p.anim || std::fabs(s.pace - p.paced) > 0.02f)) { p.anim = s.anim; p.paced = s.pace; Fade(i, ai, s.anim, s.pace); }
    return true;
}
void GuestFoe(int i, Il2CppObject* ec, Il2CppObject* go, Il2CppObject* ai, bool killed, bool control, bool& sees) {
    Puppet& p = pup[i]; pvp::Foe& e = pvp::foes[i];
    if (!go || !ai) return;
    const net::FoeState& s = ses.foes[i];
    if (killed) {                                       // here he lies, at the host he walks: he is back sooner
        p.on = false; if (!s.on) p.missing = 0; else if (!p.missing) p.missing = now;
        if (p.missing && now - p.missing > 8) { p.missing = 0; il2::At<float>(ec, e.timer) = il2::At<float>(ec, e.timerMax); LOG("net: enemy %d is back at the host", i); }
        return;
    }
    if (dead || now < calmAt) { p.on = false; if (dead) return; }              // the game shows the end by itself
    if (il2::At<bool>(ai, e.caught)) { if (now < calmAt + 1) return; il2::At<bool>(ai, e.caught) = false; }
    if (!s.on) { if (!p.missing) p.missing = now; if (U::ActiveSelf(go) && now > calmAt && now - p.missing > 0.7) { U::SetActive(go, false); p.on = false; } return; }
    p.missing = 0;
    if (!U::ActiveSelf(go)) U::SetActive(go, true);
    P3 at;
    if (!Follow(i, ai, at)) return;
    if (s.busy) return;                                 // he is with somebody else, or lies there asleep
    if (Il2CppObject* ey = Ref(ai, F[i].eyes); ey && !U::Enabled(ey) && !il2::At<bool>(ai, e.dying)) U::SetEnabled(ey, true);      // the game shuts his eyes when he has caught me; only his own head would open them again
    // ---- does he see me, does he have me?
    if (!control || hidden || God() || Invis()) return;
    sees = SeesMe(i, ai, at);
    const float reach = std::clamp(il2::At<float>(ai, e.reach), 1.1f, 3.4f);      // 3.2 in the game itself
    if (Touch(at, reach) && F[i].sensor) {
        il2::At<bool>(ai, F[i].ray) = true; catchBy = i; catchAt = now;
        LOG("net: caught by enemy %d at %.1f", i, world::Dist(at, wr::me));
        il2::Invoke(F[i].sensor, ai, nullptr);
    }
}
// ---- the spider mother: she sleeps until somebody comes to her cellar, sees only those who have gone in and catches whom she touches
struct { int go = -1, target = -1, running = -1, walking = -1, idle = -1, angry = -1, chasing = -1, hit = -1, eating = -1, close = -1, sc = -1, in = -1, mesh = -1, voice[3] = {-1, -1, -1}, hide = -1, box = -1, eyeChase = -1;
    void *k = nullptr; const MethodInfo *grab = nullptr, *mute = nullptr; } M;
uint32_t momH = 0; bool woken = false;
Il2CppObject* MomOf(Il2CppObject* go) {
    Il2CppObject* a = il2::GcGet(momH);
    if (il2::Alive(a)) return a;
    il2::GcFree(momH); momH = 0;
    Il2CppArray* l = go ? U::ComponentsIn(go, M.k, true, true) : nullptr;
    if (il2::ArrayLen(l) <= 0) return nullptr;
    a = (Il2CppObject*)l->items[0]; momH = il2::GcNew(a);
    return a;
}
bool InCellar(Il2CppObject* ai) { Il2CppObject* sc = Ref(ai, M.sc); return sc && il2::At<bool>(sc, M.in); }
// A friend has woken her: she gets up here too, unseen and unheard until I go down, as the game has it after somebody has left the cellar.
void Wake(Il2CppObject* go, Il2CppObject* ai) {
    U::SetActive(go, true);
    if (InCellar(ai)) return;
    Il2CppObject* sc = Ref(ai, M.sc); if (!sc) return;
    if (Il2CppObject* m = Ref(sc, M.mesh)) U::SetActive(m, false);
    for (int off : M.voice) if (Il2CppObject* v = off >= 0 ? Ref(sc, off) : nullptr; v && M.mute) { bool on = true; void* a[1] = {&on}; il2::Invoke(M.mute, v, a); }
    LOG("net: the spider mother is awake");
}
// She runs after a friend with her own chase as well, as fast as the difficulty of the host has it ("runs to a point" is 20 metres a second, whatever the difficulty).
// Her eyes stay open: she goes on looking for me, and whoever is nearer in her sight is her aim.
bool HuntMom(Il2CppObject* ai, Il2CppObject* ey, P3 to, bool seesMe, double memory) {
    Puppet& p = pup[2];
    Il2CppObject* t = SpotAt(p, to); if (!t) return false;
    const bool mine = ey && il2::At<bool>(ey, M.eyeChase);                       // the scream, the music and the fear of a chase after me
    if (!p.hunting) {
        if (il2::At<bool>(ai, M.chasing) && !seesMe) il2::Invoke(F[2].stop, ai, nullptr);
        il2::GcFree(p.own); p.own = il2::GcNew(Ref(ai, F[2].spot)); p.hunting = true;
        LOG("net: the spider mother goes for a friend");
    } else if (mine && !seesMe && now - p.seen[steam::Line().Me()] > memory) il2::Invoke(F[2].stop, ai, nullptr);
    il2::At<Il2CppObject*>(ai, F[2].spot) = t;
    il2::At<bool>(ai, M.chasing) = true;
    il2::At<bool>(ai, M.running) = il2::At<bool>(ai, M.idle) = il2::At<bool>(ai, M.walking) = false;
    if (ey) il2::At<float>(ey, F[2].unseen) = 0;           // she does not see me, that is no reason to give up
    if (Il2CppObject* sc = !seesMe && F[2].screen >= 0 && F[2].fear >= 0 ? Ref(ai, F[2].screen) : nullptr) il2::At<bool>(sc, F[2].fear) = false;
    return true;
}
void HostMom(Il2CppObject* st, Il2CppObject* go, Il2CppObject* ai, bool control, net::FoeState& out) {
    Puppet& p = pup[2];
    out.on = go && ai && U::ActiveInHierarchy(go);
    if (!out.on) { p.held = false; Calm(2, ai, true); p.target = 0; return; }
    if (Held(2, ai, out)) return;
    Il2CppObject *t = U::TransformOf(ai), *ey = Ref(ai, F[2].eyes); const V3 at = U::Pos(t); const P3 from = wr::To(at);
    const bool busy = il2::At<bool>(ai, M.hit) || il2::At<bool>(ai, M.eating), angry = il2::At<bool>(ai, M.angry), mine = control && !God() && !Invis() && InCellar(ai) && !il2::At<bool>(st, M.hide);
    if (!busy && !Frozen()) {
        const net::Id me = steam::Line().Me();
        const bool sees = mine && ((ey && il2::At<bool>(ey, F[2].seeing)) || il2::At<bool>(ai, M.close) || angry);
        const double memory = ey ? std::clamp(il2::At<float>(ey, F[2].keeps), 3.f, 20.f) : 6.0;
        if (angry) for (auto& [id, m] : ses.members) if (Friend(id) && !(m.pose.flags & net::PF_Hidden)) p.seen[id] = now;      // enraged she knows where everybody is
        const net::Id id = Choose(p, from, net::PF_SeenM, sees, il2::At<bool>(ai, M.chasing) && !p.hunting, memory);
        if (!id || id == me || !HuntMom(ai, ey, p.last[id], sees, memory)) Calm(2, ai, id == me);
    } else { if (p.hunting) { Calm(2, ai, true); il2::At<bool>(ai, M.chasing) = false; } p.target = 0; }
    out.chase = il2::At<bool>(ai, M.chasing); out.target = out.chase ? p.target : 0; out.busy = busy;
    Tell(2, ai, at, U::Forward(t), out);
}void GuestMom(Il2CppObject* st, Il2CppObject* go, Il2CppObject* ai, bool control, bool& sees) {
    Puppet& p = pup[2]; const net::FoeState& s = ses.foes[2];
    if (!go || !ai || dead) { p.on = false; return; }        // the game shows the end by itself
    if (il2::At<bool>(ai, M.eating)) { p.on = false; if (now < calmAt + 1) return; il2::At<bool>(ai, M.eating) = false; }
    if (!s.on) {
        if (!U::ActiveSelf(go)) { p.missing = 0; return; }
        if (!p.missing) p.missing = now;
        if (!woken) { woken = true; net::Event e; e.kind = net::WE_Wake; ses.Tell(e); LOG("net: told that the spider mother is awake"); }
        if (now - p.missing > 4) { U::SetActive(go, false); p.on = false; }                      // the host has none
        return;
    }
    p.missing = 0;
    if (!U::ActiveSelf(go)) Wake(go, ai);
    P3 at;
    if (!Follow(2, ai, at)) return;
    // ---- her eyes and the box around her work by themselves
    if (world::Dist(at, wr::me) > 14) il2::At<bool>(ai, M.close) = false;       // left over from the day before: nobody has walked out of the box
    if (s.busy || !control || God() || Invis() || !InCellar(ai) || il2::At<bool>(st, M.hide)) return;
    Il2CppObject* ey = Ref(ai, F[2].eyes);
    if (ey && !U::Enabled(ey)) U::SetEnabled(ey, true);
    if (Il2CppObject* box = now > calmAt ? Ref(ai, M.box) : nullptr; box && !U::ColliderEnabled(box)) U::SetColliderEnabled(box, true);      // shut when she has caught me; only her own head would open it again
    const bool look = ey && il2::At<bool>(ey, F[2].seeing), close = il2::At<bool>(ai, M.close);
    sees = look || close;
    if (look && close && !il2::At<bool>(ai, M.hit) && now > calmAt) { LOG("net: caught by the spider mother"); catchBy = 2; catchAt = now; il2::Invoke(M.grab, ai, nullptr); }
}
Il2CppObject* MomNow(Il2CppObject* st, Il2CppObject*& go) {
    go = nullptr; if (!F[2].good || !il2::Alive(st)) return nullptr;
    Il2CppObject* ec = Ref(st, pvp::O.psEC); go = ec ? Ref(ec, M.go) : nullptr;
    return MomOf(go);
}
void ApplyWake() {
    Il2CppObject *go, *ai = MomNow(il2::GcGet(levelH), go);
    if (ses.IsHost() && go && ai && !U::ActiveSelf(go)) Wake(go, ai);
}
// ---- somebody is caught
void TellCaught(Il2CppObject* st) {
    net::Event e; e.kind = net::WE_Caught; e.idx = 255; e.p = wr::me;
    Il2CppObject *ec = Ref(st, pvp::O.psEC), *mg = nullptr, *ais[net::kFoes] = {ec && pvp::ready ? pvp::AiOf(ec, pvp::foes[0]) : nullptr, ec && pvp::ready ? pvp::AiOf(ec, pvp::foes[1]) : nullptr, MomNow(st, mg)};
    float bd = 7.f;
    if (now - catchAt < 1) e.idx = catchBy;
    else for (int i = 0; i < net::kFoes; ++i) if (ais[i] && F[i].good && il2::At<bool>(ais[i], i < 2 ? pvp::foes[i].caught : M.eating)) if (float d = world::Dist(At3(ais[i]), wr::me); d < bd) { bd = d; e.idx = i; }      // the other one is stopped by the game as well
    if (e.idx < net::kFoes && ais[e.idx]) { Il2CppObject* t = U::TransformOf(ais[e.idx]); const V3 f = U::Forward(t); e.p = wr::To(U::Pos(t)); e.v = std::atan2(f.x, f.z); e.name = pup[e.idx].told; }
    ses.Tell(e); LOG("net: told that I am caught, by %d", e.idx);
}
void ApplyCaught(const net::Event& e, net::Id who) {
    Il2CppObject* st = il2::GcGet(levelH); if (!il2::Alive(st)) return;
    static const int cry = il2::FieldOffset(k_PlayerStatus, "SoundHurt");
    if (Il2CppObject* clip = m_PlayAt && cry >= 0 ? Ref(st, cry) : nullptr; il2::Alive(clip)) { V3 at = To3(e.p); float loud = 1; void* a[3] = {clip, &at, &loud}; il2::Invoke(m_PlayAt, nullptr, a); }
    if (!ses.IsHost() || e.idx < 0 || e.idx >= net::kFoes || !F[e.idx].good || !Rule(net::RB_Foes)) return;
    Il2CppObject *ec = Ref(st, pvp::O.psEC), *go = nullptr, *ai = nullptr;
    if (e.idx == 2) ai = MomNow(st, go);
    else if (ec && pvp::ready) { go = Ref(ec, pvp::foes[e.idx].go); ai = il2::At<bool>(ec, pvp::foes[e.idx].killed) ? nullptr : pvp::AiOf(ec, pvp::foes[e.idx]); }
    if (go && ai && U::ActiveInHierarchy(go) && !(e.idx < 2 && !pup[e.idx].held && il2::At<bool>(ai, pvp::foes[e.idx].caught))) Hold(e.idx, ai, e, who);      // caught: he is busy with me
}
// ---- a noise in the house of a guest: the enemy at the host has to hear it
void HearNoise(Il2CppObject* ec) {
    if (now < noiseT || !m_FindTag) return;
    noiseT = now + 0.25;
    for (int i = 0; i < 2; ++i) {
        Il2CppObject* ai = F[i].good && F[i].noise >= 0 && F[i].hush && pup[i].on ? pvp::AiOf(ec, pvp::foes[i]) : nullptr;
        Il2CppObject* tag = ai ? Ref(ai, F[i].noise) : nullptr; if (!tag) continue;
        void* a[1] = {tag}; Il2CppObject* o = il2::Invoke(m_FindTag, nullptr, a);
        if (!il2::Alive(o)) continue;
        net::Event e; e.kind = net::WE_Noise; e.idx = i; e.p = At3(o); ses.Tell(e);
        ++applying; il2::Invoke(F[i].hush, ai, nullptr); --applying;               // heard: nobody else takes it away here
    }
}
void ApplyNoise(const net::Event& e) {
    if (!ses.IsHost() || e.idx < 0 || e.idx > 1 || !F[e.idx].good || F[e.idx].noise < 0 || !m_SetTag || !fb::createGo) return;
    Il2CppObject* st = il2::GcGet(levelH); Il2CppObject* ec = il2::Alive(st) ? Ref(st, pvp::O.psEC) : nullptr; Il2CppObject* ai = ec && pvp::ready ? pvp::AiOf(ec, pvp::foes[e.idx]) : nullptr;
    Il2CppObject* tag = ai ? Ref(ai, F[e.idx].noise) : nullptr;
    if (!tag || pup[e.idx].held || pup[e.idx].hunting || il2::At<bool>(ai, pvp::foes[e.idx].chasing)) return;
    Il2CppObject* go = il2::New(U::C.GameObject); if (!go) return;
    fb::createGo(go, il2::Str("ZenClient Noise")); if (!il2::Alive(go)) return;
    U::SetPos(U::AnyTransform(go), To3(e.p)); void* a[1] = {tag}; il2::Invoke(m_SetTag, go, a);
    if (fb::destroy) fb::destroy(go, 12.f);                                        // he takes it away himself when he has been there
}
// Everybody enters at once, and somebody is always the first: until the host is in the house the enemies stand still.
bool Early() {
    auto it = ses.members.find(steam::Line().Host());
    return !ses.IsHost() && it != ses.members.end() && !(it->second.ready && it->second.run == ses.run.id) && now - levelAt < 60;
}
void Wait(int i, Il2CppObject* ai) {
    if (!il2::Alive(ai)) return;
    pup[i].tamed = true;
    if (U::Enabled(ai)) U::SetEnabled(ai, false);
    if (Il2CppObject* ag = Ref(ai, F[i].agent); ag && U::Enabled(ag)) U::SetEnabled(ag, false);
}
uint8_t Enemies(Il2CppObject* st, bool control) {       // the bits of my pose
    uint8_t bits = 0;
    Il2CppObject* ec = Ref(st, pvp::O.psEC);
    if (!ec || !pvp::ready || !Rule(net::RB_Foes)) return 0;
    net::FoeState out[net::kFoes];
    const bool host = ses.IsHost(), fresh = now - ses.foesAt < 2.5, early = !fresh && Early();
    for (int i = 0; i < 2; ++i) {
        if (!F[i].good) continue;
        Il2CppObject *go = Ref(ec, pvp::foes[i].go), *ai = pvp::AiOf(ec, pvp::foes[i]);
        const bool killed = il2::At<bool>(ec, pvp::foes[i].killed);
        animNow[i] = ai ? Ref(ai, F[i].anim) : nullptr;
        if (host) { Release(i, ai); HostFoe(i, go, ai, killed, control, out[i]); continue; }
        EndHold(i, ai); Calm(i, ai, false);              // I was the host a moment ago
        if (early) Wait(i, ai);
        else if (!fresh) Release(i, ai);
        else { bool sees = false; GuestFoe(i, ec, go, ai, killed, control, sees); if (sees) bits |= i ? net::PF_SeenD : net::PF_SeenG; }
    }
    if (F[2].good) {
        Il2CppObject *go, *ai = MomNow(st, go); animNow[2] = ai ? Ref(ai, F[2].anim) : nullptr;
        if (host) { Release(2, ai); HostMom(st, go, ai, control, out[2]); }
        else if (EndHold(2, ai), Calm(2, ai, false), early) Wait(2, ai);
        else if (!fresh) Release(2, ai);
        else { bool sees = false; GuestMom(st, go, ai, control, sees); if (sees) bits |= net::PF_SeenM; }
    }
    if (host) ses.Foes(out); else if (fresh) HearNoise(ec);
    return bits;
}
void FreeFoes() {
    Il2CppObject* st = il2::GcGet(levelH); Il2CppObject* ec = il2::Alive(st) ? Ref(st, pvp::O.psEC) : nullptr;
    for (int i = 0; i < 2; ++i) { Il2CppObject* ai = ec && pvp::ready ? pvp::AiOf(ec, pvp::foes[i]) : nullptr; Release(i, ai); EndHold(i, ai); Calm(i, ai, false); ClearFoe(i); animNow[i] = nullptr; }
    Il2CppObject *go, *ai = MomNow(st, go); Release(2, ai); EndHold(2, ai); Calm(2, ai, false);
    ClearFoe(2); animNow[2] = nullptr;
}

// ================================================================== the friends as they are seen
// A figure of simple bodies with one plain material. There is nothing solid in it: nobody bumps into a friend.
struct Shape { std::vector<V3> v; std::vector<int> t; };
Shape Lathe(std::initializer_list<std::pair<float, float>> rings, float flat = 1.f) {      // radius, height; from below
    Shape s; const int n = 14; int r = 0;
    for (auto& [rad, y] : rings) { for (int i = 0; i <= n; ++i) { const float a = i * 6.2831853f / n; s.v.push_back({std::cos(a) * rad, y, std::sin(a) * rad * flat}); } ++r; }
    for (int k = 0; k + 1 < r; ++k) for (int i = 0; i < n; ++i) { const int a = k * (n + 1) + i, b = a + n + 1; s.t.insert(s.t.end(), {a, b, a + 1, a + 1, b, b + 1}); }
    return s;
}
enum Part { BP_Body, BP_Head, BP_LegL, BP_LegR, BP_ArmL, BP_ArmR, BP_Hat, BP_Count };
struct { void *mesh = nullptr, *filter = nullptr, *render = nullptr, *mat = nullptr, *v3 = nullptr, *i32 = nullptr;
    const MethodInfo *mMesh = nullptr, *mVerts = nullptr, *mTris = nullptr, *mNormals = nullptr, *mBounds = nullptr, *mSetMesh = nullptr, *mGetMat = nullptr, *mSetMat = nullptr;
    void (*copy)(Il2CppObject*, Il2CppObject*) = nullptr; bool (*has)(Il2CppObject*, int) = nullptr; void (*color)(Il2CppObject*, int, Color*) = nullptr; void (*tex)(Il2CppObject*, int, Il2CppObject*) = nullptr;
    void (*keyword)(Il2CppObject*, Il2CppString*) = nullptr; int (*prop)(Il2CppString*) = nullptr; bool ok = false; } B;
struct Body { uint32_t go[BP_Count] = {}, mesh[BP_Count] = {}, mat[2] = {}; bool on = false, shown = false; net::Look look; float glow = -1, walk = 0, speed = 0, k = 1, wide = 1, fall = 0; double at = 0; };      // k: how many times bigger than drawn below
std::map<net::Id, Body> bodies; std::map<net::Id, net::Glide> glides; bool noBodies = false;
Il2CppObject* NewMesh(const Shape& s) {
    Il2CppObject* o = il2::New(B.mesh); bool ok = false;
    if (!o) return nullptr;
    il2::Invoke(B.mMesh, o, nullptr, &ok); if (!ok || !il2::Alive(o)) return nullptr;
    auto put = [&](void* k, const void* d, size_t n, size_t size, const MethodInfo* m) {
        Il2CppArray* a = il2::ArrayNew(k, n); if (!a) return false;
        memcpy(reinterpret_cast<uint8_t*>(a) + offsetof(Il2CppArray, items), d, n * size);
        void* p[1] = {a}; bool good = false; il2::Invoke(m, o, p, &good); return good;
    };
    if (!put(B.v3, s.v.data(), s.v.size(), sizeof(V3), B.mVerts) || !put(B.i32, s.t.data(), s.t.size(), 4, B.mTris)) { fb::destroy(o, 0.f); return nullptr; }
    il2::Invoke(B.mNormals, o, nullptr); il2::Invoke(B.mBounds, o, nullptr);
    return o;
}
void Paint(Body& b, const net::Look& l) {
    b.look = l; b.glow = g_cfg.netGlow;
    static int idCol = 0, idEm = 0; if (!idCol) { idCol = B.prop(il2::Str("_Color")); idEm = B.prop(il2::Str("_EmissionColor")); }
    for (int i = 0; i < 2; ++i) {
        Il2CppObject* m = il2::GcGet(b.mat[i]); if (!il2::Alive(m)) continue;
        const float k = i ? 0.45f : 1.f; Color c{l.col[0] / 255.f * k, l.col[1] / 255.f * k, l.col[2] / 255.f * k, 1.f};      // the second one, darker: legs and hat
        B.color(m, idCol, &c);
        if (B.has(m, idEm)) { if (B.keyword) B.keyword(m, il2::Str("_EMISSION")); Color e{c.r * b.glow, c.g * b.glow, c.b * b.glow, 1.f}; B.color(m, idEm, &e); }
    }
}
void FreeBody(Body& b) {
    for (auto* list : {b.go, b.mesh}) for (int i = 0; i < BP_Count; ++i) { Il2CppObject* o = il2::GcGet(list[i]); if (il2::Alive(o) && fb::destroy) fb::destroy(o, 0.f); il2::GcFree(list[i]); }
    for (uint32_t h : b.mat) { Il2CppObject* o = il2::GcGet(h); if (il2::Alive(o) && fb::destroy) fb::destroy(o, 0.f); il2::GcFree(h); }
    b = Body();
}
void FreeBodies() { for (auto& [k, b] : bodies) FreeBody(b); bodies.clear(); glides.clear(); }
uint32_t plainH = 0;
Il2CppObject* PlainMaterial() {                         // any material of the house that takes a colour
    if (Il2CppObject* m = il2::GcGet(plainH); il2::Alive(m)) return m;            // looked for once in a house: there are thousands
    il2::GcFree(plainH); plainH = 0;
    auto keep = [](Il2CppObject* m) { if (m) plainH = il2::GcNew(m); return m; };
    Il2CppArray* a = U::FindObjectsOfType(U::C.Renderer); const int id = B.prop(il2::Str("_Color")), em = B.prop(il2::Str("_EmissionColor")); Il2CppObject* any = nullptr;
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        Il2CppObject* m = il2::Invoke(B.mGetMat, a->items[i], nullptr);
        if (!il2::Alive(m) || !B.has(m, id)) continue;
        const std::string n = U::Name(m);
        if (n == "OldWood" || n == "WoodFine0072_3_S") return keep(m);              // solid ones that were already used for figures
        if (!any && B.has(m, em)) any = m;
    }
    return keep(any);
}
bool BuildBody(Body& b, const net::Look& l) {
    b.k = Size() * g_cfg.netTall; b.wide = g_cfg.netWide; b.at = now;
    Il2CppObject* src = PlainMaterial();
    if (!src) { LOG("net: no material for the figures"); return false; }
    const int idTex = B.prop(il2::Str("_MainTex")), idBump = B.prop(il2::Str("_BumpMap"));
    for (auto& h : b.mat) {
        Il2CppObject* m = il2::New(B.mat); if (!m) return false;
        B.copy(m, src); if (!il2::Alive(m)) return false;
        for (int id : {idTex, idBump}) if (B.has(m, id)) B.tex(m, id, nullptr);
        h = il2::GcNew(m);
    }
    Shape s[BP_Count];
    s[BP_Body] = Lathe({{0.f, 0.f}, {0.15f, 0.01f}, {0.17f, 0.10f}, {0.18f, 0.32f}, {0.20f, 0.50f}, {0.15f, 0.60f}, {0.06f, 0.65f}, {0.05f, 0.72f}, {0.f, 0.72f}}, 0.72f);
    s[BP_Head] = Lathe({{0.f, 0.f}, {0.07f, 0.015f}, {0.115f, 0.08f}, {0.125f, 0.14f}, {0.11f, 0.21f}, {0.06f, 0.26f}, {0.f, 0.275f}});
    s[BP_LegL] = s[BP_LegR] = Lathe({{0.f, -0.86f}, {0.075f, -0.85f}, {0.07f, -0.70f}, {0.075f, -0.42f}, {0.095f, -0.05f}, {0.06f, 0.02f}, {0.f, 0.03f}});
    s[BP_ArmL] = s[BP_ArmR] = Lathe({{0.f, -0.62f}, {0.05f, -0.60f}, {0.045f, -0.40f}, {0.055f, -0.08f}, {0.05f, 0.02f}, {0.f, 0.04f}});
    switch (l.shape) {
    case 1: s[BP_Hat] = Lathe({{0.19f, 0.f}, {0.19f, 0.02f}, {0.12f, 0.025f}, {0.115f, 0.24f}, {0.f, 0.24f}}); break;                        // a top hat
    case 2: s[BP_Hat] = Lathe({{0.135f, 0.f}, {0.10f, 0.12f}, {0.045f, 0.26f}, {0.f, 0.36f}}); break;                                       // a cap of a gnome
    case 3: s[BP_Hat] = Lathe({{0.11f, 0.02f}, {0.13f, 0.02f}, {0.15f, 0.13f}, {0.135f, 0.13f}, {0.115f, 0.04f}, {0.11f, 0.02f}}); break;      // a crown
    case 4: s[BP_Hat] = Lathe({{0.15f, 0.14f}, {0.18f, 0.14f}, {0.18f, 0.16f}, {0.15f, 0.16f}, {0.15f, 0.14f}}); break;                      // a halo
    }
    for (int i = 0; i < BP_Count; ++i) {
        if (s[i].v.empty()) continue;
        for (V3& v : s[i].v) v = {v.x * b.k * b.wide, v.y * b.k, v.z * b.k * b.wide};
        Il2CppObject *mesh = NewMesh(s[i]), *go = il2::New(U::C.GameObject);
        if (!mesh || !go) return false;
        b.mesh[i] = il2::GcNew(mesh);
        fb::createGo(go, il2::Str("ZenClient Friend")); if (!il2::Alive(go)) return false;
        b.go[i] = il2::GcNew(go);
        Il2CppObject *f = fb::addComp(go, il2::TypeObject(B.filter)), *r = fb::addComp(go, il2::TypeObject(B.render));
        if (!il2::Alive(f) || !il2::Alive(r)) return false;
        void *a[1] = {mesh}, *m[1] = {il2::GcGet(b.mat[i == BP_LegL || i == BP_LegR || i == BP_Hat])};
        il2::Invoke(B.mSetMesh, f, a); il2::Invoke(B.mSetMat, r, m);
    }
    b.on = b.shown = true; Paint(b, l);
    LOG("net: a figure is built, hat %d, %.2f high, eyes here at %.2f", l.shape, 1.81f * b.k, tall);
    return true;
}
void ShowBody(Body& b, bool on) { if (b.on && b.shown != on) { b.shown = on; for (uint32_t h : b.go) if (Il2CppObject* go = il2::GcGet(h); il2::Alive(go)) U::SetActive(go, on); } }
void MoveBody(Body& b, P3 p, float yaw, bool crouch, bool down, float dt, float speed) {
    const float k = b.k;
    b.fall += ((down ? 1.f : 0.f) - b.fall) * std::min(1.f, dt * (down ? 5.f : 12.f)); if (b.fall < 0.002f) b.fall = 0;      // caught: falls on the back and lies there
    const float lie = -1.5f * b.fall, cl = std::cos(lie), sl = std::sin(lie);
    b.speed += (speed / k - b.speed) * std::min(1.f, dt * 10); b.walk += dt * std::clamp(b.speed * 3.2f, 0.f, 14.f);
    const float s = std::sin(yaw), c = std::cos(yaw), amp = std::clamp(b.speed / 3.f, 0.f, 1.f) * 0.6f, sw = std::sin(b.walk) * amp, low = crouch ? 0.42f : 0.f;
    auto put = [&](int part, float side, float y, float ahead, float swing) {
        Il2CppObject *go = il2::GcGet(b.go[part]), *t = il2::Alive(go) ? U::AnyTransform(go) : nullptr; if (!il2::Alive(t)) return;
        y -= low; { const float y0 = y; y = y0 * cl - ahead * sl + 0.16f * b.fall; ahead = y0 * sl + ahead * cl; } swing += lie;
        U::SetPos(t, V3{p.x + (c * side * b.wide + s * ahead) * k, p.y + y * k, p.z + (c * ahead - s * side * b.wide) * k});
        const float sx = std::sin(swing / 2), cx = std::cos(swing / 2), sy = std::sin(yaw / 2), cy = std::cos(yaw / 2);
        Quat q{cy * sx, sy * cx, -sy * sx, cy * cx}; if (fb::trSetRot) fb::trSetRot(t, &q);
    };
    const float bob = std::fabs(std::cos(b.walk)) * amp * 0.05f;
    put(BP_Body, 0, 0.84f + bob, 0, crouch ? 0.35f : 0.05f * amp); put(BP_Head, 0, 1.53f + bob, crouch ? 0.22f : 0.f, 0); put(BP_Hat, 0, 1.53f + bob + 0.215f, crouch ? 0.22f : 0.f, 0);
    put(BP_LegL, -0.095f, 0.86f, 0, sw); put(BP_LegR, 0.095f, 0.86f, 0, -sw); put(BP_ArmL, -0.235f, 1.38f + bob, crouch ? 0.15f : 0.f, -sw * 0.8f); put(BP_ArmR, 0.235f, 1.38f + bob, crouch ? 0.15f : 0.f, sw * 0.8f);
}
std::vector<net::Figure> Figures(float dt) {
    std::vector<net::Figure> v;
    for (auto it = bodies.begin(); it != bodies.end();) if (!ses.members.count(it->first)) { FreeBody(it->second); it = bodies.erase(it); } else ++it;
    for (auto& [id, m] : ses.members) {
        P3 p; float yaw;
        const bool here = Playing() && m.ready && m.run == ses.run.id && m.hasPose && now - m.seen < 6 && m.track.At(now, p, yaw);
        const bool down = m.pose.flags & net::PF_Dead, gone = !down && (m.pose.flags & net::PF_Hidden);
        auto b = bodies.find(id);
        if (!here) { if (b != bodies.end()) ShowBody(b->second, false); continue; }
        glides[id].To(p, yaw, dt);
        net::Figure f; f.name = m.name; f.p = p; f.yaw = yaw; f.flags = m.pose.flags; f.held = m.pose.held < kGameItemCount ? m.pose.held : -1; f.look = m.look; f.k = Size() * g_cfg.netTall;
        const bool want = g_cfg.netFigure == 0 && B.ok && !noBodies && !gone;
        if (want && b != bodies.end() && (b->second.look.shape != m.look.shape || (now - b->second.at > 0.3 && (std::fabs(b->second.k / f.k - 1) > 0.02f || std::fabs(b->second.wide - g_cfg.netWide) > 0.02f)))) { FreeBody(b->second); bodies.erase(b); b = bodies.end(); }
        if (want && b == bodies.end()) { b = bodies.emplace(id, Body()).first; if (!BuildBody(b->second, m.look)) { FreeBody(b->second); bodies.erase(b); b = bodies.end(); noBodies = true; LOG("net: figures are drawn over the picture"); } }
        if (b != bodies.end()) {
            ShowBody(b->second, want);
            if (want) { if (memcmp(b->second.look.col, m.look.col, 3) || b->second.glow != g_cfg.netGlow) Paint(b->second, m.look); MoveBody(b->second, p, yaw, !down && (m.pose.flags & net::PF_Crouch), down, dt, down ? 0.f : m.track.Speed()); f.solid = true; }
        }
        v.push_back(std::move(f));
    }
    return v;
}

// ================================================================== starting, leaving
void ForgetLevel() {
    FreeFoes(); FreeBodies(); FreeThings();
    for (auto& d : doors) { il2::GcFree(d.h); il2::GcFree(d.go); } doors.clear();
    for (auto& s : spots) il2::GcFree(s.h); spots.clear();
    il2::GcFree(levelH); levelH = 0; levelScene = -1; based = false; heldNow = -1; dropAt = -10; missed = matched = 0; noBodies = false; dead = false; woken = false; catchAt = -10; house.clear(); dayNo = dayLast = 0; il2::GcFree(plainH); plainH = 0; il2::GcFree(momH); momH = 0;
}
int NewSeed() { LARGE_INTEGER q; QueryPerformanceCounter(&q); uint32_t v = (uint32_t)q.QuadPart * 2654435761u; return 1 + (int)((v >> 8) % 999999); }
// ---- the house belongs to the host: only they begin it anew, and then it begins for everybody
bool called = false;                                    // the host has begun a new run: my own house has to follow
double refusedAt = -10;
bool HostOnly() { return !called && able && ses.InRoom() && !ses.IsHost() && ses.run.id && armed == ses.run.id && !solo; }
void Refused() {
    if (now - refusedAt < 1.5) return;
    refusedAt = now; LOG("net: a guest cannot begin the house anew");
    Toast("Перезапустить дом может только хост", TK_Warning, TC_Game);
}
// Presses the game's own button. False: not now, it is tried again.
bool Start() {
    if (starting) return true;
    if (g_inGame && pvp::PauseAlive()) {
        if (pz::leaving) return false;
        starting = true; startAt = now; armed = ses.run.id; armedHost = ses.IsHost();
        pz::after.push_back([] { called = true; pz::Do(BA_Restart); called = false; });
    } else if (Il2CppObject* mm = g_inMenu ? il2::GcGet(g_mainMenuH) : nullptr; il2::Alive(mm)) {
        starting = true; startAt = now; armed = ses.run.id; armedHost = ses.IsHost();
        if (!pvp::PressPlay(mm, tries > 1)) { starting = false; return false; }
    } else return false;
    LOG("net: loading the house, host %d, run %u", ses.IsHost(), ses.run.id);
    return true;
}
// The host has pressed the button: everybody is told now, not when his house stands, and all load it at the same time.
void Announce(const char* how) {
    net::Run r; r.id = (uint32_t)NewSeed() << 10 ^ GetTickCount(); if (!r.id) r.id = 1;
    r.seed = nextSeed; r.rules = (g_cfg.netDoors ? net::RB_Doors : 0) | (g_cfg.netItems ? net::RB_Items : 0) | (g_cfg.netPuzzles ? net::RB_Puzzles : 0) | (g_cfg.netFoes ? net::RB_Foes : 0) | (g_cfg.netEscape ? net::RB_Escape : 0) | (g_cfg.netDays ? net::RB_Days : 0);
    for (int i = 0; i < net::kRunPrefCount; ++i) r.prefs.push_back({net::kRunPrefs[i], U::PrefHasKey(net::kRunPrefs[i]) ? RawPref(net::kRunPrefs[i]) : INT_MIN});
    ses.Begin(r); armed = r.id; armedHost = true;
    LOG("net: run %u begins (%s), seed %d, rules %d, %zu settings, difficulty %d", r.id, how, r.seed, r.rules, r.prefs.size(), r.prefs[0].second);
}
void Leaving(const char* how) {
    if (!able || !ses.InRoom() || !ses.IsHost() || pvp::On() || told) return;
    Announce(how); told = ses.run.id; starting = true; startAt = now;
}
// Every way to Restart Run ends here: the button of either pause menu, the key, the restart after being caught.
UpdateFn o_RestartP = nullptr;
void hk_RestartP(Il2CppObject* self, const MethodInfo* mi) {
    if (HostOnly()) { Refused(); return; }
    Leaving("again"); o_RestartP(self, mi);
}
UpdateFn o_PlayLoad = nullptr;
void hk_PlayLoad(Il2CppObject* self, const MethodInfo* mi) { Leaving("from the menu"); o_PlayLoad(self, mi); }
void NewLevel(Il2CppObject* st) {
    const uint32_t mine = told; told = 0; tries = 0; pz::again = false;
    ForgetLevel();
    levelH = il2::GcNew(st); levelAt = now; levelScene = Scene(); calmAt = 1e18; starting = false; solo = pvp::On();
    if (readRun) armed = readRun;
    readRun = 0;
    if (!ses.InRoom() || solo) return;
    if (ses.IsHost()) {
        if (!armedHost) { Event("Забег начат до комнаты: чтобы играть вместе, нажмите «Начать вместе»", TK_Warning); return; }
        if (mine && mine == ses.run.id) armed = mine;                             // everybody has been told already
        else Announce("the house stands");
    } else if (ses.run.id && armed == ses.run.id) house = ses.run.prefs;
    else if (ses.run.id) { pending = g_cfg.netAuto; waits = !pending; LOG("net: this house is of another run"); }
}
// The scripts of the level have run: now it is looked at, and from here on it is compared.
void Base(Il2CppObject* st) {
    based = true;
    if (!ses.run.id || armed != ses.run.id || solo) return;
    FindDoors(); FindSpots(true); ScanThings(false);
    if (Il2CppObject* pick = Ref(st, items::O.pick)) FindPrefabs(pick);
    LOG("net: the house is ready, doors %zu, marks %zu, things %zu", doors.size(), spots.size(), things.size());
    waits = pending = false;
    ses.Ready(ses.run.id);
    if (ses.IsHost()) nextSeed = NewSeed();             // for the next one
    Event(ses.IsHost() ? "Забег общий: друзья заходят вместе с вами" : "Вы в одном доме с друзьями", TK_Success);
}
void Apply(const net::Event& e) {
    const int bit = e.kind == net::WE_Door ? net::RB_Doors : e.kind == net::WE_ItemGone || e.kind == net::WE_ItemDrop ? net::RB_Items : e.kind == net::WE_Escape ? net::RB_Escape : e.kind == net::WE_Wake || e.kind == net::WE_Noise ? net::RB_Foes
        : e.kind == net::WE_Call && e.idx < (int)calls.size() && FoeCall(e.idx) ? net::RB_Foes : net::RB_Puzzles;
    if (!Playing() || !Rule(bit)) return;
    switch (e.kind) {
    case net::WE_Door: ApplyDoor(e); break;
    case net::WE_Flag: ApplyFlag(e); break;
    case net::WE_Call: ApplyCall(e); break;
    case net::WE_ItemGone: if (!TakeAway(e)) late.push_back({e, now + 5}); break;
    case net::WE_ItemDrop: ApplyDrop(e); break;
    case net::WE_Wake: ApplyWake(); break;
    case net::WE_Noise: ApplyNoise(e); break;
    case net::WE_Escape: {
        if (e.idx < 0 || e.idx > 3) break;
        void* k = il2::Class(GAME, "", "Escapes"); Il2CppArray* a = U::FindObjectsOfType(k); const MethodInfo* m = il2::Method(k, net::kExits[e.idx], 0);
        if (il2::ArrayLen(a) <= 0 || !m) { LOG("net: no way out here"); break; }
        bool ok = false; ++applying; il2::Invoke(m, a->items[0], nullptr, &ok); --applying;
        LOG("net: everybody escapes %s, ok=%d", net::kExitNames[e.idx], ok);
        break;
    }
    }
}
void Escaped(int exit) {
    if (applying || !Playing()) return;
    net::Event e; e.kind = net::WE_Escape; e.idx = exit; ses.Tell(e);
    Event(std::string("Побег ") + net::kExitNames[std::clamp(exit, 0, 3)], TK_Success);
}

// ================================================================== the room
void Notes() {
    for (auto& n : ses.TakeNotes()) {
        auto it = ses.members.find(n.who);
        const std::string who = it != ses.members.end() ? it->second.name : n.text;
        const uint8_t* col = it != ses.members.end() ? it->second.look.col : nullptr;
        switch (n.kind) {
        case net::NK_Joined: LOG("net: a friend is here"); Event(who + " в комнате", TK_Success); break;
        case net::NK_Left: {
            Event(who + " выходит из комнаты");
            break;
        }
        case net::NK_Version: Event(who + ": другая версия ZenClient" + (n.text.empty() ? "" : " (" + n.text + ")") + ", вместе играть не получится", TK_Error); break;
        case net::NK_Chat: Line(who, n.text, col, false, false); break;
        case net::NK_Ping: { net::PingView p; p.p = n.p; p.name = who; if (col) memcpy(p.col, col, 3); p.until = now + g_cfg.netPingTime; pings.push_back(p); if (pings.size() > 12) pings.erase(pings.begin()); break; }
        case net::NK_Start:
            LOG("net: the host has begun run %u, seed %d, %zu settings", ses.run.id, ses.run.seed, ses.run.prefs.size());
            pending = g_cfg.netAuto; waits = !pending; tries = 0; stuckAt = 0; FreeFoes(); FreeBodies();              // the old house is mine alone from now on
            Event(pending ? who + " начинает забег: загружаю тот же дом" : who + " начинает забег: нажмите «Войти в забег»", TK_Info);
            break;
        case net::NK_Stop: pending = waits = false; if (levelH) { FreeFoes(); FreeBodies(); } Event("Хост вышел в меню. Свой забег можно доиграть одному"); break;
        case net::NK_Host: Event(ses.IsHost() ? "Хост вышел: теперь комнату ведёте вы" : "Хост вышел: комнату ведёт " + (it != ses.members.end() ? it->second.name : std::string("другой игрок")), TK_Warning); break;
        case net::NK_Ready: Event(who + " в доме"); break;
        case net::NK_Event:
            if (n.e.kind == net::WE_Caught) {
                static const char* const kBy[] = {"Гренни поймала игрока ", "Дед поймал игрока ", "Паучиха поймала игрока "};
                if (Playing()) { Event(n.e.idx >= 0 && n.e.idx < net::kFoes ? kBy[n.e.idx] + who : who + ": смерть в доме", TK_Warning); ApplyCaught(n.e, n.who); }
                break;
            }
            if (n.e.kind == net::WE_Escape) Event(who + ": побег " + net::kExitNames[std::clamp(n.e.idx, 0, 3)], TK_Success); Apply(n.e); break;
        }
    }
}
void SteamNews() {
    steam::Event e;
    while (steam::Take(e)) switch (e.kind) {
        case steam::EV_Entered:
            nextSeed = NewSeed(); armedHost = false; armed = told = 0; pending = waits = false; chat.clear(); ++chatRev;
            if (levelH && steam::Line().Host() == steam::Line().Me()) Event("Комната открыта. Нажмите «Начать вместе», чтобы забег стал общим", TK_Success);
            else Event(steam::Line().Host() == steam::Line().Me() ? "Комната открыта: пригласите друзей и начните игру" : "Вы в комнате", TK_Success);
            break;
        case steam::EV_Failed: Say(e.text, TK_Error); break;
        case steam::EV_Left: ses.Close(); pending = waits = false; FreeFoes(); FreeBodies(); Say(e.text, TK_Warning); break;
        case steam::EV_Invited: inviteRoom = e.room; inviteFrom = e.text; inviteAt = now; if (g_cfg.netInvites) Say(e.text + " зовёт играть: вкладка «Друзья»", TK_Success); break;
        case steam::EV_Accepted: inviteRoom = 0; steam::Join(e.room); break;
    }
}
void LeaveRoom() {
    if (!steam::Room()) return;
    if (ses.IsHost() && ses.members.empty()) ses.Stop(); else if (ses.mine) ses.Ready(0);
    steam::Leave(); ses.Close(); pending = waits = false;
    FreeFoes(); FreeBodies();
    Say("Вы вышли из комнаты", TK_Success);
}
void Ping() {
    if (!ses.InRoom()) { Say("Метки видны друзьям в комнате: сначала соберите её во вкладке «Друзья»", TK_Warning); return; }
    Il2CppObject* cam = g_inGame ? U::MainCamera() : nullptr;
    if (!cam) return;
    Il2CppObject* t = U::TransformOf(cam); V3 ray[2] = {U::Pos(t), U::Forward(t)}, to = ray[0] + ray[1] * 3.f;
    alignas(16) uint8_t hit[96] = {}; int scene = 0;                          // RaycastHit begins with the point
    if (i_Ray && i_Ray(&scene, ray, 60.f, hit, ~(1 << 2), 1)) memcpy(&to, hit, sizeof to);
    const P3 p = wr::To(to);
    ses.Ping(p);
    net::PingView v; v.p = p; v.name = "Вы"; memcpy(v.col, ses.look.col, 3); v.until = now + g_cfg.netPingTime; pings.push_back(v);
}
void Do(int act, net::Id id, const std::string& text) {
    auto ready = [&] { if (steam::State() == net::SS_Ready) return true; Say(steam::Why(), TK_Error); return false; };
    switch (act) {
    case NT_Create: if (ready()) { access = g_cfg.netAccess; if (!steam::Create(access, g_cfg.netSize)) Say("Steam занят: попробуйте ещё раз", TK_Warning); } break;
    case NT_Join: if (ready()) { inviteRoom = 0; if (ses.InRoom()) LeaveRoom(); if (!steam::Join(id)) Say("Steam занят: попробуйте ещё раз", TK_Warning); } break;
    case NT_Code: if (const net::Id r = net::RoomOf(text)) Do(NT_Join, r, ""); else Say("Это не код комнаты: в нём 8 знаков, например " + net::CodeOf(0x0186000012345678ull), TK_Error); break;
    case NT_Leave: LeaveRoom(); break;
    case NT_Invite: if (ready()) Say(steam::Invite(id) ? "Приглашение отправлено" : "Сначала откройте комнату", steam::Room() ? TK_Success : TK_Warning); break;
    case NT_Overlay: if (ready() && !steam::InviteWindow()) Say("Окно Steam недоступно: пригласите из списка", TK_Warning); break;
    case NT_Refuse: inviteRoom = 0; break;
    case NT_Chat: if (ses.InRoom()) { const std::string t = net::CleanText(text, 160); if (!t.empty()) { ses.Chat(t); Line(ses.name, t, ses.look.col, true, false); } } break;
    case NT_Ping: Ping(); break;
    case NT_Start:
        if (!able) { Say("Общий забег не работает с этой версией игры", TK_Error); break; }
        if (!ses.InRoom()) break;
        if (pvp::On()) { Say("Сначала выйдите из режима с Дедом: он только для одного", TK_Warning); break; }
        if (!ses.IsHost() && !ses.run.id) { Say("Забег начинает хост комнаты", TK_Info); break; }
        if (HostOnly() && Playing()) { Say("Вы уже в доме хоста", TK_Info); break; }
        waits = false; pending = true; break;
    }
}
// The pictures of those who are shown, one in a frame.
std::map<net::Id, std::shared_ptr<const net::Picture>> pictures; std::map<net::Id, double> askedAt; int listRev = 0;
void Pictures(bool shown) {
    if (!shown || steam::State() != net::SS_Ready || pictures.size() > 200) return;
    auto need = [](net::Id id) { if (!id || pictures.count(id)) return false; auto it = askedAt.find(id); return it == askedAt.end() || now - it->second > 5; };
    net::Id id = need(steam::Line().Me()) ? steam::Line().Me() : 0;
    if (!id) for (auto& [k, m] : ses.members) if (need(k)) { id = k; break; }
    if (!id) for (auto& f : friends) if (f.state && need(f.id)) { id = f.id; break; }
    if (!id) return;
    askedAt[id] = now;
    if (auto p = steam::PictureOf(id)) { pictures[id] = p; ++listRev; }
}
// ---- what all this costs, for the log
struct { double all = 0, net = 0, worst = 0, from = 0; int frames = 0; } cost;
void Spent(double net, double all) {                    // milliseconds of one frame
    if (!ses.InRoom()) { cost = {}; return; }
    if (!cost.frames) cost.from = now;
    ++cost.frames; cost.net += net; cost.all += all; cost.worst = std::max(cost.worst, all);
    if (now - cost.from < 30) return;
    LOG("net: %.0f fps; ZenClient takes %.2f ms of a frame (at worst %.1f), playing together %.2f ms of it; %s", cost.frames / (now - cost.from), cost.all / cost.frames, cost.worst, cost.net / cost.frames, Playing() ? "in the house" : "in the menu");
    cost = {};
}
void Publish(float dt) {
    std::vector<net::Figure> fig = ses.InRoom() ? Figures(dt) : std::vector<net::Figure>();
    pings.erase(std::remove_if(pings.begin(), pings.end(), [](auto& p) { return p.until < now; }), pings.end());
    static int sentRev = -1;
    const bool slow = now >= viewT; if (slow) viewT = now + 0.2;
    std::vector<net::MemberView> list;
    if (slow && ses.InRoom()) {
        const net::Id host = steam::Line().Host();
        net::MemberView me; me.id = steam::Line().Me(); me.name = ses.name; me.version = ses.version; me.me = me.hello = true; me.host = me.id == host; me.inRun = me.ready = Playing(); me.held = heldNow; me.look = ses.look; me.day = g_snap.day;
        list.push_back(me);
        for (auto& [id, m] : ses.members) {
            net::MemberView x; x.id = id; x.name = m.name; x.version = m.version; x.host = id == host; x.fits = m.fits; x.hello = m.hello; x.ready = m.ready; x.inRun = m.ready && ses.run.id && m.run == ses.run.id; x.ping = m.ping < 0 ? -1 : (int)m.ping;
            x.held = m.pose.held < kGameItemCount ? m.pose.held : -1; x.day = m.pose.day; x.flags = m.pose.flags; x.look = m.look; x.dist = Playing() && x.inRun && m.hasPose ? world::Dist(m.pose.p, wr::me) : -1;
            list.push_back(x);
        }
    }
    std::lock_guard<std::mutex> lk(net::g_net.m);
    auto& s = net::g_net;
    s.clock = now; s.figures = std::move(fig); s.pings = pings;
    if (s.chatRev != chatRev) { s.chatRev = chatRev; s.chat.assign(chat.begin(), chat.end()); }
    if (!slow) return;
    s.steam = steam::State(); s.why = steam::Why(); s.me = ses.name; s.room = ses.InRoom(); s.host = ses.IsHost(); s.busy = steam::Busy(); s.roomId = steam::Room(); s.access = access; s.code = net::CodeOf(steam::Room());
    s.members = std::move(list); s.size = steam::Size(); s.meId = steam::Line().Me(); s.endless = ses.run.id ? Rule(net::RB_Days) : ses.IsHost() && g_cfg.netDays; ++s.rev; if (sentRev != listRev) { sentRev = listRev; s.friends = friends; s.pictures = pictures; } s.run = ses.run.id != 0; s.inRun = Playing(); s.starting = starting || pending; s.waits = waits; s.able = able; s.differs = missed >= 3 && missed > matched; s.foes = Playing() && Rule(net::RB_Foes);
    s.inviteRoom = inviteRoom; s.inviteFrom = inviteFrom; s.shared = carried;
}

// ================================================================== the beginning
void Resolve() {
    inited = true;
    const char *core = "UnityEngine.CoreModule.dll";
    // ---- doors
    D.k = il2::Class(GAME, "", "AnimatedStuff"); D.open = D.k ? il2::FieldOffset(D.k, "OpenName") : -1; D.closed = D.k ? il2::FieldOffset(D.k, "ClosedName") : -1;
    D.mOpen = il2::Method(D.k, "OpenAction", 0); D.mClose = il2::Method(D.k, "CloseAction", 0);
    if (D.open < 0 || D.closed < 0 || !D.mOpen || !D.mClose) D.k = nullptr;
    // ---- flags, calls
    int nf = 0, nc = 0;
    flags.assign(net::kFlagCount, {}); calls.assign(net::kCallCount, {});
    for (int i = 0; i < net::kFlagCount; ++i) {
        const net::FlagDef& d = net::kFlags[i]; Flag& f = flags[i];
        f.k = il2::Class(GAME, "", d.cls); if (!f.k) { LOG("net: no class %s", d.cls); continue; }
        f.off = il2::FieldOffset(f.k, d.field); f.on = d.on ? il2::Method(f.k, d.on, 0) : nullptr; f.no = d.off ? il2::Method(f.k, d.off, 0) : nullptr; f.gate = d.gate ? il2::FieldOffset(f.k, d.gate) : -1;
        f.good = f.off >= 0 && (!d.on || f.on) && (!d.off || f.no) && (!d.gate || f.gate >= 0);
        if (f.good) ++nf; else LOG("net: %s.%s does not fit", d.cls, d.field);
    }
    for (int i = 0; i < net::kCallCount; ++i) {
        const net::CallDef& d = net::kCalls[i]; CallAt& c = calls[i];
        c.k = il2::Class(GAME, "", d.cls); c.m = c.k ? il2::Method(c.k, d.method, 0) : nullptr; c.guard = c.k && d.guard ? il2::FieldOffset(c.k, d.guard) : -1;
        c.good = c.m && il2::MethodReturnsVoid(c.m) && (!d.guard || c.guard >= 0);
        if (c.good && i >= 2) c.good = Hook(c.m->methodPointer, CallHook(i, std::make_integer_sequence<int, 64>()), &o_Call[i]);        // the first two: pvp::Shot
        if (c.good) ++nc; else LOG("net: %s.%s does not fit", d.cls, d.method);
    }
    // ---- things
    I.spawn = il2::Class(GAME, "", "ItemSpawn"); I.count = I.spawn ? il2::FieldOffset(I.spawn, "CountItem") : -1;
    I.prefab = il2::FieldOffset(il2::Class(GAME, "", "Inventory"), "ItemsPrefab"); I.number = il2::FieldOffset(il2::Class(GAME, "", "ItemDefs"), "itemInt");
    i_Make = reinterpret_cast<decltype(i_Make)>(il2::ResolveICall("UnityEngine.Object::Internal_InstantiateSingle_Injected(UnityEngine.Object,UnityEngine.Vector3&,UnityEngine.Quaternion&)"));
    if (void* f = il2::Fn(k_MainMenu, "PlayLoad", 0)) Hook(f, reinterpret_cast<void*>(&hk_PlayLoad), &o_PlayLoad);
    if (void* k = il2::Class(GAME, "", "Paused")) if (void* f = il2::Fn(k, "RestartP", 0)) Hook(f, reinterpret_cast<void*>(&hk_RestartP), &o_RestartP);
    if (!o_RestartP) LOG("net: Restart Run of the game is not seen");
    if (!o_PlayLoad) LOG("net: the start of the menu is not seen: friends are told when the house stands");
    if (void* k = il2::Class(GAME, "", "Days")) if (void* f = il2::Fn(k, "DoorsClose", 0)) Hook(f, reinterpret_cast<void*>(&hk_DoorsClose), &o_DoorsClose);
    // ---- the order of the things
    int nl = 0;
    nl += Hook(il2::ResolveICall("UnityEngine.Random::RandomRangeInt(System.Int32,System.Int32)"), reinterpret_cast<void*>(&hk_RandInt), &o_RandInt);
    nl += Hook(il2::ResolveICall("UnityEngine.Random::Range(System.Single,System.Single)"), reinterpret_cast<void*>(&hk_RandFloat), &o_RandFloat);
    if (nl == 2) {
        void* h[] = {reinterpret_cast<void*>(&hk_Layer<0>), reinterpret_cast<void*>(&hk_Layer<1>), reinterpret_cast<void*>(&hk_Layer<2>)};
        for (size_t i = 0; i < std::size(kLayers); ++i) if (void* k = il2::Class(GAME, "", kLayers[i])) nl += Hook(il2::Fn(k, "Start", 0), h[i], &o_Layer[i]);
    }
    // ---- enemies
    void* an = il2::Class("UnityEngine.AnimationModule.dll", "UnityEngine", "Animation"); m_Fade = il2::Method(an, "CrossFade", 1);
    const bool h1 = Hook(il2::ResolveICall("UnityEngine.Animation::CrossFade(System.String,System.Single,UnityEngine.PlayMode)"), reinterpret_cast<void*>(&hk_Fade), &o_Fade);
    const bool h2 = Hook(il2::ResolveICall("UnityEngine.Animation::Play(System.String,UnityEngine.PlayMode)"), reinterpret_cast<void*>(&hk_Play), &o_Play);
    for (int i = 0; i < 2; ++i) {
        void *k = il2::Class(GAME, "", i ? "AI_Grandpa" : "AI_Granny"), *e = il2::Class(GAME, "", i ? "Eyes_Grandpa" : "Eyes_Granny"); FoeOff& f = F[i];
        if (!k) continue;
        f.anim = il2::FieldOffset(k, "Anim"); f.agent = il2::FieldOffset(k, "Agent"); f.eyes = il2::FieldOffset(k, "EnemyVision"); f.ray = il2::FieldOffset(k, "PlayerTouchedRay");
        f.seeing = e ? il2::FieldOffset(e, "Seeing") : -1; f.sensor = il2::Method(k, "SensorPlayer", 0);
        f.spot = il2::FieldOffset(k, "PlayerSpot"); f.noise = il2::FieldOffset(k, "NoiseObjectTag"); f.screen = il2::FieldOffset(k, "ScreenEffects"); if (void* sc = il2::Class(GAME, "", "ScreenEffects")) f.fear = il2::FieldOffset(sc, "NormalSee");
        f.unseen = e ? il2::FieldOffset(e, "TimerStopVision") : -1; f.keeps = e ? il2::FieldOffset(e, "MaxVisionConvinced") : -1;
        f.stop = il2::Method(k, "StopChase", 0); f.halt = il2::Method(k, "StopAI", 0); f.again = il2::Method(k, "ResetAIDecision", 0); f.hush = il2::Method(k, "MurderNoiseObjs", 0);
        f.good = f.anim >= 0 && f.agent >= 0 && f.eyes >= 0 && f.ray >= 0 && f.spot >= 0 && f.sensor && f.stop && f.halt && f.again;
    }
    if (void *k = il2::Class(GAME, "", "AI_MomSpider"), *e = il2::Class(GAME, "", "Eyes_MomSpider"), *sc = il2::Class(GAME, "", "Enter_SC"); k && e && sc) {
        FoeOff& f = F[2]; bool ok = true; auto at = [&](int& o, void* c, const char* n) { o = il2::FieldOffset(c, n); if (o < 0) { ok = false; LOG("net: the spider mother has no %s", n); } };
        at(f.anim, k, "Anim"); at(f.agent, k, "Agent"); at(f.eyes, k, "Eyes"); at(f.seeing, e, "Seeing"); at(M.go, il2::Class(GAME, "", "EnemyController"), "MomSpider"); at(M.target, k, "CurrentTarget"); at(M.running, k, "RunningToPoint"); at(f.spot, k, "Player"); at(f.unseen, e, "TimerStopVision"); at(f.keeps, e, "MaxVisionConvinced"); at(M.eyeChase, e, "IsChasing"); at(M.box, k, "BC"); f.screen = il2::FieldOffset(k, "ScreenEffects"); f.fear = F[0].fear; f.stop = il2::Method(k, "StopChase", 0); at(M.walking, k, "IsWalking"); at(M.idle, k, "IsIdle");
        at(M.angry, k, "IsAngry"); at(M.chasing, k, "IsChasing"); at(M.hit, k, "IsHit"); at(M.eating, k, "IsEating"); at(M.close, k, "PlayerClose"); at(M.sc, k, "SC");
        at(M.in, sc, "Entered_SC"); at(M.mesh, sc, "MomMesh"); at(M.voice[0], sc, "Mom1"); at(M.voice[1], sc, "Mom2"); at(M.voice[2], sc, "Mom3"); at(M.hide, il2::Class(GAME, "", "PlayerStatus"), "HidingFromMom");
        M.k = k; M.grab = il2::Method(k, "MomCaughtPlayer", 0);
        M.mute = il2::Method(il2::Class("UnityEngine.AudioModule.dll", "UnityEngine", "AudioSource"), "set_mute", 1);
        f.good = ok && M.grab && f.stop;
    }
    { void *as = il2::Class("UnityEngine.AnimationModule.dll", "UnityEngine", "AnimationState"), *au = il2::Class("UnityEngine.AudioModule.dll", "UnityEngine", "AudioSource");
      M_State = il2::Method(an, "get_Item", 1); M_Speed = il2::Method(as, "set_speed", 1); m_Pace = il2::Method(as, "get_speed", 0); m_PlayAt = il2::Method(au, "PlayClipAtPoint", 3);
      m_FindTag = il2::Method(U::C.GameObject, "FindWithTag", 1); m_SetTag = il2::Method(U::C.GameObject, "set_tag", 1); }
    i_Around = reinterpret_cast<decltype(i_Around)>(il2::ResolveICall("UnityEngine.Physics::OverlapSphere_Internal_Injected(UnityEngine.PhysicsScene&,UnityEngine.Vector3&,System.Single,System.Int32,UnityEngine.QueryTriggerInteraction)"));
    if (!i_Around) i_Around = reinterpret_cast<decltype(i_Around)>(il2::ResolveICall("UnityEngine.Physics::OverlapSphere_Internal_Injected"));
    i_RayTest = reinterpret_cast<decltype(i_RayTest)>(il2::ResolveICall("UnityEngine.PhysicsScene::Internal_RaycastTest_Injected(UnityEngine.PhysicsScene&,UnityEngine.Ray&,System.Single,System.Int32,UnityEngine.QueryTriggerInteraction)"));
    i_Ray = reinterpret_cast<decltype(i_Ray)>(il2::ResolveICall("UnityEngine.PhysicsScene::Internal_Raycast_Injected(UnityEngine.PhysicsScene&,UnityEngine.Ray&,System.Single,UnityEngine.RaycastHit&,System.Int32,UnityEngine.QueryTriggerInteraction)"));
    // ---- figures
    B.mesh = il2::Class(core, "UnityEngine", "Mesh"); B.filter = il2::Class(core, "UnityEngine", "MeshFilter"); B.render = il2::Class(core, "UnityEngine", "MeshRenderer"); B.mat = il2::Class(core, "UnityEngine", "Material");
    B.v3 = il2::Class(core, "UnityEngine", "Vector3"); B.i32 = il2::Class("mscorlib.dll", "System", "Int32");
    B.mMesh = il2::Method(B.mesh, ".ctor", 0); B.mVerts = il2::Method(B.mesh, "set_vertices", 1); B.mTris = il2::Method(B.mesh, "set_triangles", 1); B.mNormals = il2::Method(B.mesh, "RecalculateNormals", 0); B.mBounds = il2::Method(B.mesh, "RecalculateBounds", 0);
    B.mSetMesh = il2::Method(B.filter, "set_sharedMesh", 1); B.mGetMat = il2::Method(U::C.Renderer, "get_sharedMaterial", 0); B.mSetMat = il2::Method(U::C.Renderer, "set_sharedMaterial", 1);
    B.copy = reinterpret_cast<decltype(B.copy)>(il2::ResolveICall("UnityEngine.Material::CreateWithMaterial(UnityEngine.Material,UnityEngine.Material)"));
    B.has = reinterpret_cast<decltype(B.has)>(il2::ResolveICall("UnityEngine.Material::HasProperty(System.Int32)"));
    B.color = reinterpret_cast<decltype(B.color)>(il2::ResolveICall("UnityEngine.Material::SetColorImpl_Injected(System.Int32,UnityEngine.Color&)"));
    B.tex = reinterpret_cast<decltype(B.tex)>(il2::ResolveICall("UnityEngine.Material::SetTextureImpl(System.Int32,UnityEngine.Texture)"));
    B.keyword = reinterpret_cast<decltype(B.keyword)>(il2::ResolveICall("UnityEngine.Material::EnableKeyword(System.String)"));
    B.prop = reinterpret_cast<decltype(B.prop)>(il2::ResolveICall("UnityEngine.Shader::PropertyToID(System.String)"));
    B.ok = B.mesh && B.filter && B.render && B.mat && B.v3 && B.i32 && B.mMesh && B.mVerts && B.mTris && B.mNormals && B.mBounds && B.mSetMesh && B.mGetMat && B.mSetMat && B.copy && B.has && B.color && B.tex && B.prop && fb::createGo && fb::addComp && fb::destroy && il2::HasArrays();
    able = pvp::ready && items::ready && pvp::o_GetInt1 && pvp::o_SetInt;
    LOG("net: able=%d doors=%d flags=%d/%d calls=%d/%d things=%d%d%d%d order=%d/5 anim=%d%d enemies=%d%d%d ray=%d%d figures=%d pace=%d%d%d noise=%d%d near=%d cry=%d", able, D.k != nullptr, nf, net::kFlagCount, nc, net::kCallCount, I.spawn != nullptr, I.count >= 0, I.prefab >= 0 && I.number >= 0, i_Make != nullptr,
        nl, h1, h2, F[0].good, F[1].good, F[2].good, i_RayTest != nullptr, i_Ray != nullptr, B.ok, M_State != nullptr, M_Speed != nullptr, m_Pace != nullptr, m_FindTag != nullptr, m_SetTag != nullptr, i_Around != nullptr, m_PlayAt != nullptr);
}
void* Find(const char* name) { return reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"steam_api64.dll"), name)); }
bool Wants() { return ses.InRoom(); }                   // the camera is needed for the names

// ---- days without an end. The game ends the run when Days.StartNew is called on the last day, and only then. So its own number is held at 3: every
// caught player gets a new morning (4 for a moment, 3 again long before the game reads it, 2 s later). The real number is counted here.
constexpr int kHeldDay = 3;
bool Endless() { return Playing() && Rule(net::RB_Days) && dayNo > 0; }
void WatchDays(Il2CppObject* st) {
    Il2CppObject* days = pvp::O.psDays >= 0 && off_curDay >= 0 ? Ref(st, pvp::O.psDays) : nullptr;
    if (!days || !Rule(net::RB_Days)) { dayNo = dayLast = 0; return; }
    float& f = il2::At<float>(days, off_curDay); const int cur = (int)std::lround(f);
    if (cur <= 0) return;                               // the first morning has not begun
    if (!dayLast) dayNo = cur; else if (cur > dayLast) { dayNo += cur - dayLast; LOG("net: day %d, the days do not end", dayNo); if (dayNo > kHeldDay) Event("День " + std::to_string(dayNo) + ": дни бесконечны, играем дальше", TK_Info); }
    if (cur > kHeldDay) f = (float)kHeldDay;
    dayLast = std::min(cur, kHeldDay);
}
void Tick() {
    static const double freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return (double)f.QuadPart; }();
    LARGE_INTEGER q; QueryPerformanceCounter(&q); const double t = q.QuadPart / freq; const float dt = now > 0 ? (float)std::min(t - now, 0.25) : 0.f;
    now = t; step = dt;
    if (g_inMenu && !g_inGame) menuScene = Scene();
    if (!attached) {
        if (now < findAt) return;
        findAt = now + 2;
        if (!GetModuleHandleW(L"steam_api64.dll")) { std::lock_guard<std::mutex> lk(net::g_net.m); net::g_net.why = "Игра ещё не подключилась к Steam"; return; }
        attached = true; std::string miss;
        const bool ok = steam::Attach(Find, miss), hook = ok && Hook(steam::NextTarget(), reinterpret_cast<void*>(&steam::hk_Next), &steam::o_Next);
        LOG("net: steam functions %s%s, hook %d", ok ? "ok" : "missing: ", miss.c_str(), hook);
    }
    steam::Tick(now);
    SteamNews();
    if (ses.InRoom() && !inited) Resolve();
    MyLook();
    // ---- the things in the hands of those who are about to be removed from the list
    std::map<net::Id, std::pair<int, P3>> had;
    if (Playing() && ses.IsHost()) for (auto& [id, m] : ses.members) if (m.ready && m.run == ses.run.id && m.hasPose && m.pose.held != 255) had[id] = {m.pose.held, m.pose.p};
    ses.Tick(now);
    for (auto& [id, h] : had) if (!ses.members.count(id)) LeaveBehind(h.first, h.second);

    // ---- which level is this?
    Il2CppObject *st = g_inGame ? items::Status() : nullptr, *was = il2::GcGet(levelH);
    if (!il2::Alive(st)) st = nullptr;
    if (levelH && !il2::Alive(was)) {
        const bool shared = ses.mine != 0;
        ForgetLevel();
        if (shared && ses.InRoom()) ses.Ready(0);
    }
    if (told && (!ses.IsHost() || told != ses.run.id)) told = 0;
    if (g_inMenu || !st || pz::leaving) { armed = ses.IsHost() ? told : ses.run.id; armedHost = ses.IsHost(); }
    if (pz::leaving && pz::again && st) { pz::again = false; Leaving("again"); }
    if (g_inMenu && !g_inGame && ses.IsHost() && ses.run.id && !starting && std::none_of(ses.members.begin(), ses.members.end(), [](auto& m) { return m.second.ready && m.second.run == ses.run.id; })) { ses.Stop(); LOG("net: nobody is in the run any more"); }
    if (st && il2::GcGet(levelH) != st) NewLevel(st);
    if (pvp::On() && ses.mine) { ses.Ready(0); if (ses.IsHost()) ses.Stop(); solo = true; FreeFoes(); FreeBodies(); }
    if (starting && !ses.IsHost() && ((g_inMenu && !g_inGame) || (st && il2::GcGet(levelH) == st && !pz::leaving)) && ses.InRoom() && ses.run.id && tries < 3 && now - startAt > 15) { starting = false; pending = true; LOG("net: the house has not begun, once more"); }
    if (starting && now - startAt > 90) { starting = false; if (told) { told = 0; ses.Stop(); } Say("Дом не загрузился. Попробуйте ещё раз", TK_Error); }
    if (st && levelH && !based && now - levelAt > 0.6) Base(st);
    Notes();
    if (pending && ses.InRoom() && able) {
        if (Start()) { pending = false; stuckAt = 0; ++tries; }
        else if (!stuckAt) stuckAt = now;
        else if (stuckAt > 0 && now - stuckAt > 5) { stuckAt = -1; LOG("net: cannot enter yet: menu %d, in the house %d, leaving %d, scene %d", g_inMenu, g_inGame, pz::leaving, Scene()); Say("Забег уже идёт: вы войдёте, как только откроется главное меню или дом", TK_Warning); }
    } else if (!ses.InRoom()) pending = false;

    // ---- the shared house
    uint8_t bits = 0;
    if (st && Playing()) {
        WatchDays(st);
        const bool ctl = wr::Control();
        const bool d = il2::At<bool>(st, off_killed) || (pvp::O.psJump >= 0 && il2::At<bool>(st, pvp::O.psJump));
        if (d) { if (!dead) TellCaught(st); dead = true; calmAt = 1e18; }
        if (ctl && !d) aliveAt = wr::me;
        if (ctl && !d) { if (calmAt > 1e17) calmAt = now + 1.5; dead = false; }
        hidden = false; for (int off : pvp::O.psHide) if (off >= 0) hidden |= il2::At<bool>(st, off);
        Il2CppObject* pl = il2::GcGet(g_playerH); low = il2::Alive(pl) && off_crouched >= 0 && il2::At<bool>(pl, off_crouched);
        upright = ctl && !d && !low && !hidden ? upright + dt : 0;
        if (Il2CppObject* cam = upright > 1 ? U::MainCamera() : nullptr) if (const float h = U::Pos(U::TransformOf(cam)).y - wr::me.y; h > 1.2f && h < 5.f) {
            tall += (h - tall) * std::min(1.f, dt * 2); settled = std::fabs(h - tall) < 0.06f ? settled + dt : 0;
            if (upright > 3 && settled > 2 && (!sizedOnce || std::fabs(tall - sized) > 0.25f)) { sizedOnce = true; sized = tall; }
        } else settled = 0;
        if (now >= doorT) { doorT = now + 0.1; WatchDoors(); }
        if (now >= flagT) { flagT = now + 0.1; WatchFlags(); }
        if (now >= seekT) { seekT = now + 0.7; FindSpots(false); }
        WatchThings(); ApplyLate();
        bits = Enemies(st, ctl && !dead);
        net::Pose p; p.p = wr::me; p.yaw = wr::yaw; p.held = heldNow < 0 ? 255 : (uint8_t)heldNow; p.day = (uint8_t)std::clamp(g_snap.day, 0, 250);
        static P3 at; static double moved = 0; if (world::Dist(at, wr::me) > 0.02f) { at = wr::me; moved = now; }
        p.flags = bits | (now - moved < 0.2 ? net::PF_Moving : 0) | (dead ? net::PF_Dead : 0) | ((!ctl && !dead) || hidden ? net::PF_Hidden : 0) | (U::TimeScale() < 0.0001f ? net::PF_Paused : 0) | (low ? net::PF_Crouch : 0);
        ses.Move(p);
    }
    // ---- the friends in Steam
    const bool looks = g_menuOpen && (g_cfg.tab == kTabNetId || g_cfg.tab == 0 || g_cfg.tab == kTabHomeId);
    bool shown; { std::lock_guard<std::mutex> lk(net::g_net.m); shown = net::g_net.wantFriends; }
    if ((looks || shown) && now >= friendT && steam::Friends(friends, 8)) { friendT = now + 3; ++listRev; }      // a few at a time: every question to Steam costs
    Pictures(looks || shown);
    if (inviteRoom && now - inviteAt > 180) inviteRoom = 0;
    Publish(dt);
}
} // namespace co
