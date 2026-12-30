// ZenClient - game modes: fights in the house made of the game's own parts (the list and the rules: modes.hpp).
// Included from features.cpp inside its anonymous namespace. Unity main thread only.
//
// The level is the normal one. While a mode is on:
//  * PlayerPrefs.GetInt answers "Grandpa = 2 (shotgun)", "Granny = 0" and so on. Nothing is written, so the
//    player's own settings stay as they are; writes of the game to the same keys are ignored.
//  * Enemies aim, shoot, catch and walk with the game's own AI (AI_Granny, AI_Grandpa, Eyes_*, ShootLogic).
//  * The player holds the double-barrelled shotgun of the game (PickRay.PickShooty / ShootGun2).
//  * PlayerStatus.NormalDeath (called by Grandpa's shot) and EnemyController.GrannyDeathS / GrandpaDeathS (called by
//    the player's shot) take health first and run the original death only at zero. Respawns are the game's own as
//    well: a new day for the player, EnemyController.SpawnGranny / SpawnGrandpa for the enemies.
namespace pvp {
enum Phase { PH_Off, PH_Loading, PH_Run };
int phase = PH_Off;
int mode = GM_Duel;                     // the one being played; g_cfg.pvpMode is the one chosen in the menu
bool On() { return phase != PH_Off; }
const GameModeDef& Def() { return kGameModes[mode]; }
bool Foggy() { return On() && mode == GM_Fog; }

// ---- game side
void* k_Anim = nullptr;
const MethodInfo *m_PickShooty = nullptr, *m_Play = nullptr, *m_Clip = nullptr;
Il2CppObject* (*i_Find)(Il2CppString*) = nullptr;
struct {
    int psPick = -1, psEC = -1, psDays = -1, psJump = -1, psHurt = -1, psHide[3] = {-1, -1, -1};
    int hand = -1, drop = -1, ammo = -1, shotgun = -1;
} O;
bool ready = false;

// Granny and Grandpa have the same fields under the same names.
struct Foe {
    const char *cls, *dead;             // his AI class, the message when he is killed
    void* k = nullptr;
    const MethodInfo *start = nullptr, *chase = nullptr;
    int go = -1, killed = -1, timer = -1, timerMax = -1, gone = -1, doll = -1;                 // EnemyController
    int target = -1, player = -1, reach = -1, hit = -1, dying = -1, caught = -1, blind = -1;   // AI
    int walking = -1, idle = -1, searching = -1, sound = -1, chasing = -1;
    uint32_t aiH = 0;
    int lvl = -1;                       // difficulty his speed was set for
    float ownReach = 0;
    // match
    float hp = 0, hpMax = 1, goneT = 0, huntT = 0;
    bool wasKilled = false;
    int doneWave = 0;
};
Foe foes[2] = {{"AI_Granny", "Гренни повержена"}, {"AI_Grandpa", "Дед повержен"}};
enum { F_Granny, F_Grandpa };

UpdateFn o_ShootUpdate = nullptr, o_NormalDeath = nullptr, o_DeathS[2] = {}, o_AiStart[2] = {}, o_EyesUpdate[2] = {};
void (*o_Sleep)(Il2CppObject*, int, const MethodInfo*) = nullptr;
int (*o_GetInt1)(Il2CppString*, const MethodInfo*) = nullptr;
int (*o_GetInt2)(Il2CppString*, int, const MethodInfo*) = nullptr;
void (*o_SetInt)(Il2CppString*, int, const MethodInfo*) = nullptr;
bool aiRead = false, inShot = false;    // inside an enemy's AI / inside Grandpa's shot

// ---- match
uint32_t statusH = 0, oldH = 0, startedH = 0;   // oldH: PlayerStatus of the level being left; startedH: Days whose morning is over
float hp = 0, gameClock = 0;
int mine = 0, his = 0, hits = 0, hurts = 0, wave = 1, lives = 0;
bool over = false, won = false, record = false, cheated = false, wasDead = false, dayReady = false, hidden = false, keyWas[2] = {};
unsigned long long loadAt = 0;
int levelScene = -1;      // scene of the match, -1 while it is being loaded from the main menu
bool giveNow = false, greeted = false;
float emptyT = 0, shotT = 0, npcT = 0, lastAmmo = 2.f;
float msgT = 0; std::string msg;
bool quitting = false;

void Say(const std::string& t) { msg = t; msgT = 2.6f; }
Il2CppObject* Ref(Il2CppObject* o, int off) { Il2CppObject* r = o && off >= 0 ? il2::At<Il2CppObject*>(o, off) : nullptr; return il2::Alive(r) ? r : nullptr; }

// ---------------------------------------------------------------- rules
bool Plays(int f) {     // does this enemy take part right now?
    if (f == F_Grandpa) return true;
    return Def().granny && (mode != GM_Waves || wave >= kGrannyWave);
}
int Level() {
    int l = g_cfg.pvpLevel;
    if (mode == GM_Waves) l += (wave - 1) / 2;
    if (mode == GM_Survive) l += (int)(gameClock / 60.f);
    return std::clamp(l, 0, 5);
}
float FoeHealth() { return g_cfg.pvpHpHis * (mode == GM_Waves ? 1.f + 0.15f * (wave - 1) : 1.f); }
void Heal(Foe& f) { f.hp = f.hpMax = FoeHealth(); }

// ---------------------------------------------------------------- settings of the run
struct Pref { const char* key; int value; };
const Pref kPrefs[] = {{"Grandpa", 2}, {"Granny", 0}, {"GrannyWP", 0}, {"Diff", 1}, {"SlendrinaEnemy", 0}, {"Extras", 0},
                       {"MoreTraps", 0}, {"PoisonTrap", 0}, {"GlitchesAndShit", 0}, {"Dark", 1}};
// The main menu reads its settings before the next Tick can end the mode: it must see the real ones.
bool LevelLeft() { return levelScene >= 0 && U::ActiveSceneIndex() != levelScene; }
bool Forced(Il2CppString* k, int& v) {
    if (phase == PH_Off) return co::Forced(k, v);
    if (!k || LevelLeft()) return false;
    for (auto& p : kPrefs) {
        int n = (int)strlen(p.key);
        if (k->length != n) continue;
        bool same = true;
        for (int i = 0; same && i < n; ++i) same = k->chars[i] == (char16_t)p.key[i];
        if (!same) continue;
        v = p.value;
        // The house is loaded on Normal; speed, reaction and sight of the enemies come from the chosen level.
        if (aiRead && !strcmp(p.key, "Diff")) v = Level();
        if (!strcmp(p.key, "Granny")) v = Def().granny;
        if (!strcmp(p.key, "Grandpa") && !Def().gun) v = 1;                 // the cane
        if (!strcmp(p.key, "Dark") && mode != GM_Fog) return false;         // the fog of the game: only in its mode
        return true;
    }
    return false;
}
// INT_MIN: the host has no such setting, so the game takes what it takes without one.
int hk_GetInt1(Il2CppString* k, const MethodInfo* mi) { int v; return Forced(k, v) ? (v == INT_MIN ? 0 : v) : o_GetInt1(k, mi); }
int hk_GetInt2(Il2CppString* k, int def, const MethodInfo* mi) { int v; return Forced(k, v) ? (v == INT_MIN ? def : v) : o_GetInt2(k, def, mi); }
void hk_SetInt(Il2CppString* k, int value, const MethodInfo* mi) { int v; if (!Forced(k, v)) o_SetInt(k, value, mi); else if (phase == PH_Off) co::Wrote(k, value); }

// ---------------------------------------------------------------- hits
void PlaySound(Il2CppObject* clip, V3 at) {
    if (!m_Clip || !il2::Alive(clip)) return;
    void* args[2] = {clip, &at};
    il2::Invoke(m_Clip, nullptr, args);
}
Il2CppObject* AiOf(Il2CppObject* ec, Foe& f) {
    Il2CppObject* a = il2::GcGet(f.aiH);
    if (il2::Alive(a)) return a;
    il2::GcFree(f.aiH); f.aiH = 0;
    Il2CppArray* l = U::ComponentsIn(Ref(ec, f.go), f.k, false, true);
    if (il2::ArrayLen(l) <= 0) return nullptr;
    a = (Il2CppObject*)l->items[0];
    f.aiH = il2::GcNew(a);
    return a;
}

void hk_ShootUpdate(Il2CppObject* self, const MethodInfo* mi) { inShot = On(); o_ShootUpdate(self, mi); inShot = false; }
void hk_NormalDeath(Il2CppObject* self, const MethodInfo* mi) {
    if (God()) return;
    if (phase == PH_Run) {
        if (over) return;
        if (inShot && Def().health && !il2::At<bool>(self, off_killed)) {
            hp -= g_cfg.pvpDmgHis;
            ++hurts;
            if (hp > 0.5f) {
                Il2CppObject* cam = U::MainCamera();
                if (cam) PlaySound(Ref(self, O.psHurt), U::Pos(U::TransformOf(cam)));
                return;
            }
        }
        hp = 0;
    }
    o_NormalDeath(self, mi);
}
void Shot(int i, Il2CppObject* self, const MethodInfo* mi) {
    Foe& f = foes[i];
    if (phase == PH_Run) {
        if (over) return;
        Il2CppObject *ai = AiOf(self, f), *cam = U::MainCamera();
        float k = 1.f;
        if (ai && cam) {        // full damage up to 5 m, 40 % from 20 m
            float d = U::Len(U::Pos(U::TransformOf(ai)) - U::Pos(U::TransformOf(cam)));
            k = std::clamp(1.f - (d - 5.f) / 15.f * 0.6f, 0.4f, 1.f);
        }
        if (Def().health) f.hp -= g_cfg.pvpDmgMine * k; else f.hp = 0;
        ++hits;
        if (f.hp > 0.5f) {
            if (ai && f.chase && !Invis()) il2::Invoke(f.chase, ai, nullptr);     // turns on the attacker
            if (Il2CppObject* snd = ai && m_Play ? Ref(ai, f.hit) : nullptr) il2::Invoke(m_Play, snd, nullptr);
            return;
        }
        f.hp = 0;
    }
    o_DeathS[i](self, mi);
    if (phase == PH_Off) co::Called(i, self);
}
template <int I> void hk_DeathS(Il2CppObject* self, const MethodInfo* mi) { Shot(I, self, mi); }
// In the normal game Grandpa goes to bed at some waypoints; here he just stands for a moment.
void hk_Sleep(Il2CppObject* self, int spot, const MethodInfo* mi) {
    Foe& f = foes[F_Grandpa];
    Il2CppObject* ai = phase == PH_Run ? AiOf(self, f) : nullptr;
    if (!ai) { o_Sleep(self, spot, mi); return; }
    il2::At<bool>(ai, f.walking) = false;
    il2::At<bool>(ai, f.idle) = true;
}
template <int I> void hk_AiStart(Il2CppObject* self, const MethodInfo* mi) {
    Foe& f = foes[I];
    aiRead = On(); o_AiStart[I](self, mi); aiRead = false;
    if (!On()) return;
    if (f.lvl < 0) f.ownReach = il2::At<float>(self, f.reach);      // not after the reach was changed below
    f.lvl = Level();
}
template <int I> void hk_EyesUpdate(Il2CppObject* self, const MethodInfo* mi) { aiRead = On(); o_EyesUpdate[I](self, mi); aiRead = false; }

// ---------------------------------------------------------------- flow
void Reset() {
    hp = g_cfg.pvpHpMine; gameClock = 0;
    mine = his = hits = hurts = 0; wave = 1; lives = kWaveLives;
    over = won = record = cheated = wasDead = dayReady = hidden = quitting = false;
    emptyT = shotT = npcT = 0; lastAmmo = 2.f;
    for (Foe& f : foes) {
        il2::GcFree(f.aiH); f.aiH = 0;
        Heal(f); f.goneT = 0; f.huntT = 6.f; f.wasKilled = false; f.doneWave = 0;
    }
    msg.clear(); msgT = 0; giveNow = greeted = false;
}
void Publish() {
    Il2CppObject* st = il2::GcGet(statusH);
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    PvpSnap& s = g_snap.pvp;
    s.on = On(); s.fight = phase == PH_Run && il2::Alive(st); s.mode = mode;
    s.hp = hp; s.hpMax = g_cfg.pvpHpMine;
    for (int i = 0; i < 2; ++i) {
        const Foe& f = foes[i];
        bool wait = mode == GM_Waves && f.doneWave == wave;     // dead until the wave is over
        s.foe[i].on = Plays(i); s.foe[i].hp = f.hp; s.foe[i].hpMax = f.hpMax;
        s.foe[i].respawn = f.wasKilled && !over && !wait ? std::max(0.f, g_cfg.pvpRespawn - f.goneT) : 0.f;
    }
    s.mine = mine; s.his = his; s.need = g_cfg.pvpRounds; s.wave = wave; s.lives = lives;
    s.clock = mode == GM_Time ? std::max(0.f, kTimeAttack - gameClock) : gameClock; s.hidden = hidden;
    s.over = over; s.won = won; s.record = record; s.cheated = cheated; s.hits = hits; s.hurts = hurts;
    s.ammo = (int)std::lround(lastAmmo); s.dead = wasDead;
    s.msg = msgT > 0 ? msg : std::string(); s.msgT = msgT;
}
void Off(const char* why) {
    if (!On()) return;
    phase = PH_Off;
    il2::GcFree(statusH); il2::GcFree(oldH); statusH = oldH = 0;
    for (Foe& f : foes) { il2::GcFree(f.aiH); f.aiH = 0; }
    LOG("pvp: off (%s)", why);
    Publish();
}
bool PauseAlive() { return pz::selfH && il2::Alive(il2::GcGet(pz::selfH)) && U::FrameCount() - pz::lastFrame <= 10; }

// The game's own last button before the house ("Continue" of the settings): it is the one that calls MainMenu.PlayLoad. OnClickPlay only marks that the settings are open.
Il2CppObject* PlayButton() {
    void *ev = il2::Class("UnityEngine.CoreModule.dll", "UnityEngine.Events", "UnityEventBase"), *gr = il2::Class("UnityEngine.CoreModule.dll", "UnityEngine.Events", "PersistentCallGroup"), *pc = il2::Class("UnityEngine.CoreModule.dll", "UnityEngine.Events", "PersistentCall");
    if (!U::C.Button || !ev || !gr || !pc) return nullptr;
    const int click = il2::FieldOffset(U::C.Button, "m_OnClick"), group = il2::FieldOffset(ev, "m_PersistentCalls"), calls = il2::FieldOffset(gr, "m_Calls"), name = il2::FieldOffset(pc, "m_MethodName");
    if (click < 0 || group < 0 || calls < 0 || name < 0) return nullptr;
    Il2CppArray* a = U::FindAll(U::C.Button);
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        Il2CppObject* b = (Il2CppObject*)a->items[i]; if (!il2::Alive(b)) continue;
        Il2CppObject *e = il2::At<Il2CppObject*>(b, click), *g = e ? il2::At<Il2CppObject*>(e, group) : nullptr, *list = g ? il2::At<Il2CppObject*>(g, calls) : nullptr;
        Il2CppArray* c = list ? il2::At<Il2CppArray*>(list, 0x10) : nullptr;                 // List<T>: the items, how many
        const int n = c ? std::min(il2::At<int>(list, 0x18), (int)il2::ArrayLen(c)) : 0;
        for (int k = 0; k < n; ++k) if (Il2CppObject* x = (Il2CppObject*)c->items[k]; x && il2::ToUtf8(il2::At<Il2CppString*>(x, name)) == "PlayLoad") return b;
    }
    return nullptr;
}
bool PressPlay(Il2CppObject* mm, bool plain = false) {      // plain: without the button, only what loads the house
    const MethodInfo* load = il2::Method(k_MainMenu, "PlayLoad", 0);
    if (!il2::Alive(mm) || !load) return false;
    if (Il2CppObject* b = plain ? nullptr : PlayButton()) { LOG("main menu: the button of the game loads the house"); U::ButtonClick(b); return true; }
    bool ok = false; il2::Invoke(load, mm, nullptr, &ok);
    LOG("main menu: PlayLoad ok=%d", ok);
    return ok;
}

