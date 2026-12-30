// ZenClient - the game side of the routes, the pointer, the saved moments and the start of a run (the logic: guide.hpp).
// Included from features.cpp inside its anonymous namespace, after features_items.inl and features_world.inl. Unity main thread only.
namespace gd {
using world::P3;
guide::Walk walk;
guide::Kit kit;
struct Moment { bool has = false; int scene = -1, held = -1; P3 p; std::vector<world::Foe> foes; } moments[3];
std::vector<guide::Thing> things;
int findItem = -1, held = -1;
std::string findName;                   // the label of an unknown thing
uintptr_t player = 0;
float heldT = 0, thingT = 0, free = 0, restartT = -1, speed = 0, top = 0, wayT = 0, way = 0;
bool started = false, caught = false, wasKilled = false;
P3 was;
struct Other { bool on = false, first = false; P3 p; std::string name; int from = 0; } other;      // a goal of features_nav.inl; first: before everything else
struct Goal { bool on = false; P3 p; std::string name; int from = 0; } goal;                  // where the pointer leads now
bool wantThings = false;                // the escapes look for things too
long long tick = 0;

bool Finding() { return findItem >= 0 || !findName.empty(); }
void Say(const std::string& t, int kind) { Toast(t, kind, TC_Game); }

void SaveMoment(int i) {
    if (i < 0 || i > 2 || !wr::Allowed()) return;
    moments[i] = {true, wr::scene, items::HeldNow(), wr::me, wr::foes};
    Say("Момент " + std::to_string(i + 1) + " сохранён", TK_Success);
}
void LoadMoment(int i) {
    if (i < 0 || i > 2) return;
    Moment& m = moments[i];
    if (!m.has) { Say("Момент " + std::to_string(i + 1) + " ещё не сохранён", TK_Warning); return; }
    if (m.scene != wr::scene) { Say("Этот момент сохранён на другом уровне", TK_Warning); return; }
    if (!wr::Go(m.p)) return;
    if (g_cfg.momentFoes) wr::WarpFoes(m.foes);
    if (g_cfg.momentItem && m.held >= 0 && items::HeldNow() != m.held) items::Give(m.held);
    Say("Вы в моменте " + std::to_string(i + 1), TK_Success);
}

void Do(int act, int i, const std::string& name) {
    switch (act) {
    case GA_Next: walk.Jump(walk.cur + 1); break;
    case GA_Prev: walk.Jump(walk.cur - 1); break;
    case GA_Jump: walk.Jump(i); break;
    case GA_Find: if (i >= kGameItemCount) break; findItem = std::max(i, -1); findName = i < 0 ? name : ""; break;
    case GA_FindOff: findItem = -1; findName.clear(); break;
    case GA_MomentSave: SaveMoment(i); break;
    case GA_MomentLoad: LoadMoment(i); break;
    case GA_MomentDrop: if (i >= 0 && i < 3) moments[i].has = false; break;
    case GA_TopSpeed: top = 0; break;
    }
    thingT = 0;
}

void StartKit() {
    if (!kit.on || pvp::On()) return;
    if (!kit.mark.empty()) {
        auto m = std::find_if(wr::map.marks.begin(), wr::map.marks.end(), [](auto& x) { return x.name == kit.mark; });
        if (m == wr::map.marks.end()) Say("Старт забега: нет метки «" + kit.mark + "»", TK_Warning);
        else wr::Go(m->p);
    }
    if (kit.item >= 0) items::Give(kit.item);
}

void Collect() {
    things.clear();
    for (auto& it : g_items) {
        Il2CppObject *col = il2::GcGet(it.col), *go = il2::GcGet(it.go);
        if (!il2::Alive(col) || !U::ActiveInHierarchy(go) || !U::ColliderEnabled(col)) continue;
        guide::Thing t;
        t.item = guide::ItemOfObject(it.label); t.label = it.label;
        t.cat = t.item >= 0 ? kGameItems[t.item].cat : it.cat;
        t.p = wr::To(U::ColliderBounds(col).center);
        t.dist = world::Dist(t.p, wr::me);
        things.push_back(std::move(t));
    }
    std::sort(things.begin(), things.end(), [](auto& a, auto& b) { return a.dist < b.dist; });
}

// Where the goal is, seen from the camera.
void Aim(guide::Target& t, P3 at) {
    Il2CppObject* cam = U::MainCamera();
    if (!cam) { t.has = false; return; }
    t.dist = world::Dist(at, wr::me); t.dy = at.y - wr::me.y;
    Il2CppObject* ct = U::TransformOf(cam);
    V3 f = U::Forward(ct), r = U::Right(ct), v = V3{at.x, at.y, at.z} - U::Pos(ct);
    V3 rh = U::Norm(V3{r.x, 0, r.z}), fh{-rh.z, 0, rh.x};
    if (f.x * fh.x + f.z * fh.z < -0.01f) fh = fh * -1.f;
    t.rx = v.x * rh.x + v.z * rh.z; t.rz = v.x * fh.x + v.z * fh.z;
    V3 s = U::WorldToScreen(cam, V3{at.x, at.y, at.z});
    int w = U::ScreenW(), h = U::ScreenH();
    t.front = s.z > 0.05f && w > 0 && h > 0;
    if (t.front) { t.sx = s.x / w; t.sy = 1.f - s.y / h; }
}

void Tick() {
    static const double freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return (double)f.QuadPart; }();
    LARGE_INTEGER q; QueryPerformanceCounter(&q);
    float dt = tick ? (float)std::min((q.QuadPart - tick) / freq, 0.25) : 0.f;       // real time
    tick = q.QuadPart;
    if (wr::player != player) {                              // another run, or none
        player = wr::player;
        walk.Reset(); things.clear();
        findItem = held = -1; findName.clear();
        other = {}; goal = {};
        started = caught = wasKilled = false; free = speed = top = way = wayT = 0; restartT = -1; was = wr::me;
        g_needItems = false;
        if (!player) { std::lock_guard<std::mutex> lk(guide::g_guide.m); auto& s = guide::g_guide; s.live = false; s.cur = 0; s.held = -1; s.speed = s.top = 0; s.target = {}; s.things.clear(); }
    }
    if (!player) return;
    const bool ctl = wr::Control(), paused = U::TimeScale() < 0.0001f;
    const Config& c = g_cfg;

