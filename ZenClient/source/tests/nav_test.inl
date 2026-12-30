// The way through the house, the escapes, the ghost: nav.cpp and the real features_nav.inl against a small house.
// Included from world_test.cpp.
// The house: two storeys, 20 x 12 m, a wall in the middle with a door, stairs to the upper floor, a room without a door.
static bool Inside(float x, float z, float x0, float z0, float x1, float z1) { return x >= x0 && x <= x1 && z >= z0 && z <= z1; }
static bool Floor0(float x, float z) {
    if (Inside(x, z, 0.3f, 0.3f, 9.6f, 11.7f) || Inside(x, z, 10.4f, 0.3f, 19.7f, 11.7f)) return !Inside(x, z, 13.6f, 5.6f, 18.4f, 7.4f);
    return Inside(x, z, 9.6f, 8, 10.4f, 9.2f);                  // the door
}
static float Stairs(float x) { return std::clamp((x - 1.f) / 6.f, 0.f, 1.f) * 5.f; }      // along x from 1 to 7, z 11.7..13.4
static bool HouseAt(float x, float z, float y, float& at) {
    float best = 1e9f;
    auto put = [&](float h) { if (std::fabs(h - y) < std::fabs(best - y)) best = h; };
    if (Floor0(x, z)) put(0);
    if (Inside(x, z, 0.3f, 11.7f, 1.f, 13.4f)) put(0);          // the landing: the only entrance to the stairs
    if (Inside(x, z, 1.f, 12.3f, 7.f, 13.4f)) put(Stairs(x));
    if (Inside(x, z, 7.f, 11.7f, 19.7f, 13.4f) || Inside(x, z, 12, 0.3f, 19.7f, 11.7f)) put(5);
    if (Inside(x, z, 30, 0, 33, 3)) put(0);                     // cannot be reached
    at = best;
    return best < 1e8f;
}
static bool AskHouse(P3 from, float r, P3& hit) {               // the nearest point of the floor, found roughly
    ++U::g_asked;
    float best = r + 1e-4f; bool ok = false;
    for (float d = 0; d <= r + 0.01f; d += 0.05f) {
        if (d > best) break;
        for (int k = 0, n = d < 0.01f ? 1 : 24; k < n; ++k) {
            float x = from.x + std::cos(k * 0.2617994f) * d, z = from.z + std::sin(k * 0.2617994f) * d, y;
            if (!HouseAt(x, z, from.y, y)) continue;
            float e = std::hypot(d, y - from.y);
            if (e < best) { best = e; hit = {x, y, z}; ok = true; }
        }
    }
    return ok;
}
namespace U { bool FloorAt(V3 from, float radius, V3& hit) { P3 h; if (!g_hasFloor || !AskHouse({from.x, from.y, from.z}, radius, h)) return false; hit = {h.x, h.y, h.z}; return true; } }
static std::unordered_map<std::string, int> g_fields;
namespace il2 { int FieldOffset(void*, const char* name) { auto it = g_fields.find(name); return it == g_fields.end() ? -1 : it->second; } }