// again: another match of the mode being played, whatever is chosen in the menu now
void Start(bool again, int want = -1) {          // want: GameModeId, -1: the one of the mode tab
    if (!ready) { Toast("Режимы не работают с этой версией игры", TK_Error, TC_Game); return; }
    if (co::HostOnly()) { Toast("Вы в доме хоста: режим можно начать, когда выйдете из комнаты", TK_Warning, TC_Game); return; }
    Il2CppObject* mm = g_inMenu ? il2::GcGet(g_mainMenuH) : nullptr;
    auto begin = [&](int scene) {
        if (!again) mode = std::clamp(want >= 0 ? want : g_cfg.pvpMode, 0, GM_Count - 1);
        levelScene = scene;
        for (Foe& f : foes) f.lvl = -1;
        Reset(); phase = PH_Loading; loadAt = GetTickCount64();
    };
    if (g_inGame && PauseAlive()) {
        if (pz::leaving) return;
        Il2CppArray* a = U::FindObjectsOfType(k_PlayerStatus);
        il2::GcFree(oldH);
        oldH = il2::ArrayLen(a) > 0 ? il2::GcNew((Il2CppObject*)a->items[0]) : 0;
        begin(U::ActiveSceneIndex());
        pz::after.push_back([] { pz::Do(BA_Restart); });        // the game's own Restart Run: it also ends the pause
    } else if (il2::Alive(mm)) {
        if (phase == PH_Loading) return;
        il2::GcFree(oldH); oldH = 0;
        begin(-1);
        if (!PressPlay(mm)) { Off("the menu does not answer"); Toast("Игра не начала загрузку. Нажмите «Играть»", TK_Error, TC_Game); return; }
    } else { Toast("Откройте главное меню или начните забег", TK_Warning, TC_Game); return; }
    LOG("pvp: starting mode %d (level %d, first to %d)", mode, g_cfg.pvpLevel, g_cfg.pvpRounds);
    Publish();
}
void Leave() {
    if (!On()) return;
    if (!PauseAlive()) { if (g_inMenu && !g_inGame) Off("cancelled"); return; }
    quitting = true;
    pz::after.push_back([] { pz::Do(BA_ToMenu); });
}

