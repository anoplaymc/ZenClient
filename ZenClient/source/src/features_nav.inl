// ZenClient - the game side of the way through the house, the escapes and the ghost (the logic: nav.hpp).
// Included from features.cpp inside its anonymous namespace, after features_guide.inl. Unity main thread only.
// The game is only read here: its floor (NavMesh.SamplePosition), what the enemies are up to, the flags of its puzzles.
namespace nv {
using world::P3;
nav::Grid grid;
nav::Flood flood;
nav::Field field, work, foeWork;                       // field: the one in use, work: being counted
nav::Recorder rec;
nav::Replay replay;
nav::Facts facts;
int scene = -1, foeAt = 0;
uintptr_t player = 0, foeId = 0;
uint32_t puzzleH = 0, carH = 0, crankH = 0;
bool tips = false;                                     // the helper or a widget of the escapes is on, not only the timer
bool working = false, ready = false, moved = false, hiding = false, foeBusy = false, walked = false, tellReady = false;
float wayT = 0, renewT = 0, hideT = 0, factT = 0, puzzleT = 0, foeT = 0, holdT = 0, crankT = 0;
long long tick = 0;
P3 startAt, was, goalAt;
std::vector<P3> hides, way;
std::unordered_map<uintptr_t, std::vector<P3>> foeWays; // by enemy
int wayState = nav::PS_None;
bool wayHide = false;                                  // the field in use leads to the hiding places

void Say(const std::string& t, int kind) { Toast(t, kind, TC_Game); }
bool Ask(P3 from, float radius, P3& hit) { V3 h; if (!U::FloorAt(V3{from.x, from.y, from.z}, radius, h)) return false; hit = wr::To(h); return true; }
std::string When(const char* fmt) { time_t t = time(nullptr); tm l{}; localtime_s(&l, &t); char b[48] = ""; strftime(b, sizeof b, fmt, &l); return b; }

void ShareList() { auto v = nav::GhostList(); std::lock_guard<std::mutex> lk(nav::g_nav.m); nav::g_nav.ghosts = std::move(v); }
nav::Ghost Current() { nav::Ghost g; g.scene = scene; g.when = (long long)time(nullptr); g.name = When("Забег %d.%m %H:%M"); g.s = rec.s; return g; }
void PlayFile(const std::string& file) {
    nav::Ghost g;
    if (file.empty()) { replay.Set({}); return; }
    if (!nav::GhostLoad(file, g)) { replay.Set({}); if (file != nav::kLastGhost) Say("Запись призрака не читается: " + file, TK_Warning); return; }
    replay.Set(std::move(g));
    replay.Start(rec.s.size() * nav::kPose);           // chosen in the middle of a run: as if it had started with it
}

void Do(int act, const std::string& file, const std::string& name) {
    switch (act) {
    case NA_Hide:
        if (hiding) { hiding = false; Say("Путь в укрытие убран", TK_Info); break; }
        if (!player) { Say("Работает только во время забега", TK_Warning); break; }
        hiding = true; hideT = renewT = 0; break;
    case NA_Rebuild: grid.Clear(); flood.Clear(); scene = -1; break;
    case NA_GhostRec: rec.Clear(); moved = false; startAt = wr::me; break;
    case NA_GhostList: ShareList(); break;
    case NA_GhostPlay: PlayFile(file); break;
    case NA_GhostStop: replay.t = 1e9f; break;
    case NA_GhostStart: case NA_GhostNear:
        if (!replay.Has()) { Say("Сначала выберите запись во вкладке «Призрак»", TK_Warning); break; }
        if (act == NA_GhostStart) replay.Start();
        else { replay.t = 0; int i = replay.NearestTo(wr::me, 6.f); if (i < 0) Say("Рядом с вами эта запись не проходит: призрак начнёт сначала", TK_Info); replay.Start(std::max(0, i) * nav::kPose); }
        break;
    case NA_GhostKeep: {                               // the last finished run, or the one that is going on
        nav::Ghost g;
        if (rec.s.size() * nav::kPose > 5) g = Current();
        else if (!nav::GhostLoad(nav::kLastGhost, g)) { Say("Сохранять пока нечего: пройдите хотя бы несколько секунд забега", TK_Warning); break; }
        if ((int)nav::GhostList().size() > nav::kMostGhosts) { Say("Записей уже 30: удалите лишние", TK_Warning); break; }
        if (!name.empty()) g.name = name;
        char f[64]; snprintf(f, sizeof f, "ghost_%d_%lld.txt", g.scene, (long long)time(nullptr));
        Say(nav::GhostSave(f, g) ? "Забег сохранён: " + g.name : "Не удалось записать файл", TK_Success);
        ShareList();
        break;
    }
    case NA_GhostDelete: nav::GhostDelete(file); ShareList(); break;
    case NA_GhostRename: { nav::Ghost g; if (nav::GhostLoad(file, g)) { g.name = name; nav::GhostSave(file, g); if (replay.ghost.when == g.when) replay.ghost.name = name; } ShareList(); break; }
    }
}

// ---------------------------------------------------------------- the enemies
struct Offsets { void* klass; int chase, see, search, sound, walk, idle, blind, down, hit; };
std::vector<Offsets> offsets;
int StateOf(Il2CppObject* o) {
    auto it = std::find_if(offsets.begin(), offsets.end(), [&](auto& x) { return x.klass == o->klass; });
    if (it == offsets.end()) {
        auto f = [&](const char* n) { return il2::FieldOffset(o->klass, n); };
        offsets.push_back({o->klass, f("IsChasing"), f("Seeing"), f("IsSearching"), f("IsFollowingSound"), f("IsWalking"), f("IsIdle"), f("IsBlind"), f("IsDying"), f("IsHit")});
        it = offsets.end() - 1;
    }
    auto on = [&](int off) { return off >= 0 && il2::At<bool>(o, off); };
    return on(it->down) || on(it->hit) ? nav::FS_Down : on(it->blind) ? nav::FS_Blind : on(it->chase) || on(it->see) ? nav::FS_Chase : on(it->sound) ? nav::FS_Sound :
           on(it->search) ? nav::FS_Search : on(it->walk) ? nav::FS_Patrol : on(it->idle) ? nav::FS_Idle : nav::FS_None;
}
bool Main(int type) { return type <= 3 || type == 6; }       // Granny, Grandpa, Slendrina, the mother of the spiders, the robot

std::vector<nav::FoeView> Foes(bool plans) {
    std::vector<nav::FoeView> v;
    for (auto& n : g_npcs) {
        Il2CppObject* o = il2::GcGet(n.obj);
        if (!il2::Alive(o) || !U::ActiveInHierarchy(U::GameObjectOf(o))) continue;
        Il2CppObject* tr = U::TransformOf(o);
        nav::FoeView f;
        f.p = wr::To(U::Pos(tr)); f.dist = world::Dist(f.p, wr::me); f.type = n.type; f.label = n.label; f.state = StateOf(o);
        V3 d = U::Forward(tr); if (d.x * d.x + d.z * d.z > 1e-4f) f.yaw = std::atan2(d.x, d.z);
        Il2CppObject* ag = il2::GcGet(n.agent);
        if (plans && Main(n.type) && il2::Alive(ag) && U::Enabled(ag) && U::AgentOnMesh(ag)) {
            P3 to = wr::To(U::AgentDestination(ag));
            float e = world::Dist(to, f.p);
            if (e > 1.f && e < 400.f) { f.goes = true; f.to = to; if (auto w = foeWays.find((uintptr_t)o); w != foeWays.end()) f.path = w->second; if (!f.path.empty()) f.path[0] = f.p; }
        }
        if (!f.goes) foeWays.erase((uintptr_t)o);
        v.push_back(std::move(f));
    }
    return v;
}
// The way of one enemy after another, a little in every frame.
void FoeWays(float dt) {
    if (foeBusy) {
        if (!foeWork.Step(grid, 1200)) return;
        foeBusy = false;
        for (auto& n : g_npcs) if (Il2CppObject* o = il2::GcGet(n.obj); (uintptr_t)o == foeId && il2::Alive(o)) { P3 p = wr::To(U::Pos(U::TransformOf(o))); foeWays[foeId] = foeWork.Path(grid, p, grid.Near(p, 2.5f)); break; }
        return;
    }
    if ((foeT -= dt) > 0 || g_npcs.empty() || grid.n.empty()) return;
    foeT = 0.12f;
    for (size_t k = 0; k < g_npcs.size(); ++k) {
        foeAt = (foeAt + 1) % (int)g_npcs.size();
        auto& n = g_npcs[foeAt];
        Il2CppObject *o = il2::GcGet(n.obj), *ag = il2::GcGet(n.agent);
        if (!Main(n.type) || !il2::Alive(o) || !il2::Alive(ag) || !U::ActiveInHierarchy(U::GameObjectOf(o)) || !U::Enabled(ag) || !U::AgentOnMesh(ag)) continue;
        P3 p = wr::To(U::Pos(U::TransformOf(o))), to = wr::To(U::AgentDestination(ag));
        if (world::Dist(p, to) < 1.f || world::Dist(p, to) > 400.f) continue;
        foeWork.Begin(grid, {to}, {}, grid.Near(p, 2.5f));
        foeBusy = true; foeId = (uintptr_t)o;
        return;
    }
}

// ---------------------------------------------------------------- hiding places
void FindHides() {
    hides.clear();
    for (const char* cls : {"Hide", "HideCloset"}) {
        void* k = il2::Class(GAME, "", cls);
        Il2CppArray* a = k ? U::FindObjectsOfType(k) : nullptr;
        for (int i = 0; i < il2::ArrayLen(a); ++i) {
            Il2CppObject* o = (Il2CppObject*)a->items[i];
            if (!il2::Alive(o) || !U::ActiveInHierarchy(U::GameObjectOf(o))) continue;
            P3 p = wr::To(U::Pos(U::TransformOf(o)));
            if (std::none_of(hides.begin(), hides.end(), [&](P3 q) { return world::Dist(p, q) < 0.8f; })) hides.push_back(p);
        }
    }
}

// ---------------------------------------------------------------- the escapes
int offFlag[nav::kMaxEscape], offPlace[nav::kMaxEscape][4], offFree = -1, offCar = -1;
void* klassPuzzles = nullptr;
bool resolved = false;
void Resolve() {
    resolved = true;
    klassPuzzles = il2::Class(GAME, "", "HandlePuzzles");
    int missing = 0;
    for (int i = 0; i < nav::kStepCount; ++i) {
        auto off = [&](const char* n) { return n && *n != '@' && klassPuzzles ? il2::FieldOffset(klassPuzzles, n) : -1; };
        offFlag[i] = off(nav::kSteps[i].flag);
        if (offFlag[i] < 0 && nav::kSteps[i].flag[0] != '@') ++missing;
        for (int k = 0; k < 4; ++k) offPlace[i][k] = off(nav::kSteps[i].place[k]);
    }
    offFree = klassPuzzles ? il2::FieldOffset(klassPuzzles, "IsDoorFree") : -1;
    if (void* c = il2::Class(GAME, "", "CarManager")) offCar = il2::FieldOffset(c, "CarOn");
    LOG("nav: floor=%d puzzles=%d missing=%d car=%d", U::HasFloor(), klassPuzzles != nullptr, missing, offCar >= 0);
}
void FindOne(uint32_t& h, void* klass) {
    if (il2::Alive(il2::GcGet(h))) return;
    il2::GcFree(h); h = 0;
    Il2CppArray* a = klass ? U::FindObjectsOfType(klass) : nullptr;
    if (il2::ArrayLen(a) > 0) h = il2::GcNew((Il2CppObject*)a->items[0]);
}
void ReadFacts() {
    if (!resolved) Resolve();
    if (puzzleT <= 0) { puzzleT = 2; FindOne(puzzleH, klassPuzzles); FindOne(carH, il2::Class(GAME, "", "CarManager")); }
    if (!il2::Alive(il2::GcGet(crankH)) && crankT <= 0) { crankT = 5; il2::GcFree(crankH); crankH = il2::GcNew(U::FindGameObject("WheelCrankCollider")); }
    Il2CppObject* z = il2::GcGet(puzzleH);
    nav::Facts f;
    if (il2::Alive(z)) {
        f.live = true;
        f.el = U::PrefGetInt("EL", 0); f.version = U::PrefGetInt("CURVERSION", 0); f.diff = U::PrefGetInt("Diff", 0);
        f.doorFree = offFree >= 0 && il2::At<bool>(z, offFree);
        for (int i = 0; i < nav::kStepCount; ++i) {
            const nav::StepDef& s = nav::kSteps[i];
            for (int k = 0; k < 4 && s.place[k]; ++k) {
                Il2CppObject* o = s.place[k][0] == '@' ? il2::GcGet(crankH) : offPlace[i][k] >= 0 ? il2::At<Il2CppObject*>(z, offPlace[i][k]) : nullptr;
                Il2CppObject* tr = U::AnyTransform(o);
                if (!tr) continue;
                P3 p = wr::To(U::Pos(tr));
                if (std::fabs(p.x) + std::fabs(p.y) + std::fabs(p.z) < 0.01f) continue;         // the middle of the world is nobody's place
                f.place[i][k] = {p, true, U::ActiveInHierarchy(U::AnyGameObject(o))};
                if (!strcmp(s.flag, "@Book")) { f.known[i] = true; f.done[i] = U::ActiveSelf(U::AnyGameObject(o)); }
            }
            if (!strcmp(s.flag, "@CarOn")) { Il2CppObject* c = il2::GcGet(carH); f.known[i] = il2::Alive(c) && offCar >= 0; f.done[i] = f.known[i] && il2::At<bool>(c, offCar); }
            else if (offFlag[i] >= 0) { f.known[i] = true; f.done[i] = s.need > 0 ? il2::At<float>(z, offFlag[i]) >= s.need - 0.01f : il2::At<bool>(z, offFlag[i]); }
        }
        // ---- what has just been done
        ti::bestExit = nav::BestExit(f);
        if (tellReady && facts.live) for (int i = 0; i < nav::kStepCount; ++i) if (f.known[i] && f.done[i] && !facts.done[i] && nav::kSteps[i].exit != nav::EX_Stash) ti::watch.Passed(i);
        if (tellReady && facts.live && tips && g_cfg.escTell && !pvp::On())
            for (int i = 0; i < nav::kStepCount; ++i) if (f.known[i] && f.done[i] && !facts.done[i] && nav::kSteps[i].exit != nav::EX_Stash) {
                int d, a; nav::Count(f, nav::kSteps[i].exit, d, a);
                Say(std::string(nav::kExitNames[nav::kSteps[i].exit]) + ": " + std::to_string(d) + " из " + std::to_string(a), TK_Success);
            }
        tellReady = true;
    } else tellReady = false;
    facts = f;
}

void Leave() {
    if (g_cfg.ghostRec && rec.s.size() * nav::kPose > 15 && !pvp::On()) {
        nav::Ghost g = Current();
        if (g.Metres() > 20) { nav::GhostSave(nav::kLastGhost, g); ShareList(); }
    }
    rec.Clear(); player = 0; moved = hiding = working = foeBusy = ready = walked = tellReady = false; facts = {}; hides.clear(); way.clear(); foeWays.clear();
    wayState = nav::PS_None; gd::other = {}; gd::wantThings = false;
    il2::GcFree(puzzleH); il2::GcFree(carH); il2::GcFree(crankH); puzzleH = carH = crankH = 0;
    puzzleT = crankT = factT = hideT = 0;
    std::lock_guard<std::mutex> lk(nav::g_nav.m);
    auto& s = nav::g_nav;
    s.live = s.hiding = s.ghostOn = s.aheadOk = s.building = false; s.cam.ok = false; s.state = nav::PS_None; s.path.clear(); s.foes.clear(); s.hides.clear(); s.trail.clear(); s.facts = {}; s.advice = {}; s.uses.clear(); s.held = -1; s.recorded = 0; s.turn = {}; s.goal.clear(); s.from = 0;
}

void Tick() {
    static const double freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return (double)f.QuadPart; }();
    LARGE_INTEGER q; QueryPerformanceCounter(&q);
    const float dt = tick ? (float)std::min((q.QuadPart - tick) / freq, 0.25) : 0.f;       // real time
    tick = q.QuadPart;
    const Config& c = g_cfg;
    if (wr::player != player) {
        if (player) Leave();
        player = wr::player;
        if (player) {
            startAt = was = wr::me; wayT = renewT = 0; holdT = 0;
            if (replay.Has()) replay.Start(1e9f);      // waits for the first step
        }
    }
    if (!player) return;
    if (scene != wr::scene) {                          // the floor is kept between the runs of a level
        scene = wr::scene; grid.Clear(); flood.Clear(); working = foeBusy = ready = walked = false;
    }
    const bool ctl = wr::Control(), paused = U::TimeScale() < 0.0001f, menu = g_menuOpen;
    auto wid = [&](int i) { return c.wid[i].on; };
    const bool tabNavi = menu && c.tab == kTabNaviId, tabEsc = menu && c.tab == kTabEscapeId, tabHud = menu && c.tab == kTabHudId;
    const bool plans = c.foeWay, wantFoes = c.foeWay || c.foeLook || c.foeState || c.dangOn || wid(WG_Foes) || wid(WG_Compass) || wid(WG_Map) || tabNavi || tabHud;
    const bool wantWay = c.navOn || wid(WG_Turn) || wid(WG_Map) || hiding, wantFloor = wantWay || c.foeWay || tabNavi;
    tips = c.escHelp || wid(WG_Escape) || wid(WG_Use) || tabEsc;
    const bool wantFacts = tips || wid(WG_Timer);