static bool OnFloor(const std::vector<P3>& path) {              // never through a wall or the air; a corner may be cut by half a square, 35 cm: that is how exact the grid is
    for (auto& p : nav::Resample(path, 0.1f, 1e6f)) {
        float y = 0; bool ok = HouseAt(p.x, p.z, p.y, y) && std::fabs(y - p.y) < 0.6f;
        for (int k = 0; k < 24 && !ok; ++k) { float r = 0.12f + 0.115f * (k / 8); ok = HouseAt(p.x + r * std::cos(k * 0.785f), p.z + r * std::sin(k * 0.785f), p.y, y) && std::fabs(y - p.y) < 0.6f; }
        if (!ok) { printf("  off the floor: %.2f %.2f %.2f\n", p.x, p.y, p.z); return false; }
    }
    return true;
}
static void NavLogic() {
    using namespace nav;
    Grid g; Flood fl;
    CHECK(fl.Seed(g, AskHouse, {2, 0.1f, 2}) && fl.Busy() && !fl.Seed(g, AskHouse, {90, 0, 90}) && !fl.Seed(g, AskHouse, {NAN, 0, 0}));
    int steps = 0; while (fl.Step(g, AskHouse) && ++steps < 20000) {}
    CHECK(!fl.Busy() && g.n.size() > 500 && g.n.size() < 1200);
    bool up = false, far1 = false; for (auto& n : g.n) { up |= n.p.y > 4.9f; far1 |= n.p.x > 25; } CHECK(up && !far1);
    for (size_t i = 0; i < g.n.size(); ++i) for (int k = 0; k < 8; ++k) if (int j = g.n[i].link[k]; j >= 0) {      // no link through the wall
        CHECK(j < (int)g.n.size());
        P3 a = g.n[i].p, b = g.n[j].p; float y; bool ok = true;
        for (int s = 1; s < 10 && ok; ++s) { P3 m{a.x + (b.x - a.x) * s / 10, a.y + (b.y - a.y) * s / 10, a.z + (b.z - a.z) * s / 10}; ok = false; for (int q = 0; q < 9 && !ok; ++q) ok = HouseAt(m.x + (q % 3 - 1) * 0.22f, m.z + (q / 3 - 1) * 0.22f, m.y, y); }
        if (!ok) { ++g_failed; printf("FAIL: link through a wall %.2f %.2f - %.2f %.2f\n", a.x, a.z, b.x, b.z); }
    }
    auto run = [&](Field& f, std::vector<P3> to, std::vector<Danger> d = {}, int stop = -1) { f.Begin(g, to, d, stop); int k = 0; while (!f.Step(g, 50)) if (++k > 5000) break; return k; };
    Field f; P3 a{2, 0, 2}, b{18, 0, 2};
    run(f, {b}); auto p = f.Path(g, a, g.Near(a, 2.5f));
    CHECK(f.done && p.size() >= 3 && OnFloor(p) && Length(p) > 19 && Length(p) < 26 && std::hypot(p.back().x - 18, p.back().z - 2) < 0.1f);
    bool door = false; for (auto& q : Resample(p, 0.1f, 100)) door |= std::fabs(q.x - 10) < 0.2f && q.z > 7.9f && q.z < 9.3f; CHECK(door);
    P3 c{13, 5, 3}; run(f, {c}); p = f.Path(g, a, g.Near(a, 2.5f)); CHECK(p.size() > 3 && OnFloor(p) && std::fabs(p.back().y - 5) < 0.3f);                 // upstairs
    run(f, {{31, 0, 1}}); CHECK(f.done && f.Path(g, a, g.Near(a, 2.5f)).empty());                                                                          // no floor known there
    CHECK(fl.Seed(g, AskHouse, {31, 0, 1})); while (fl.Step(g, AskHouse)) {} run(f, {{31, 0, 1}}); CHECK(f.Path(g, a, g.Near(a, 2.5f)).empty());           // known, but not linked
    g.Walked({19.5f, 0, 2}, {30.2f, 0, 1}); run(f, {{31, 0, 1}}); CHECK(!f.Path(g, a, g.Near(a, 2.5f)).empty());                                            // the player has been there
    int which = -1; run(f, {b, {3, 0, 3}, c}); p = f.Path(g, a, g.Near(a, 2.5f), &which); CHECK(which == 1 && Length(p) < 3);
    CHECK(g.Near({3, 1.2f, 3}, 4) >= 0 && g.Near({3, -2, 3}, 4) < 0 && std::fabs(g.n[g.Near({14, 5.2f, 3}, 3)].p.y - 5) < 0.1f && std::fabs(g.n[g.Near({14, 1, 3}, 3)].p.y) < 0.1f);
    // round an enemy: two ways round the hole of the right room
    P3 l{12, 0, 6.5f}, r{19.2f, 0, 6.6f}; Danger bad{{16, 0, 4.5f}, 3, 8};
    auto nearest = [&] { float d = 99; for (auto& q : Resample(p, 0.2f, 100)) d = std::min(d, world::Dist(q, bad.p)); return d; };
    run(f, {r}, {bad}); p = f.Path(g, l, g.Near(l, 2.5f)); CHECK(OnFloor(p) && nearest() > 2.5f);
    bad.p.z = 8.5f; run(f, {r}, {bad}); p = f.Path(g, l, g.Near(l, 2.5f)); CHECK(OnFloor(p) && nearest() > 2.5f);
    { int from = g.Near({3, 0, 3}, 2); run(f, {a}, {}, from); CHECK(f.done && !f.Path(g, {3, 0, 3}, from).empty() && f.Path(g, b, g.Near(b, 2.5f)).empty()); }      // stops at the asked place
    srand(3);
    for (int i = 0; i < 300; ++i) {
        P3 x = g.n[rand() % g.n.size()].p, y = g.n[rand() % g.n.size()].p; if (x.x > 19.7f || y.x > 19.7f) continue;
        run(f, {y}); p = f.Path(g, x, g.Near(x, 2.5f)); float len = Length(p);
        if (p.empty() || !OnFloor(p) || len < world::Dist(x, y) - 0.8f) { ++g_failed; printf("FAIL: way %d, %zu points, %.1f m\n", i, p.size(), len); break; }
    }
    ++g_checks;
    { Grid e; Field x; x.Begin(e, {a}, {}); CHECK(x.Step(e, 10) && x.Path(e, a, -1).empty() && e.Near(a, 3) == -1); }
    { Grid e; bool fr; CHECK(e.Add({NAN, 0, 0}, fr) == -1); e.Walked({0, 0, 0}, {5, 0, 0}); Field x; x.Begin(e, {{5, 0, 0}}, {}); while (!x.Step(e, 100)) {} CHECK(Length(x.Path(e, {0, 0, 0}, e.Near({0, 0, 0}, 2))) > 4.5f); e.Clear(); CHECK(e.n.empty() && e.Near({0, 0, 0}, 2) < 0); }
    // ---- hints
    CHECK(NextTurn({}, 0).kind == TN_None && NextTurn({{0, 0, 0}, {0, 0, 1}}, 0).kind == TN_Here);
    auto t = NextTurn({{0, 0, 0}, {0, 0, 6}, {5, 0, 6}}, 0); CHECK(t.kind == TN_Right && std::fabs(t.in - 6) < 1.6f);
    t = NextTurn({{0, 0, 0}, {0, 0, 6}, {-5, 0, 6}}, 0); CHECK(t.kind == TN_Left); t = NextTurn({{0, 0, 0}, {0, 0, 20}}, 0); CHECK(t.kind == TN_Ahead && t.in == 20);
    CHECK(NextTurn({{0, 0, 0}, {0, 0, 9}}, 3.1f).kind == TN_Back && NextTurn({{0, 0, 0}, {9, 0, 0}}, 0).kind == TN_Right && NextTurn({{0, 0, 0}, {-9, 0, 0}}, 0).kind == TN_Left);
    t = NextTurn({{0, 0, 0}, {0, 0, 5}, {0, 4, 9}, {0, 4, 20}}, 0); CHECK(t.kind == TN_Up && t.in > 2 && t.in < 5.6f); CHECK(NextTurn({{0, 9, 0}, {0, 9, 5}, {0, 5, 9}}, 0).kind == TN_Down);
    CHECK(Resample({{0, 0, 0}, {10, 0, 0}}, 1, 4).size() == 5 && Resample({}, 1, 4).empty() && std::fabs(Length(Resample({{0, 0, 0}, {3, 0, 0}, {3, 0, 3}}, 0.5f, 99)) - 6) < 0.4f);
    // ---- the screen
    Camera cam; cam.ok = true; cam.pos = {0, 2, 0}; cam.r = {1, 0, 0}; cam.u = {0, 1, 0}; cam.f = {0, 0, 1}; cam.tx = 1.6f; cam.ty = 0.9f;
    float x, y; CHECK(cam.Point({0, 2, 5}, x, y) && x == 0.5f && y == 0.5f && cam.Point({1.6f, 2.9f, 1}, x, y) && std::fabs(x - 1) < 1e-5f && std::fabs(y) < 1e-5f && !cam.Point({0, 2, -1}, x, y));
    P3 quad[4] = {{-1, 0, -3}, {1, 0, -3}, {1, 0, 9}, {-1, 0, 9}}; float out[8][2]; CHECK(cam.Poly(quad, 4, out) == 4); for (auto& q : quad) q.z = -5; CHECK(cam.Poly(quad, 4, out) == 0);
    P3 tri[3] = {{0, 0, 5}, {1, 0, -5}, {-1, 0, 5}}; CHECK(cam.Poly(tri, 3, out) == 4); cam.ok = false; CHECK(cam.Poly(tri, 3, out) == 0);
    cam.ok = true;
    for (int i = 0; i < 20000; ++i) { P3 v[5]; for (auto& q : v) q = {Rnd(-3, 3), Rnd(-3, 3), Rnd(-3, 3)}; float o2[16][2]; int n = cam.Poly(v, 5, o2); if (n < 0 || n > 10) { ++g_failed; printf("FAIL: poly %d\n", n); break; } }

    // ---- the escapes
    Facts s; CHECK(Advise(s, -1, -1, {}, a).kind == AD_None); s.live = true; for (int i = 0; i < kStepCount; ++i) { s.known[i] = true; s.place[i][0] = {{(float)i, 0, 0}, true, true}; }
    for (int i = 0; i < kStepCount; ++i) for (auto k : kSteps[i].item) if (k && guide::ItemOfKey(k) < 0) { ++g_failed; printf("FAIL: no item %s\n", k); }
    auto idx = [](const char* flag) { for (int i = 0; i < kStepCount; ++i) if (!strcmp(kSteps[i].flag, flag)) return i; return -1; };
    int d, all; auto doors = [&](int el, int ver, int diff) { s.el = el; s.version = ver; s.diff = diff; Count(s, EX_Door, d, all); return all; };
    CHECK(doors(0, 3, 0) == 5 && doors(0, 3, 1) == 6 && doors(0, 3, 2) == 7 && doors(0, 3, 5) == 9 && doors(1, 3, 0) == 9 && doors(0, 1, 5) == 6 && doors(1, 1, 5) == 6);        // with the master key itself
    doors(0, 3, 0); auto item = [](const char* k) { return guide::ItemOfKey(k); };
    std::vector<guide::Thing> th = {{item("Pliers"), "Pliers", 1, {5, 0, 0}, 5}, {item("Hammer"), "Hammer", 1, {3, 0, 0}, 3}, {item("Book"), "Book", 4, {1, 0, 0}, 1}};
    auto ad = Advise(s, -1, -1, th, {0, 0, 0}); CHECK(ad.exit == EX_Door && ad.kind == AD_Take && ad.item == item("Hammer") && ad.has && ad.p.x == 3 && AdviceText(ad) == "Возьмите: Молоток");
    ad = Advise(s, EX_Door, item("Pliers"), th, {3, 0, 0}); CHECK(ad.kind == AD_Use && kSteps[ad.step].flag == std::string("CutWire2") && ad.has);                                    // the nearer wire
    ad = Advise(s, EX_Door, item("MasterKey"), th, {}); CHECK(ad.kind == AD_Take);                                                                                              // too early for the key
    for (const char* q : {"PlankHit", "UsedPadlockKey", "CutWire1", "CutWire2"}) s.done[idx(q)] = true;
    ad = Advise(s, EX_Door, item("MasterKey"), th, {}); CHECK(ad.kind == AD_Use && ad.item == item("MasterKey"));
    ad = Advise(s, EX_Door, -1, th, {}); CHECK(ad.kind == AD_Search && ad.item == item("MasterKey") && !ad.has); s.done[idx("UsedMaster")] = true; CHECK(Advise(s, -1, -1, th, {}).kind == AD_Done && BestExit(s) == EX_Door);
    CHECK(!Ready(s, idx("SkruvEngine")) && !Fits(idx("SkruvEngine"), item("Hammer"))); s.done[idx("PlacedEnginePart")] = true; CHECK(Ready(s, idx("SkruvEngine")) && Fits(idx("SkruvEngine"), item("Wrench")));
    s.done[idx("usedPadlockForPort")] = true; ad = Advise(s, EX_Car, -1, th, {}); CHECK(ad.kind == AD_Do && kSteps[ad.step].flag == std::string("openedPort"));
    auto uses = UsesOf(s, item("Screwdriver")); CHECK(uses.size() == 2); doors(0, 3, 4); CHECK(UsesOf(s, item("Screwdriver")).size() == 3 && UsesOf(s, -1).empty() && UsesOf(s, item("Book")).size() == 1);
    {
        P3 at; int k = idx("RechargedSites"); for (int i = 0; i < 4; ++i) s.place[k][i] = {{i * 2.f, 0, 0}, true, i > 1};
        CHECK(PlaceOf(s, k, {0, 0, 0}, at) && at.x == 4); for (auto& q : s.place[k]) q.active = false; CHECK(PlaceOf(s, k, {0, 0, 0}, at) && at.x == 0); for (auto& q : s.place[k]) q.has = false; CHECK(!PlaceOf(s, k, {}, at));
    }

    // ---- the ghost
    Recorder rec; for (int i = 0; i < 600; ++i) rec.Push(1 / 60.f, {i / 60.f * 3, 0, 0}, 1.5f);
    CHECK(rec.s.size() > 97 && rec.s.size() < 103); rec.Push(1, {NAN, 0, 0}, 0); size_t n1 = rec.s.size(); rec.Push(0, {1, 1, 1}, 0); CHECK(rec.s.size() == n1);
    Ghost gh; gh.name = "Забег | один\n"; gh.scene = 4; gh.when = 1798300000; gh.s = rec.s; CHECK(GhostSave("ghost_4_1.txt", gh) && !GhostSave("x/ghost_1.txt", gh) && !GhostSave("ghost_/x.txt", gh));
    Ghost k; CHECK(GhostLoad("ghost_4_1.txt", k) && k.name == "Забег | один" && k.scene == 4 && k.when == gh.when && k.s.size() == gh.s.size() && std::fabs(k.Metres() - gh.Metres()) < 0.5f);
    WriteFileUtf8(world::Dir() + "ghost_bad.txt", "zenghost 1 2 3 5 7 имя\n1 2 3 4\nнет\n1 2\nnan 1 1 1\n5 5 5 5"); CHECK(GhostLoad("ghost_bad.txt", k) && k.s.size() == 2 && k.s[1].p.x == 5); WriteFileUtf8(world::Dir() + "ghost_worse.txt", "\xff\xfe мусор");
    CHECK(!GhostLoad("ghost_worse.txt", k) && !GhostLoad("нет.txt", k)); auto list = GhostList(); CHECK(list.size() == 2 && list[0].name == "Забег | один" && std::fabs(list[0].time - 10) < 0.3f && std::fabs(list[0].metres - 30) < 1.5f);
    CHECK(GhostDelete("ghost_4_1.txt") && GhostDelete("ghost_bad.txt") && GhostDelete("ghost_worse.txt") && !GhostDelete("runs.txt") && GhostList().empty());
    Replay re; CHECK(!re.Has() && re.Now().p.x == 0 && re.Trail(3).empty()); float m; CHECK(!re.Ahead({}, m)); re.Set(gh); CHECK(re.Has() && !re.Over()); re.Step(5); CHECK(std::fabs(re.Now().p.x - 15) < 0.4f && re.Trail(2).size() > 18);
    CHECK(re.Ahead({18, 0, 0}, m) && std::fabs(m - 3) < 0.7f && re.Ahead({12, 0, 0}, m) && m < -2.3f && !re.Ahead({12, 9, 0}, m)); re.Step(99); CHECK(re.Over() && std::fabs(re.Now().p.x - 30) < 0.6f); re.Start(1e9f); CHECK(re.Over() && re.Now().p.x > 29);
    { Ghost j; j.s = {{{0, 0, 0}, 3.1f}, {{0.2f, 0, 0}, -3.1f}, {{50, 0, 0}, 0}}; Replay q; q.Set(j); CHECK(std::fabs(std::fabs(q.At(0.05f).yaw) - 3.14f) < 0.05f && q.At(0.14f).p.x < 1 && q.At(0.17f).p.x == 50 && j.Metres() < 1); q.Start(0.2f); CHECK(q.Trail(9).size() <= 2); }
}