void Finish(bool victory) {
    over = true; won = victory;
    auto best = [&](auto& top, auto now) { if (!cheated && now > top) { top = now; record = true; ConfigMarkDirty(); } };
    if (mode == GM_Waves) best(g_cfg.pvpBestWave, wave);
    if (mode == GM_Time) best(g_cfg.pvpBestKills, mine);
    if (mode == GM_Survive) best(g_cfg.pvpBestTime, gameClock);
    LOG("pvp: over, mode %d score %d:%d wave %d time %.0f record %d cheats %d", mode, mine, his, wave, gameClock, record, cheated);
}

void GiveGun(Il2CppObject* pick) {
    il2::At<float>(pick, O.ammo) = 2.f;
    lastAmmo = 2.f; emptyT = shotT = 0; giveNow = false;
    bool ok = false;
    il2::Invoke(m_PickShooty, pick, nullptr, &ok);
    U::SetActive(Ref(pick, O.hand), true);
    U::SetActive(Ref(pick, O.drop), true);
    LOG("pvp: shotgun given ok=%d", ok);
}

void Weapon(Il2CppObject* pick, float dt) {
    Il2CppObject* hand = Ref(pick, O.hand);
    if (!hand || !U::ActiveInHierarchy(U::GameObjectOf(pick))) return;
    if (!U::ActiveSelf(hand)) {
        // another item is in the hands: the gun comes back when it is dropped
        emptyT = U::ActiveSelf(Ref(pick, O.drop)) ? 0.f : emptyT + dt;
        if (giveNow || emptyT > 0.5f) GiveGun(pick);
        return;
    }
    giveNow = false;
    float& ammo = il2::At<float>(pick, O.ammo);
    if (ammo < lastAmmo - 0.5f) { shotT = 0; for (Foe& f : foes) f.huntT = 0; }      // the shot is heard
    shotT += dt;
    lastAmmo = ammo;
    if (ammo > 1.5f || shotT < 0.8f) return;
    Il2CppArray* l = U::ComponentsIn(hand, k_Anim, false, true);
    Il2CppObject* an = il2::ArrayLen(l) > 0 ? (Il2CppObject*)l->items[0] : nullptr;
    if (!an) return;
    static const MethodInfo *busy = il2::Method(k_Anim, "get_isPlaying", 0), *stop = il2::Method(k_Anim, "Stop", 0), *fade = il2::Method(k_Anim, "CrossFade", 1);
    if (!busy || !stop || !fade) { ammo = lastAmmo = 2.f; return; }
    Il2CppObject* b = il2::Invoke(busy, an, nullptr);
    if (b && *static_cast<bool*>(il2::Unbox(b))) return;
    // the same clips the game plays when a shell is picked up, one shell at a time
    void* args[1] = {il2::Str(ammo < 0.5f ? "Load_0" : "Reload")};
    ammo = ammo < 0.5f ? 1.f : 2.f;
    lastAmmo = ammo;
    il2::Invoke(stop, an, nullptr);
    il2::Invoke(fade, an, args);
}