    // ---- the floor: first the places where the player has walked, then everything the game knows
    if (wantFloor) {
        if (!walked) {
            walked = true;
            std::vector<std::pair<P3, uint64_t>> mine;
            for (auto& [k, cell] : wr::map.cells) if (cell.mine) mine.push_back({cell.p, k});
            if (!U::HasFloor()) {                      // the game cannot be asked: neighbours among the walked squares
                bool fresh;
                for (auto& m : mine) grid.Add(m.first, fresh);
                const size_t count = grid.n.size();
                for (size_t i = 0; i < count; ++i) for (int x = -1; x <= 1; ++x) for (int z = -1; z <= 1; ++z)
                    if (x || z) if (int j = grid.Find(nav::Square(grid.n[i].p.x) + x, nav::Square(grid.n[i].p.z) + z, grid.n[i].p.y); j >= 0) grid.Link((int)i, j);
            } else {
                flood.Seed(grid, Ask, wr::me);
                for (size_t i = 0; i < mine.size(); i += 40) flood.Seed(grid, Ask, mine[i].first);
                for (auto& f : wr::foes) flood.Seed(grid, Ask, f.p);
            }
        }
        if (flood.Busy()) {
            LARGE_INTEGER a, b; QueryPerformanceCounter(&a);
            do { for (int i = 0; i < 4 && flood.Step(grid, Ask); ++i) {} QueryPerformanceCounter(&b); } while (flood.Busy() && (b.QuadPart - a.QuadPart) / freq < 0.0010);
            if (!flood.Busy()) LOG("nav: floor of scene %d is known, %zu squares", scene, grid.n.size());
        }
    }
    if (ctl && !paused) {                              // what has been walked is certainly possible: doors, holes, jumps down
        float d = world::Dist(wr::me, was);
        if (d > 0.35f) { if (d < 1.6f && !g_cfg.noclip && !g_cfg.fly && wr::rewindLeft <= 0 && wantFloor) grid.Walked(was, wr::me); was = wr::me; }
    } else was = wr::me;

