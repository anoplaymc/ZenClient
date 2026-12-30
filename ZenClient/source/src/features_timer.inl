// ZenClient - the game side of the timer (the logic: timer.hpp).
// Included from features.cpp inside its anonymous namespace, before features_items.inl. Unity main thread only.
// The game counts the run itself and stops at the escape; here its numbers are read, and its own label can be hidden while ours is shown.
namespace ti {
tmr::Watch watch;
tmr::Book book;
tmr::Run base;
struct { int time = -1, stop = -1, ui = -1, text = -1; } O;
uint32_t statusH = 0;
uintptr_t id = 0;
bool ready = false, tried = false, record = false, hasBase = false, hiding = false;
int exitBy = -1, bestExit = -1, exitOut = -1, diff = 0, baseFor = -9, rev = 1;     // exitBy: told by the escape itself, bestExit: the one that is most done
float findT = 0, hideT = 0;
unsigned long long last = 0;
std::vector<uint32_t> labels;                          // what of the game's timer is switched off by us

void Cheat() { if (watch.on && !watch.done) watch.dirty = true; }

void (*o_Escape[4])(Il2CppObject*, const MethodInfo*) = {};
template <int E> void hk_Escape(Il2CppObject* self, const MethodInfo* mi) { exitBy = E; o_Escape[E](self, mi); co::Escaped(E); }

void Resolve() {
    tried = true;
    auto off = [](const char* n) { return k_PlayerStatus ? il2::FieldOffset(k_PlayerStatus, n) : -1; };
    O.time = off("TimerCurrentRun"); O.stop = off("TimerStopped"); O.ui = off("TimerUI"); O.text = off("TimerText");
    ready = O.time >= 0 && O.stop >= 0;
    std::string t;
    if (ReadFileU8(tmr::BookPath(), t) && !book.Parse(t)) LOG("timer: the records cannot be read");
    LOG("timer: ready=%d ui=%d text=%d records=%zu", ready, O.ui, O.text, book.best.size());
}

// The game switches its label on again by itself, so not the label but the pictures and texts in it are switched off.
void Show() {
    for (uint32_t h : labels) { if (Il2CppObject* o = il2::GcGet(h); il2::Alive(o)) U::SetEnabled(o, true); il2::GcFree(h); }
    labels.clear(); hiding = false;
}
void Hide(Il2CppObject* st) {
    hiding = true;
    auto off = [&](Il2CppObject* o) { if (il2::Alive(o) && U::Enabled(o)) { U::SetEnabled(o, false); labels.push_back(il2::GcNew(o)); } };
    static void* graphic = il2::Class(UI_DLL, "UnityEngine.UI", "Graphic");
    Il2CppObject* ui = O.ui >= 0 ? il2::At<Il2CppObject*>(st, O.ui) : nullptr;
    if (graphic && il2::Alive(ui)) { Il2CppArray* a = U::ComponentsIn(ui, graphic, true, true); for (int i = 0; i < il2::ArrayLen(a); ++i) off((Il2CppObject*)a->items[i]); }
    if (O.text >= 0) off(il2::At<Il2CppObject*>(st, O.text));
}

void PickBase() {
    const int want = g_cfg.escExit * 1000 + diff;
    if (watch.done || baseFor == want) return;
    baseFor = want;
    const int e = g_cfg.escExit - 1;
    const tmr::Run* r = e >= 0 && e < nav::EX_Stash ? book.Find(e, diff) : book.Fastest(diff);
    hasBase = r != nullptr; if (r) base = *r;
}
void Save() { ++rev; if (!WriteFileUtf8(tmr::BookPath(), book.Text())) Toast("Не удалось записать рекорды таймера", TK_Error, TC_Game); }

void Finish() {
    exitOut = exitBy >= 0 ? exitBy : bestExit;
    if (exitOut < 0 || exitOut >= nav::EX_Stash) return;
    const tmr::Run* old = book.Find(exitOut, diff);
    hasBase = old != nullptr; if (old) base = *old;            // from now on compared with the same exit
    LOG("timer: done %.3f exit %d diff %d told=%d dirty=%d", watch.time, exitOut, diff, exitBy >= 0, watch.dirty);
    if (watch.dirty) return;
    tmr::Run r; r.exit = exitOut; r.diff = diff; r.time = watch.time; r.when = (long long)time(nullptr); r.s = watch.s;
    record = book.Add(r);
    if (!record) return;
    Save();
    if (g_cfg.wid[WG_Timer].on) Toast(std::string(hasBase ? "Новый рекорд: " : "Первый рекорд: ") + tmr::Clock(r.time, 2) + (hasBase ? " (" + tmr::Gap(r.time - base.time, 2) + ")" : ""), TK_Success, TC_Game);
}

void Do(int act, int exit, int d) {
    if (act == TA_Delete) { if (!book.Remove(exit, d)) return; }
    else if (act == TA_Clear) book.best.clear();
    baseFor = -9; if (watch.done) hasBase = false;
    Save();
}

void Tick() {
    if (!tried) Resolve();
    const unsigned long long now = GetTickCount64();
    const float dt = last ? std::min((now - last) / 1000.f, 0.25f) : 0.f; last = now;
    Il2CppObject* st = g_inGame ? il2::GcGet(statusH) : nullptr;
    if (g_inGame && ready && !il2::Alive(st) && (findT -= dt) <= 0) {
        findT = 0.25f; il2::GcFree(statusH); statusH = 0;
        Il2CppArray* a = U::FindObjectsOfType(k_PlayerStatus);
        if (il2::ArrayLen(a) > 0) { st = (Il2CppObject*)a->items[0]; statusH = il2::GcNew(st); }
    }
    const bool live = ready && il2::Alive(st) && !pvp::On();
    if (!live) {
        if (!labels.empty() || hiding) Show();
        if (watch.on) { watch.Clear(); exitBy = bestExit = exitOut = -1; record = false; id = 0; }
    } else {
        if ((uintptr_t)st != id) { id = (uintptr_t)st; watch.Clear(); }
        const int e = watch.Step(il2::At<float>(st, O.time), il2::At<bool>(st, O.stop));
        if (e == tmr::EV_New) { Show(); hideT = 0; exitBy = bestExit = exitOut = -1; record = false; baseFor = -9; diff = std::clamp(U::PrefGetInt("Diff", 0), 0, 99); }
        if (!watch.done && watch.time > 0 && (God() || Invis() || Frozen() || g_cfg.fly || g_cfg.noclip || Fast() || g_cfg.timeOn || g_autoMask)) watch.dirty = true;
        PickBase();
        if (e == tmr::EV_Done) Finish();
        const bool hide = g_cfg.wid[WG_Timer].on && g_cfg.tmHideGame;
        if (!hide) { if (hiding) Show(); hideT = 0; }
        else if ((hideT -= dt) <= 0) { hideT = 0.5f; Hide(st); }
    }
    std::lock_guard<std::mutex> lk(tmr::g_timer.m);
    auto& s = tmr::g_timer;
    s.live = live; s.done = watch.done; s.dirty = watch.dirty; s.record = record; s.time = watch.time; s.exit = exitOut; s.diff = diff; s.s = watch.s;
    s.hasBase = hasBase && live; if (s.hasBase) s.base = base;
    if (s.bestRev != rev) { s.bestRev = rev; s.best = book.best; }
}

void Init() {
    void* k = il2::Class(GAME, "", "Escapes"); int n = 0;
    n += Hook(il2::Fn(k, "EscapeDoor", 0), reinterpret_cast<void*>(&hk_Escape<nav::EX_Door>), &o_Escape[nav::EX_Door]);
    n += Hook(il2::Fn(k, "EscapeCar", 0), reinterpret_cast<void*>(&hk_Escape<nav::EX_Car>), &o_Escape[nav::EX_Car]);
    n += Hook(il2::Fn(k, "EscapeRobo", 0), reinterpret_cast<void*>(&hk_Escape<nav::EX_Robot>), &o_Escape[nav::EX_Robot]);
    n += Hook(il2::Fn(k, "EscapeCellar", 0), reinterpret_cast<void*>(&hk_Escape<nav::EX_Spider>), &o_Escape[nav::EX_Spider]);
    LOG("timer: escapes %d/4", n);
}
} // namespace ti