void RemoveOthers() {
    for (auto& n : g_npcClasses) {
        if (n.type == 1 || n.type == 7 || (n.type == 0 && Def().granny)) continue;       // the crow only guards its nest
        Il2CppArray* a = U::FindObjectsOfType(n.klass);
        for (int i = 0; i < il2::ArrayLen(a); ++i) {
            Il2CppObject* go = U::GameObjectOf((Il2CppObject*)a->items[i]);
            static int logged = 0;
            if (++logged <= 30) LOG("pvp: %s switched off", U::Name(go).c_str());
            U::SetActive(go, false);
        }
    }
}

// Back in g_cfg.pvpRespawn seconds, or not at all.
void ReturnIn(Il2CppObject* ec, Foe& f, bool never) {
    il2::At<float>(ec, f.timerMax) = never ? 1e9f : g_cfg.pvpRespawn;
    il2::At<float>(ec, f.timer) = 0.f;
    f.goneT = 0;
}
void Killed(Il2CppObject* ec, Foe& f) {
    f.hp = 0; f.doneWave = wave;
    ++mine;
    if (Def().rounds && mine >= g_cfg.pvpRounds) Finish(true); else Say(f.dead);
    if (g_cfg.pvpHeal && Def().health) hp = g_cfg.pvpHpMine;
    ReturnIn(ec, f, over || mode == GM_Waves);
    if (Il2CppObject* t = Ref(ec, f.gone)) {      // the game's line says how long its own difficulty would take
        char b[64];
        const char* who = &f == &foes[F_Granny] ? "Granny" : "Grandpa";
        if (over || mode == GM_Waves) snprintf(b, sizeof b, "%s is gone ", who);
        else snprintf(b, sizeof b, "%s will be back in %.0f seconds ", who, g_cfg.pvpRespawn);
        U::SetTextOf(t, b);
    }
}