    // ---- things in the hands, the flags of the puzzles
    static int held = -1;
    if ((holdT -= dt) <= 0) { holdT = 0.2f; held = tips ? items::HeldNow() : -1; }
    puzzleT -= dt; crankT -= dt;
    if (wantFacts && (factT -= dt) <= 0) { factT = wid(WG_Timer) ? 0.1f : 0.4f; ReadFacts(); }
    if (!wantFacts) { facts = {}; tellReady = false; }
    const bool wantItems = (wid(WG_Compass) && c.cmpItems) || (wid(WG_Map) && c.mapItems);
    gd::wantThings = (tips && facts.live) || wantItems;
    nav::Advice tip;
    if (tips) tip = nav::Advise(facts, c.escExit - 1, held, gd::things, wr::me);

    // ---- hiding places
    const bool wantHides = hiding || c.hideShow || wid(WG_Compass) || tabNavi;
    if (wantHides && (hideT -= dt) <= 0) { hideT = 5; FindHides(); }

    // ---- the goal: the pointer's own one, or a goal of this file (features_guide.inl aims at it)
    gd::other = {};
    if (hiding) {
        float best = 1e9f; for (auto& h : hides) if (std::fabs(h.y - wr::me.y) < 2.5f) best = std::min(best, std::hypot(h.x - wr::me.x, h.z - wr::me.z));
        if (hides.empty() && hideT > 0) { Say("Укрытий на этом уровне не нашлось", TK_Warning); hiding = false; }
        else if (best < 1.3f) { Say("Вы у укрытия", TK_Success); hiding = false; }
    }
    if (!hiding && c.escHelp && tip.has && !pvp::On()) gd::other = {true, false, tip.p, nav::AdviceText(tip), nav::GF_Escape};