static Obj puzzles, carM, hideO, plankO, nurse, nurseAgent, tool, toolCol;
static void NStep(float dt, int n = 1) { for (int i = 0; i < n; ++i) { ti::Tick(); GStep(dt); nv::Tick(); } }
static void NWait(int n = 80) { for (int i = 0; i < n; ++i) { NStep(0.02f); Sleep(5); } }      // the clients' own clock is the real one
static nav::Shared& N() { return nav::g_nav; }
static void NavGame() {
    using namespace nav;
    int at = 0x20; for (int i = 0; i < kStepCount; ++i) if (kSteps[i].flag[0] != '@' && !g_fields.count(kSteps[i].flag)) { g_fields[kSteps[i].flag] = at; at += 4; }
    at = 0x100; for (int i = 0; i < kStepCount; ++i) for (auto p : kSteps[i].place) if (p && *p != '@' && !g_fields.count(p)) { g_fields[p] = at; at += 8; }
    CHECK(at < 1900); for (const char* q : {"IsDoorFree", "CarOn", "IsChasing", "IsWalking", "IsSearching", "IsFollowingSound"}) { g_fields[q] = at; at += 4; }
    g_cfg = Config(); g_npcs.clear(); g_items.clear(); g_scene = 21; g_inGame = false; g_menuOpen = false; g_inHand = -1; body.enabled = true; g_ts = 1; memset(g_keys, 0, sizeof g_keys); gd::kit = {};
    gd::walk.Set({}, false); GStep(0.05f, 3);
    auto stand = [&](P3 p) { hero.pos = {p.x, p.y + g_half, p.z}; };
    U::g_prefs = {{"CURVERSION", 3}, {"Diff", 0}}; U::g_found[il2::Class("", "", "HandlePuzzles")] = {&puzzles}; U::g_found[il2::Class("", "", "CarManager")] = {&carM}; U::g_found[il2::Class("", "", "Hide")] = {&hideO};
    plankO.pos = {18, 1, 2}; il2::At<Il2CppObject*>(&puzzles, g_fields["PlankDoor"]) = Raw(&plankO); hideO.pos = {6.5f, 5, 12.9f};
    nurse.pos = {16, 0, 10}; U::g_dest[Raw(&nurseAgent)] = {12, 0, 1}; g_npcs = {{il2::GcNew(Raw(&nurse)), il2::GcNew(Raw(&nurseAgent)), 0, {}, 0, "Гренни", 0}};
    tool.pos = toolCol.pos = {12.5f, 0.8f, 2}; g_items = {{il2::GcNew(Raw(&toolCol)), il2::GcNew(Raw(&tool)), "Hammer", IT_Tool}};
    g_cfg.foeWay = g_cfg.foeState = g_cfg.escHelp = true; g_cfg.wid[WG_Map].on = g_cfg.wid[WG_Use].on = g_cfg.wid[WG_Ghost].on = true; g_cfg.escExit = 1;
    stand({2, 0, 2}); g_inGame = true; wr::statusT = 0; NStep(0.05f, 30);
    CHECK(N().live && N().mesh && N().nodes > 100);
    for (int i = 0; i < 9000 && N().building; ++i) NStep(0.02f); CHECK(!N().building && N().nodes > 500);
    // the helper: the hammer first, then the plank
    NWait();
    CHECK(N().facts.live && N().advice.kind == AD_Take && N().advice.item == guide::ItemOfKey("Hammer") && Goal().has && Goal().name == "Возьмите: Молоток" && N().from == GF_Escape);
    CHECK(N().state == PS_Found && N().path.size() > 2 && N().metres > 14 && OnFloor(N().path));
    CHECK(N().foes.size() == 1 && N().foes[0].goes && N().foes[0].to.x == 12 && !N().foes[0].path.empty() && OnFloor(N().foes[0].path));
    auto flag = [&](Obj& o, const char* n, bool v) { il2::At<bool>(&o, g_fields[n]) = v; };
    flag(nurse, "IsChasing", true); NStep(0.02f); CHECK(N().foes[0].state == FS_Chase); flag(nurse, "IsChasing", false); flag(nurse, "IsWalking", true); NStep(0.02f); CHECK(N().foes[0].state == FS_Patrol);
    g_inHand = guide::ItemOfKey("Hammer"); NWait(); CHECK(N().advice.kind == AD_Use && Goal().name == "Сбить доску с двери" && N().uses.size() == 1 && N().state == PS_Found && !N().path.empty() && std::fabs(N().path.back().x - 18) < 0.3f);
    g_toast.clear(); il2::At<float>(&puzzles, g_fields["PlankHit"]) = 2; NWait(120); CHECK(N().facts.done[0] && g_toast == "Главная дверь: 1 из 5" && N().uses.empty() && N().advice.kind == AD_Search && !Goal().has && N().state == PS_None);
    // a search goes before the helper, a hiding place before everything
    gd::Do(GA_Find, guide::ItemOfKey("Hammer"), ""); g_inHand = -1; NWait(90); CHECK(Goal().manual && N().from == GF_Find && N().state == PS_Found);
    nv::Do(NA_Hide, "", ""); NWait(); CHECK(N().hiding && Goal().name == "Укрытие" && !Goal().manual && N().from == GF_Hide && N().state == PS_Found && !N().path.empty() && N().path.back().y > 3);
    stand({3, Stairs(3), 12.8f}); g_toast.clear(); hideO.pos = {3, Stairs(3) + 0.4f, 12.9f}; nv::hideT = 0; NStep(0.02f, 4); CHECK(!N().hiding && g_toast == "Вы у укрытия"); stand({2, 0, 2}); NStep(0.02f, 3);
    nv::Do(NA_Hide, "", ""); nv::Do(NA_Hide, "", ""); NStep(0.02f, 2); CHECK(!N().hiding);
    // the ghost: written while walking, kept, walks again
    for (int i = 0; i < 200; ++i) { stand({2 + i * 0.03f, 0, 2}); NStep(0.05f); Sleep(3); }
    CHECK(N().recorded > 0); nv::rec.Clear(); for (int i = 0; i < 200; ++i) nv::rec.Push(0.1f, {2 + i * 0.03f, 0, 2}, 0);
    nv::Do(NA_GhostKeep, "", "Проба"); CHECK(N().ghosts.size() == 1 && N().ghosts[0].name == "Проба" && N().ghosts[0].scene == 21); if (N().ghosts.empty()) return;
    std::string file = N().ghosts[0].file; g_inGame = false; NStep(0.05f, 3); CHECK(!N().live && N().path.empty() && N().ghosts.size() == 1); nv::Do(NA_GhostRename, file, "Лучший"); CHECK(N().ghosts[0].name == "Лучший");
    g_cfg.ghostOn = true; nv::Do(NA_GhostPlay, file, ""); stand({2, 0, 2}); g_inGame = true; NStep(0.05f, 3); NWait(120); CHECK(N().ghostHas && !N().ghostOn);
    for (int i = 0; i < 60; ++i) { stand({2 + i * 0.05f, 0, 2}); NStep(0.05f); Sleep(15); } CHECK(N().ghostOn && N().ghost.p.x > 2.05f && N().ghost.p.x < 3.5f && N().aheadOk && N().ahead > 1 && N().trail.size() > 3);
    { g_ts = 0; NStep(0.05f, 2); float x = N().ghost.p.x; Sleep(30); NStep(0.05f, 5); CHECK(N().ghost.p.x == x); g_ts = 1; }
    nv::Do(NA_GhostStop, "", ""); NStep(0.05f, 2); CHECK(!N().ghostOn); nv::Do(NA_GhostNear, "", ""); NStep(0.05f, 2); CHECK(N().ghostOn && std::fabs(N().ghost.p.x - wr::me.x) < 0.6f); nv::Do(NA_GhostDelete, file, ""); CHECK(N().ghosts.empty());
    // the game cannot be asked about its floor: only the walked squares are used
    g_inGame = false; NStep(0.05f, 2); U::g_hasFloor = false; g_scene = 22; g_inGame = true; nv::Do(NA_GhostPlay, "", "");
    for (int i = 0; i <= 80; ++i) { stand({2 + i * 0.1f, 0, 2}); NStep(0.05f); if (i % 8 == 0) Sleep(5); } CHECK(!N().mesh && N().nodes > 8 && !N().building);
    g_items.clear(); toolCol.pos = tool.pos = {2.2f, 0.5f, 2}; g_items = {{il2::GcNew(Raw(&toolCol)), il2::GcNew(Raw(&tool)), "Hammer", IT_Tool}}; gd::Do(GA_Find, guide::ItemOfKey("Hammer"), "");
    NWait(); CHECK(N().state == PS_Found && N().metres > 6 && N().metres < 9);
    // ---- anything in any order
    U::g_hasFloor = true; srand(12);
    for (int i = 0; i < 12000; ++i) {
        if (rand() % 50 == 0) stand({Rnd(-1, 20), rand() % 3 * 2.5f, Rnd(-1, 13)}); else hero.pos = hero.pos + V3{Rnd(-0.4f, 0.4f), Rnd(-0.02f, 0.02f), Rnd(-0.4f, 0.4f)};
        if (rand() % 200 == 0) { g_inGame = rand() % 4 != 0; if (rand() % 3 == 0) g_scene = 21 + rand() % 3; }
        if (rand() % 60 == 0) nv::Do(rand() % 11, rand() % 2 ? kLastGhost : "ghost_x.txt", rand() % 2 ? "имя" : "");
        if (rand() % 40 == 0) { Config& c = g_cfg; for (bool* b : {&c.navOn, &c.foeWay, &c.foeDest, &c.foeState, &c.escHelp, &c.hideShow, &c.ghostOn, &c.ghostRec, &c.ghostLoop, &c.navAvoid, &c.dangOn}) *b = rand() % 2; for (auto& w : c.wid) w.on = rand() % 2; c.escExit = rand() % 6; c.tab = rand() % 25; g_menuOpen = rand() % 2; }
        if (rand() % 30 == 0) { g_inHand = rand() % (kGameItemCount + 1) - 1; int k = rand() % kStepCount; if (g_fields.count(kSteps[k].flag)) { if (kSteps[k].need > 0) il2::At<float>(&puzzles, g_fields[kSteps[k].flag]) = (float)(rand() % 7); else il2::At<bool>(&puzzles, g_fields[kSteps[k].flag]) = rand() % 2; } }
        if (rand() % 50 == 0) U::g_dest[Raw(&nurseAgent)] = {Rnd(0, 20), 0, Rnd(0, 13)};
        if (rand() % 50 == 0) nurse.pos = {Rnd(0, 20), 0, Rnd(0, 12)};
        if (rand() % 300 == 0) nurse.active = rand() % 3;
        if (rand() % 200 == 0) puzzles.alive = rand() % 4 ? &puzzles : nullptr;
        if (rand() % 100 == 0) g_ts = rand() % 4 ? 1.f : 0.f;
        if (rand() % 90 == 0) gd::Do(rand() % 5, rand() % kGameItemCount, "");
        NStep(0.03f);
        if (!(N().metres >= 0 && N().metres < 1e5f)) { ++g_failed; printf("FAIL: nav step %d\n", i); break; }
    }
    ++g_checks; g_inGame = false; NStep(0.05f, 3);
}