void Enemy(Il2CppObject* ec, int i, float dt, bool dead) {
    Foe& f = foes[i];
    Il2CppObject *go = Ref(ec, f.go), *ai = AiOf(ec, f);
    if (!go || !ai) return;
    bool killed = il2::At<bool>(ec, f.killed);
    if (killed && !f.wasKilled) {
        if (!over && !dead && Plays(i)) Killed(ec, f);
        else ReturnIn(ec, f, over);
    }
    if (killed) f.goneT += dt;
    if (!killed && f.wasKilled) {
        Heal(f); f.huntT = 3.f;
        Il2CppObject* doll = Ref(ec, f.doll);
        if (doll && i_Find && fb::destroy) if (Il2CppObject* r = i_Find(il2::Str((U::Name(doll) + "(Clone)").c_str()))) fb::destroy(r, 0.f);
    }
    f.wasKilled = killed;
    if (over) {
        if (killed) il2::At<float>(ec, f.timerMax) = 1e9f;
        else if (dayReady && !dead && U::ActiveSelf(go)) U::SetActive(go, false);
        return;
    }
    if (!Plays(i)) { if (Def().granny && U::ActiveSelf(go)) U::SetActive(go, false); return; }
    if (mode == GM_Waves && i == F_Granny && !killed && !dead && dayReady && !U::ActiveSelf(go)) {     // she joins
        U::SetActive(go, true);
        Heal(f); f.huntT = 3.f;
        LOG("pvp: Granny joins");
    }
    if (killed || !U::ActiveInHierarchy(go)) return;
    if (f.lvl >= 0 && f.lvl != Level() && f.start) il2::Invoke(f.start, ai, nullptr);      // Start only reads the difficulty: speeds and reaction
    if (i == F_Grandpa && Def().gun) {
        // the shotgun object is what makes him shoot instead of using the cane
        Il2CppObject* gun = Ref(ai, O.shotgun);
        if (gun && !U::ActiveSelf(gun)) U::SetActive(gun, true);
        il2::At<float>(ai, f.reach) = g_cfg.pvpGrab ? f.ownReach : -1.f;
    }
    f.huntT -= dt;
    auto flag = [&](int off) -> bool& { return il2::At<bool>(ai, off); };
    if (!g_cfg.pvpHunt && mode != GM_Survive) return;
    if (Invis() || hidden || f.huntT > 0 || !dayReady || dead || flag(f.chasing) || flag(f.dying) || flag(f.caught) || flag(f.blind)) return;
    Il2CppObject* pl = Ref(ai, f.player);
    if (!pl) return;
    f.huntT = 4.f;
    il2::At<V3>(ai, f.target) = U::Pos(pl);
    flag(f.walking) = true; flag(f.idle) = flag(f.searching) = flag(f.sound) = false;
}