    // ---- the way: the distances are counted from the goal, so the way itself follows the player at once
    std::vector<P3> to;
    if (hiding) to = hides; else if (gd::goal.on && gd::goal.from != nav::GF_Hide) to = {gd::goal.p};
    int from = hiding ? nav::GF_Hide : gd::goal.from; std::string name = hiding ? "Укрытие" : gd::goal.name;
    if (!wantWay || to.empty() || !wantFloor) { working = ready = false; way.clear(); wayState = nav::PS_None; }
    else {
        if (hiding != wayHide || (!hiding && world::Dist(goalAt, to[0]) > 0.7f)) { ready = working = false; way.clear(); renewT = 0; goalAt = to[0]; wayHide = hiding; if (U::HasFloor() && !hiding) flood.Seed(grid, Ask, to[0]); }
        renewT -= dt;
        if (!working && renewT <= 0 && !grid.n.empty()) {
            renewT = c.navAvoid || hiding || flood.Busy() ? 1.0f : 4.0f;
            std::vector<nav::Danger> fear;
            if (c.navAvoid || hiding) for (auto& s : wr::seenFoes) if (Main(s.type)) fear.push_back({s.p, c.navAvoidR, 8.f});
            work.Begin(grid, to, fear); working = true; wayT = 0;
        }
        if (working && work.Step(grid, 2500)) { std::swap(field, work); working = false; ready = true; wayT = 0; }
        if (ready && (wayT -= dt) <= 0) {
            wayT = 0.1f;
            int which = -1, me = grid.Near(wr::me, 2.5f);
            way = field.Path(grid, wr::me, me, &which);
            wayState = !way.empty() ? nav::PS_Found : flood.Busy() ? nav::PS_Search : nav::PS_NoWay;
            if (hiding && which >= 0) goalAt = hides[std::min((size_t)which, hides.size() - 1)];
            if (hiding && way.empty() && !flood.Busy()) {      // no way known: at least the direction
                float best = 1e9f; for (auto& h : hides) if (float d = world::Dist(h, wr::me); d < best) { best = d; goalAt = h; }
            }
        } else if (!ready) wayState = nav::PS_Search;
        if (!way.empty()) way[0] = wr::me;
    }
    if (hiding) gd::other = {true, true, goalAt, name, nav::GF_Hide};
    if (c.foeWay) FoeWays(dt); else { foeBusy = false; foeWays.clear(); }