    // ---- speed over the floor
    float d = std::hypot(wr::me.x - was.x, wr::me.z - was.z);
    was = wr::me;
    if (!ctl || paused) { speed = way = wayT = 0; }
    else if (d < 3.f) {                                      // more in one frame is a teleport
        way += d; wayT += dt;
        if (wayT >= 0.1f) { speed += (way / wayT - speed) * 0.6f; way = wayT = 0; if (speed < 0.05f) speed = 0; top = std::max(top, speed); }
    }

    // ---- caught
    if (wr::killed && !wasKilled) { caught = true; if (c.caughtAct == 1 && !pvp::On()) restartT = 0.6f; }
    wasKilled = wr::killed;
    if (restartT > 0 && !paused && (restartT -= dt) <= 0) ActionGame(BA_Restart);
    // ---- the player got up: the start of the run or of the next day
    free = ctl && !paused ? free + dt : 0;
    if (free > 0.5f && (!started || caught)) {
        const bool first = !started, back = caught && c.caughtAct == 2 && !pvp::On();
        started = true; caught = false;
        if (back && moments[std::clamp(c.momentSlot, 0, 2)].has) LoadMoment(std::clamp(c.momentSlot, 0, 2));
        else if (first || kit.day) StartKit();
    }

    // ---- the route
    const bool route = c.routeOn && !walk.route.steps.empty();
    if ((heldT -= dt) <= 0) { heldT = 0.2f; held = route || Finding() || g_menuOpen ? items::HeldNow() : -1; }
    if (route) {
        int done = walk.Step(held, wr::me, ctl, {c.routeAuto, c.routeEarly, c.routeReach});
        if (done && c.routeTell) { const auto* n = walk.Now(); Say(n ? "Дальше: " + guide::StepName(*n) : "Маршрут «" + walk.route.name + "» пройден", TK_Success); }
        if (done) thingT = 0;
    }

    // ---- things in the level: only while somebody looks for them
    const guide::Step* now = route ? walk.Now() : nullptr;
    const bool look = g_menuOpen && (c.tab == kTabFindId || c.tab == kTabRouteId || c.tab == kTabEscapeId);
    g_needItems = look || wantThings || Finding() || (now && now->kind == guide::SK_Item && (c.guideOn || c.routePanel));
    if ((thingT -= dt) <= 0) { thingT = 0.25f; if (g_needItems) Collect(); else things.clear(); }

    // ---- the goal
    guide::Target t;
    int want = -1; std::string label;
    goal = {};
    auto lead = [&](P3 p, int from) { t.has = true; Aim(t, p); goal = {true, p, t.name, from}; };
    if (other.on && other.first) { t.name = other.name; lead(other.p, other.from); }
    else if (Finding()) {
        want = findItem; label = findName; t.manual = true;
        t.name = want >= 0 ? kGameItems[want].name : findName;
    } else if (now) {
        t.name = guide::StepName(*now);
        if (now->kind == guide::SK_Item) want = guide::ItemOfKey(now->item);
        else if (now->kind == guide::SK_Place) lead(now->p, nav::GF_Route);
        else if (other.on) { t.name = other.name; lead(other.p, other.from); }
    } else if (other.on) { t.name = other.name; lead(other.p, other.from); }
    if (want >= 0 || !label.empty()) {
        auto it = std::find_if(things.begin(), things.end(), [&](auto& x) { return want >= 0 ? x.item == want : x.label == label; });
        t.has = it != things.end(); t.missing = !t.has;
        if (t.has) lead(it->p, t.manual ? nav::GF_Find : nav::GF_Route);
        if (t.manual && ((want >= 0 && held == want) || (want < 0 && t.has && t.dist < 1.6f))) {
            Say("Найдено: " + t.name, TK_Success);
            findItem = -1; findName.clear(); t = {}; goal = {};
        }
    }
    std::lock_guard<std::mutex> lk(guide::g_guide.m);
    auto& s = guide::g_guide;
    s.live = true; s.cur = walk.cur; s.held = held; s.speed = speed; s.top = top; s.target = t;
    if (g_menuOpen) s.things = things;
    for (int i = 0; i < 3; ++i) { s.moment[i] = moments[i].has && moments[i].scene == wr::scene; s.momentItem[i] = moments[i].held; }
}
} // namespace gd