void NextWave(Il2CppObject* ec) {
    for (int i = 0; i < 2; ++i) if (Plays(i) && foes[i].doneWave != wave) return;
    ++wave;
    for (Foe& f : foes) if (il2::At<bool>(ec, f.killed)) ReturnIn(ec, f, false);
    Say("Волна " + std::to_string(wave));
}

void Tick(float dt) {
    if (!On()) return;
    if (phase == PH_Loading) {
        bool old = il2::Alive(il2::GcGet(oldH));       // the level being left is still there
        if (LevelLeft()) { Off("main menu"); return; }
        if (!old && g_inGame && !g_inMenu) phase = PH_Run;
        else if (GetTickCount64() - loadAt > (old ? 20000u : 120000u)) { Off("the level did not load"); Toast("Не удалось запустить режим", TK_Error, TC_Game); return; }
    }
    if (phase == PH_Run && (LevelLeft() || (g_inMenu && !g_inGame))) { Off("main menu"); return; }
    if (phase != PH_Run) { Publish(); return; }
    Il2CppObject* st = il2::GcGet(statusH);
    if (!il2::Alive(st)) {
        il2::GcFree(statusH); statusH = 0;
        Il2CppArray* a = U::FindObjectsOfType(k_PlayerStatus);
        if (il2::ArrayLen(a) <= 0) { Publish(); return; }
        st = (Il2CppObject*)a->items[0];
        statusH = il2::GcNew(st);
        levelScene = U::ActiveSceneIndex();
        Reset();
        // the morning of the new level can be over before this tick
        Il2CppObject* d = il2::GcGet(startedH);
        dayReady = giveNow = d && d == Ref(st, O.psDays);
        LOG("pvp: level ready (day started %d)", dayReady);
    }
    msgT = std::max(0.f, msgT - dt);
    if (dayReady && !greeted) { greeted = true; Say(mode == GM_Waves ? "Волна 1" : mode == GM_Survive ? "Бегите!" : "К бою!"); }
    Il2CppObject *ec = Ref(st, O.psEC), *pick = Ref(st, O.psPick), *days = Ref(st, O.psDays);
    bool dead = il2::At<bool>(st, off_killed) || il2::At<bool>(st, O.psJump);
    hidden = false;
    for (int off : O.psHide) hidden |= il2::At<bool>(st, off);
    if (Helped()) cheated |= !over;
    if (dead && !wasDead) {
        hp = 0; dayReady = false;
        if (!over) {
            ++his;
            if (Def().rounds ? his >= g_cfg.pvpRounds : mode == GM_Survive || (mode == GM_Waves && --lives <= 0)) Finish(false);
            else Say(mode == GM_Waves ? "Осталось жизней: " + std::to_string(lives) : Def().rounds ? "Раунд проигран" : "Вы убиты");
        }
    }
    if (!dead && wasDead) {     // a new day: both sides are whole again
        hp = g_cfg.pvpHpMine;
        for (Foe& f : foes) {
            f.doneWave = 0;
            if (ec && il2::At<bool>(ec, f.killed)) ReturnIn(ec, f, over); else Heal(f);
        }
    }
    wasDead = dead;
    if (days && off_curDay >= 0 && dead) il2::At<float>(days, off_curDay) = 1.f;     // there is no last day here
    if (dt > 0 && !over && greeted && (mode == GM_Survive ? dayReady && !dead && !hidden : true)) {
        int minute = (int)(gameClock / 60.f);
        gameClock += dt;
        if (mode == GM_Time && gameClock >= kTimeAttack) Finish(true);
        if (mode == GM_Survive && (int)(gameClock / 60.f) > minute && Level() > std::clamp(g_cfg.pvpLevel + minute, 0, 5)) Say("Враги ускорились");
    }
    if (dt > 0 && ec) {
        for (int i = 0; i < 2; ++i) if (i == F_Grandpa || Def().granny) Enemy(ec, i, dt, dead);
        if (mode == GM_Waves && !over && !dead) NextWave(ec);
    }
    if (dt > 0 && pick && Def().gun && dayReady && !dead && !g_menuOpen) Weapon(pick, dt);
    if (dt > 0 && (npcT -= dt) <= 0) { npcT = 1.f; RemoveOthers(); }
    bool down[2] = {Key(VK_RETURN), Key(VK_BACK)};
    if (over && !quitting && !g_menuOpen && !pz::shown && GameFocused()) {
        if (down[0] && !keyWas[0]) Start(true);
        else if (down[1] && !keyWas[1]) Leave();
    }
    keyWas[0] = down[0]; keyWas[1] = down[1];
    Publish();
}