    // ---- the ghost: starts with the first step of the player
    const float game = paused ? 0.f : dt * U::TimeScale();
    if (ctl && !moved && std::hypot(wr::me.x - startAt.x, wr::me.z - startAt.z) > 0.5f) {
        if (gd::started) { moved = true; if (replay.Has() && replay.ghost.scene == scene) replay.Start(); }
        else startAt = wr::me;
    }
    if (moved && c.ghostRec && !paused) rec.Push(game, wr::me, wr::yaw);
    if (replay.Has() && !replay.Over()) replay.Step(game);
    else if (replay.Has() && c.ghostLoop && c.ghostOn && moved && replay.t < 1e8f) replay.Start();

    // ---- for the interface
    const bool show = pvp::On() || co::Wants() || c.navOn || wantFoes || c.hideShow || c.ghostOn || c.foeWay;
    nav::Camera cam;
    if (Il2CppObject* mc = show ? U::MainCamera() : nullptr) {
        Il2CppObject* ct = U::TransformOf(mc);
        V3 p = U::Pos(ct), f = U::Forward(ct), r = U::Right(ct), u{f.y * r.z - f.z * r.y, f.z * r.x - f.x * r.z, f.x * r.y - f.y * r.x};
        const int w = U::ScreenW(), h = U::ScreenH();
        if (w > 0 && h > 0) {                          // the angles come from the camera itself, whatever its settings are
            V3 s = U::WorldToScreen(mc, p + f * 2.f + r * 0.5f + u * 0.5f);
            float sx = s.x / w * 2 - 1, sy = s.y / h * 2 - 1;
            if (s.z > 0 && sx > 0.01f && sy > 0.01f) { cam.tx = 0.25f / sx; cam.ty = 0.25f / sy; cam.pos = wr::To(p); cam.f = wr::To(f); cam.r = wr::To(r); cam.u = wr::To(u); cam.ok = true; }
        }
    }
    auto foes = wantFoes ? Foes(plans) : std::vector<nav::FoeView>();
    const bool ghost = c.ghostOn && replay.Has() && replay.ghost.scene == scene && !replay.Over() && moved;
    float ahead = 0; bool aheadOk = false;
    static float aheadT = 0, aheadV = 0; static bool aheadB = false;
    if (ghost && wid(WG_Ghost)) { if ((aheadT -= dt) <= 0) { aheadT = 0.2f; aheadB = replay.Ahead(wr::me, aheadV); } ahead = aheadV; aheadOk = aheadB; }
    std::vector<P3> floor; const bool sendFloor = wid(WG_Map) || tabNavi;
    static int sent = -1; static float floorT = 0;
    floorT -= dt;
    const bool send = sendFloor && sent != grid.rev && floorT <= 0;
    if (send) { floorT = 0.7f; sent = grid.rev; floor.reserve(grid.n.size()); for (auto& n : grid.n) floor.push_back(n.p); }
    std::lock_guard<std::mutex> lk(nav::g_nav.m);
    auto& s = nav::g_nav;
    s.live = true; s.mesh = U::HasFloor(); s.building = flood.Busy(); s.nodes = (int)grid.n.size(); s.cam = cam;
    if (send) { s.floor.swap(floor); ++s.floorRev; }
    s.state = wayState; s.path = way; s.metres = nav::Length(way); s.turn = nav::NextTurn(way, wr::yaw); s.goal = name; s.from = from;
    s.foes = std::move(foes); if (wantHides) s.hides = hides; else s.hides.clear(); s.hiding = hiding; if (wantItems) s.things = gd::things; else s.things.clear();
    s.facts = facts; s.advice = tip; s.held = held; s.uses = held >= 0 ? nav::UsesOf(facts, held) : std::vector<int>();
    s.ghostOn = ghost; s.ghostHas = replay.Has(); s.ghostOver = replay.Over(); s.ghostName = replay.ghost.name; if (ghost) { s.ghost = replay.Now(); s.trail = c.ghostTrail ? replay.Trail(c.ghostSec) : std::vector<P3>(); } else s.trail.clear();
    s.ahead = ahead; s.aheadOk = aheadOk; s.recorded = rec.s.size() * nav::kPose;
}
} // namespace nv
