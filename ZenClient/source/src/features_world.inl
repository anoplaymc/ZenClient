// ZenClient - the game side of the map, the rewind, the rules and the log (the logic: world.hpp).
// Included from features.cpp inside its anonymous namespace. Unity main thread only.
// Only calls that the older functions already use: positions, bounds, NavMeshAgent.Warp. Nothing is created in the game.
namespace wr {
using world::P3;
world::Map map;
world::History hist;
world::Brain brain;
world::Log runs;
int scene = -1, lastCtl = -100;
uintptr_t player = 0;
uint32_t statusH = 0;
bool changed = false, wasKilled = false, killed = false, holding = false, loaded = false, said = false;
float mapT = 0, itemT = 0, saveT = 0, statusT = 0, still = 0, rewindLeft = 0, rewound = 0, yaw = 0;
P3 me, stillAt;
float half = 1.f;                       // from the soles to the point the game moves
unsigned long long tick = 0;
std::vector<world::Foe> foes;
std::vector<world::Seen> seenFoes, seenItems;
world::Senses senses;

std::string MapPath() { return world::Dir() + "map_" + std::to_string(scene) + ".txt"; }
std::string RunsPath() { return world::Dir() + "runs.txt"; }
P3 To(V3 v) { return {v.x, v.y, v.z}; }
Il2CppObject* Body(Il2CppObject* self) { Il2CppObject* cc = off_cc >= 0 ? il2::At<Il2CppObject*>(self, off_cc) : nullptr; return il2::Alive(cc) ? cc : nullptr; }
// The game moves the player right now: not in bed, not in a hiding place, not caught.
bool Control() {
    Il2CppObject* p = il2::GcGet(g_playerH);
    if (!g_inGame || killed || !il2::Alive(p) || U::FrameCount() - lastCtl > 3) return false;
    Il2CppObject* cc = Body(p);
    return cc && U::ColliderEnabled(cc);
}
void Place(P3 to) {
    Il2CppObject *p = il2::GcGet(g_playerH), *cc = Body(p);
    if (!cc) return;
    U::SetColliderEnabled(cc, false);
    U::SetPos(U::TransformOf(p), V3{to.x, to.y + half + 0.03f, to.z});
    U::SetColliderEnabled(cc, true);
    if (off_moveDir >= 0) il2::At<V3>(p, off_moveDir).y = 0;
    me = to;
}
bool Allowed() {
    if (Control()) return true;
    Toast(g_inGame ? "Сейчас нельзя: персонаж спит, прячется или пойман" : "Работает только во время забега", TK_Warning, TC_Game);
    return false;
}
void Cheat() { ti::Cheat(); if (pvp::On()) pvp::cheated |= !pvp::over; }
bool Go(P3 to) {
    if (!Allowed()) return false;
    Cheat();
    Place(to);
    runs.Jumped();
    ++runs.cur.jumps;
    return true;
}
void WarpFoes(const std::vector<world::Foe>& to) {
    for (auto& f : to) for (auto& n : g_npcs) {
        if ((uintptr_t)il2::GcGet(n.obj) != f.id) continue;
        Il2CppObject* ag = il2::GcGet(n.agent);
        if (il2::Alive(ag) && U::Enabled(ag) && U::ActiveInHierarchy(U::GameObjectOf(ag))) U::AgentWarp(ag, V3{f.p.x, f.p.y, f.p.z});
        break;
    }
}
void Rewind(float sec) {
    if (rewindLeft > 0 || !Allowed()) return;
    if (hist.Length() < 1) { Toast("Перематывать пока нечего", TK_Info, TC_Game); return; }
    Cheat();
    rewindLeft = sec; rewound = 0;
    ++runs.cur.rewinds;
}
bool SaveMark(std::string name) {
    if (!Allowed()) return false;
    if (map.marks.size() >= 30) { Toast("Меток уже 30: удалите лишние во вкладке «Карта»", TK_Warning, TC_Game); return false; }
    if (name.empty()) for (int i = 1;; ++i) { name = "Метка " + std::to_string(i); if (std::none_of(map.marks.begin(), map.marks.end(), [&](auto& m) { return m.name == name; })) break; }
    map.marks.push_back({name, me});
    changed = true;
    Toast("Сохранено: " + name, TK_Success, TC_Game);
    return true;
}
void GoMark(int i) {
    if (map.marks.empty()) { Toast("Меток нет: сначала поставьте одну", TK_Warning, TC_Game); return; }
    if (i < 0) i = (int)map.marks.size() - 1;
    if (i < (int)map.marks.size() && Go(map.marks[i].p)) Toast("Вы здесь: " + map.marks[i].name, TK_Success, TC_Game);
}
void Flush() { if (changed && scene >= 0) { map.Save(MapPath()); changed = false; } }

void Do(int act, float x, float y, float z, const std::string& name) {
    switch (act) {
    case WA_Goto: {
        P3 to;
        if (!map.Nearest({x, y, z}, 2.5f, to)) { Toast("Там вы ещё не были: телепорт работает только по пройденным местам", TK_Warning, TC_Game); return; }
        Go(to);
        break;
    }
    case WA_Rewind: Rewind(x); break;
    case WA_Mark: SaveMark(name); break;
    case WA_GoMark: GoMark((int)x); break;
    case WA_DelMark: if ((size_t)x < map.marks.size()) { map.marks.erase(map.marks.begin() + (int)x); changed = true; } break;
    case WA_ClearMap: map.Clear(); changed = true; break;
    case WA_ClearRuns: runs.runs.clear(); runs.Save(RunsPath()); break;
    }
    mapT = 0; saveT = std::min(saveT, 1.f);
    if (!player) Flush();
    std::lock_guard<std::mutex> lk(world::g_world.m);
    world::g_world.marks = map.marks; world::g_world.runs = runs.runs;
    if (act == WA_ClearMap) { world::g_world.cells.clear(); ++world::g_world.cellsRev; }
}

void Leave() {
    if (runs.End()) runs.Save(RunsPath());
    Flush();
    hist.Clear(); brain.Reset(); foes.clear(); seenFoes.clear(); seenItems.clear();
    rewindLeft = 0; still = 0; g_autoMask = 0; player = 0; wasKilled = killed = false;
    il2::GcFree(statusH); statusH = 0;
    std::lock_guard<std::mutex> lk(world::g_world.m);
    auto& w = world::g_world;
    w.live = w.control = w.rewinding = w.runOn = false; w.hold = w.active = 0; w.foes.clear(); w.items.clear(); w.danger.clear(); w.history = 0; w.runs = runs.runs;
}
void Enter(uintptr_t p) {
    player = p;
    int s = U::ActiveSceneIndex();
    if (s != scene) { Flush(); scene = s; map.Load(MapPath()); }
    runs.Begin((long long)time(nullptr));
    LOG("world: run in scene %d, map %zu, marks %zu", scene, map.cells.size(), map.marks.size());
    std::lock_guard<std::mutex> lk(world::g_world.m);
    world::g_world.live = true; world::g_world.marks = map.marks;
    world::g_world.cells.clear(); ++world::g_world.cellsRev;
    mapT = 0; saveT = 20;
}

// Every frame of the player's own Update, after the game has moved them.
void Moved(Il2CppObject* self) {
    lastCtl = U::FrameCount();
    Il2CppObject* cc = Body(self);
    if (!cc || !U::ColliderEnabled(cc)) return;
    U::Bounds b = U::ColliderBounds(cc);
    V3 p = U::Pos(U::TransformOf(self));
    float h = p.y - (b.center.y - b.extents.y);
    if (h > -0.5f && h < 3.f) half = h;
    me = {p.x, p.y - half, p.z};
}

void Tick(float) {
    unsigned long long now = GetTickCount64();
    float dt = tick ? std::min((now - tick) / 1000.f, 0.25f) : 0.f;         // real time: slow motion does not slow the rewind
    tick = now;
    if (!loaded) { loaded = true; runs.Load(RunsPath()); std::lock_guard<std::mutex> lk(world::g_world.m); world::g_world.runs = runs.runs; }
    Il2CppObject* p = g_inGame ? il2::GcGet(g_playerH) : nullptr;
    if (!il2::Alive(p)) { if (player) Leave(); return; }
    if ((uintptr_t)p != player) { if (player) Leave(); Enter((uintptr_t)p); }
    if ((statusT -= dt) <= 0) {
        statusT = 0.5f;
        Il2CppArray* a = k_PlayerStatus ? U::FindObjectsOfType(k_PlayerStatus) : nullptr;
        il2::GcFree(statusH);
        statusH = il2::ArrayLen(a) > 0 ? il2::GcNew((Il2CppObject*)a->items[0]) : 0;
    }
    Il2CppObject* st = il2::GcGet(statusH);
    killed = il2::Alive(st) && off_killed >= 0 && il2::At<bool>(st, off_killed);
    if (killed && !wasKilled) runs.Caught();
    if (wasKilled && !killed) { hist.Clear(); runs.Jumped(); }
    wasKilled = killed;
    const bool paused = U::TimeScale() < 0.0001f, ctl = Control();
    if (Il2CppObject* cam = U::MainCamera()) { V3 f = U::Forward(U::TransformOf(cam)); if (f.x * f.x + f.z * f.z > 1e-4f) yaw = std::atan2(f.x, f.z); }

    // ---- who is around
    foes.clear(); seenFoes.clear();
    senses.dist.assign(NpcTypeCount(), -1.f);
    float danger = -1;
    for (auto& n : g_npcs) {
        Il2CppObject* o = il2::GcGet(n.obj);
        if (!il2::Alive(o) || !U::ActiveInHierarchy(U::GameObjectOf(o))) continue;
        P3 q = To(U::Pos(U::TransformOf(o)));
        float d = world::Dist(q, me);
        if ((size_t)n.type < senses.dist.size()) { float& s = senses.dist[n.type]; if (s < 0 || d < s) s = d; }
        if (n.type <= 2 && (danger < 0 || d < danger)) danger = d;
        seenFoes.push_back({q, n.label, n.type});
        if (il2::GcGet(n.agent)) foes.push_back({(uintptr_t)o, q});
    }

    // ---- rewind: a held key or a chosen number of seconds
    int vk = g_cfg.binds[BA_Rewind];
    bool key = vk && !g_menuOpen && !g_disclaimerOpen && !g_gameKeyWait && !paused && GameFocused() && Key(vk);
    if (key && !holding && rewindLeft <= 0) { Rewind(1e9f); holding = rewindLeft > 0; said = true; }
    if (!key) { if (holding) rewindLeft = 0; holding = false; }
    if (rewindLeft > 0) {
        world::Sample s;
        float back = std::min(dt * std::clamp(g_cfg.rewindSpeed, 1.f, 8.f), rewindLeft);
        if (!ctl || paused) rewindLeft = paused ? rewindLeft : 0;
        else {
            bool more = hist.Back(back, s);
            Place(s.p);
            if (g_cfg.rewindFoes) WarpFoes(s.foes);
            rewindLeft -= back; rewound += back;
            if (!more) rewindLeft = 0;
            runs.Jumped();
        }
    } else if (ctl && !paused) {
        hist.Push(dt, me, danger, foes);
        if (g_cfg.worldLog) runs.Step(dt, me, danger, g_snap.day);
        if (world::Dist(me, stillAt) > 0.25f) { stillAt = me; still = 0; } else still += dt;
    }

    // ---- rules
    unsigned hold = rewindLeft > 0 && ctl && g_cfg.autoOn ? g_autoMask : 0;       // the protection stays on during a rewind
    if (g_cfg.autoOn && ctl && rewindLeft <= 0) {
        std::vector<int> fired;
        senses.still = still; senses.time = runs.cur.time; senses.day = g_snap.day;
        hold = brain.Step(paused ? 0.f : dt, senses, fired);
        for (int i : fired) switch (brain.rules[i].act) {
            case world::WD_Tell: Toast("Автоматика: сработало правило " + std::to_string(i + 1), TK_Warning, TC_Game); break;
            case world::WD_Rewind: Rewind(5); break;
            case world::WD_Return: GoMark(-1); break;
        }
    } else if (!g_cfg.autoOn || !ctl) brain.Reset();
    g_autoMask = hold;

    // ---- map
    if ((mapT -= dt) <= 0) {
        mapT = 0.1f;
        bool fresh = false;
        if (g_cfg.worldLog && !paused && rewindLeft <= 0) {
            if (ctl) fresh |= map.Add(me, true);
            for (auto& f : foes) fresh |= map.Add(f.p, false);
        }
        changed |= fresh;
        const bool look = g_menuOpen && g_cfg.tab == world::kWorldTab;
        if (look && (itemT -= 0.1f) <= 0) {
            itemT = 0.5f; seenItems.clear();
            for (auto& it : g_items) {
                Il2CppObject *col = il2::GcGet(it.col), *go = il2::GcGet(it.go);
                if (il2::Alive(col) && U::ActiveInHierarchy(go) && U::ColliderEnabled(col)) seenItems.push_back({To(U::ColliderBounds(col).center), it.label, it.cat});
            }
        }
        static int sent = -1; static size_t count = 0;
        std::vector<world::Cell> copy;
        const bool send = look && (count != map.cells.size() || fresh || sent != world::g_world.cellsRev);
        if (send) { copy.reserve(map.cells.size()); for (auto& [k, c] : map.cells) copy.push_back(c); count = map.cells.size(); }
        std::lock_guard<std::mutex> lk(world::g_world.m);
        auto& w = world::g_world;
        if (send) { w.cells.swap(copy); sent = ++w.cellsRev; }
        w.live = true; w.control = ctl; w.me = me; w.yaw = yaw; w.foes = seenFoes; w.items = seenItems; w.marks = map.marks;
        w.history = hist.Length(); w.hold = hold; w.active = brain.Active(); w.runOn = runs.on; w.cur = runs.cur;
        if (g_menuOpen) {
            w.curve = runs.Curve(160); w.danger.clear();
            for (size_t i = 0; i < hist.s.size(); i += 5) w.danger.push_back(hist.s[i].danger);
        }
    }
    { std::lock_guard<std::mutex> lk(world::g_world.m); world::g_world.rewinding = rewindLeft > 0; world::g_world.rewound = rewound; }
    if ((saveT -= dt) <= 0) { saveT = 20; Flush(); }
}
} // namespace wr