// The wake-up sequence is over: the player can move.
void DayStarted(Il2CppObject* days) {
    il2::GcFree(startedH);
    startedH = il2::Alive(days) ? il2::GcNew(days) : 0;
    if (On()) { dayReady = giveNow = true; emptyT = 0; for (Foe& f : foes) f.huntT = 5.f; }
}

void Init() {
    void *ps = k_PlayerStatus, *pr = il2::Class(GAME, "", "PickRay"), *ec = il2::Class(GAME, "", "EnemyController");
    void* prefs = il2::Class("UnityEngine.CoreModule.dll", "UnityEngine", "PlayerPrefs");
    void* audio = il2::Class("UnityEngine.AudioModule.dll", "UnityEngine", "AudioSource");
    k_Anim = il2::Class("UnityEngine.AnimationModule.dll", "UnityEngine", "Animation");
    bool ok = off_killed >= 0;
    auto field = [&](int& off, void* k, const char* name) { off = k ? il2::FieldOffset(k, name) : -1; if (off < 0) { LOG("pvp: no field %s", name); ok = false; } };
    field(O.psPick, ps, "PickRay"); field(O.psEC, ps, "EC"); field(O.psDays, ps, "Days"); field(O.psJump, ps, "IsJumpscared"); field(O.psHurt, ps, "SoundHurt");
    field(O.psHide[0], ps, "HidingUnderThings"); field(O.psHide[1], ps, "HidingInClosets"); field(O.psHide[2], ps, "HidingFromHouseEnemy");
    field(O.hand, pr, "H_DSH"); field(O.drop, pr, "Drop1"); field(O.ammo, pr, "AmmoAmount");
    for (int i = 0; i < 2; ++i) {
        Foe& f = foes[i];
        std::string who = i == F_Granny ? "Granny" : "Grandpa";
        f.k = il2::Class(GAME, "", f.cls);
        field(f.go, ec, who.c_str()); field(f.killed, ec, (who + "Killed").c_str()); field(f.gone, ec, (who + "GoneText").c_str());
        field(f.timer, ec, ("Timer" + who + "Recover").c_str()); field(f.timerMax, ec, ("MaxTimerRecover" + who).c_str()); field(f.doll, ec, ("Ragdoll" + who).c_str());
        field(f.target, f.k, "CurrentTarget"); field(f.player, f.k, "Player"); field(f.reach, f.k, "DistanceJumpscare"); field(f.hit, f.k, "HitSound");
        field(f.dying, f.k, "IsDying"); field(f.caught, f.k, "CaughtPlayer"); field(f.blind, f.k, "IsBlind"); field(f.walking, f.k, "IsWalking"); field(f.idle, f.k, "IsIdle");
        field(f.searching, f.k, "IsSearching"); field(f.sound, f.k, "IsFollowingSound"); field(f.chasing, f.k, "IsChasing");
        f.start = il2::Method(f.k, "Start", 0);
        f.chase = il2::Method(f.k, "ChaseAction", 0);
    }
    field(O.shotgun, foes[F_Grandpa].k, "Shotgun");
    m_PickShooty = il2::Method(pr, "PickShooty", 0);
    m_Play = il2::Method(audio, "Play", 0);
    m_Clip = il2::Method(audio, "PlayClipAtPoint", 2);
    i_Find = reinterpret_cast<decltype(i_Find)>(il2::ResolveICall("UnityEngine.GameObject::Find(System.String)"));
    int hooks = 0;
    if (ok && m_PickShooty && k_Anim) {
        void *eyes[2] = {il2::Class(GAME, "", "Eyes_Granny"), il2::Class(GAME, "", "Eyes_Grandpa")};
        hooks += Hook(il2::Fn(prefs, "GetInt", 1), reinterpret_cast<void*>(&hk_GetInt1), &o_GetInt1);
        hooks += Hook(il2::Fn(ec, "GrannyDeathS", 0), reinterpret_cast<void*>(&hk_DeathS<0>), &o_DeathS[0]);
        hooks += Hook(il2::Fn(ec, "GrandpaDeathS", 0), reinterpret_cast<void*>(&hk_DeathS<1>), &o_DeathS[1]);
        hooks += Hook(il2::Fn(il2::Class(GAME, "", "ShootLogic"), "Update", 0), reinterpret_cast<void*>(&hk_ShootUpdate), &o_ShootUpdate);
        hooks += Hook(il2::Fn(foes[0].k, "Start", 0), reinterpret_cast<void*>(&hk_AiStart<0>), &o_AiStart[0]);
        hooks += Hook(il2::Fn(foes[1].k, "Start", 0), reinterpret_cast<void*>(&hk_AiStart<1>), &o_AiStart[1]);
        hooks += Hook(il2::Fn(eyes[0], "FixedUpdate", 0), reinterpret_cast<void*>(&hk_EyesUpdate<0>), &o_EyesUpdate[0]);
        hooks += Hook(il2::Fn(eyes[1], "FixedUpdate", 0), reinterpret_cast<void*>(&hk_EyesUpdate<1>), &o_EyesUpdate[1]);
        hooks += Hook(il2::Fn(ec, "GrandpaySleep", 1), reinterpret_cast<void*>(&hk_Sleep), &o_Sleep);
        hooks += Hook(il2::Fn(prefs, "SetInt", 2), reinterpret_cast<void*>(&hk_SetInt), &o_SetInt);
        if (void* f = il2::Fn(prefs, "GetInt", 2)) Hook(f, reinterpret_cast<void*>(&hk_GetInt2), &o_GetInt2);
    }
    ready = hooks == 10 && o_NormalDeath;
    LOG("pvp: ready=%d fields=%d hooks=%d/10 death=%d methods=%d%d%d find=%d", ready, ok, hooks, o_NormalDeath != nullptr, !!m_PickShooty, !!m_Play, !!m_Clip, i_Find != nullptr);
}
} // namespace pvp
