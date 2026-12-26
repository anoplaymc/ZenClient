// ZenClient - PvP mode: a shotgun duel with Grandpa in the house, made of the game's own parts.
// Included from features.cpp inside its anonymous namespace. Unity main thread only.
//
// The level is the normal one. While the mode is on:
//  * PlayerPrefs.GetInt answers "Grandpa = 2 (shotgun)", "Granny = 0" and so on. Nothing is written, so the
//    player's own settings stay as they are; writes of the game to the same keys are ignored.
//  * Grandpa aims, shoots and walks with the game's own AI (AI_Grandpa, Eyes_Grandpa, ShootLogic).
//  * The player holds the double-barrelled shotgun of the game (PickRay.PickShooty / ShootGun2).
//  * PlayerStatus.NormalDeath (called by Grandpa's shot) and EnemyController.GrandpaDeathS (called by the player's
//    shot) take health first and run the original death only at zero. Respawns are the game's own as well: a new
//    day for the player, EnemyController.SpawnGrandpa for Grandpa.
namespace pvp {
enum Phase { PH_Off, PH_Loading, PH_Run };
int phase = PH_Off;
bool On() { return phase != PH_Off; }

// ---- game side
void *k_AI = nullptr, *k_Anim = nullptr;
const MethodInfo *m_PickShooty = nullptr, *m_Chase = nullptr, *m_Play = nullptr, *m_Clip = nullptr;
Il2CppObject* (*i_Find)(Il2CppString*) = nullptr;
struct {
    int psPick = -1, psEC = -1, psDays = -1, psJump = -1, psHurt = -1;
    int hand = -1, drop = -1, ammo = -1;
    int grandpa = -1, killed = -1, timer = -1, timerMax = -1, gone = -1;
    int shotgun = -1, target = -1, player = -1, reach = -1, hit = -1, dying = -1, caught = -1, blind = -1;
    int walking = -1, idle = -1, searching = -1, sound = -1, chasing = -1;
} O;
bool ready = false;

UpdateFn o_ShootUpdate = nullptr, o_NormalDeath = nullptr, o_GrandpaDeathS = nullptr, o_AiStart = nullptr, o_EyesUpdate = nullptr;
void (*o_Sleep)(Il2CppObject*, int, const MethodInfo*) = nullptr;
int (*o_GetInt1)(Il2CppString*, const MethodInfo*) = nullptr;
int (*o_GetInt2)(Il2CppString*, int, const MethodInfo*) = nullptr;
void (*o_SetInt)(Il2CppString*, int, const MethodInfo*) = nullptr;
bool aiRead = false, inShot = false;    // inside Grandpa's AI / inside his shot

// ---- match
uint32_t statusH = 0, aiH = 0, oldH = 0, startedH = 0;   // oldH: PlayerStatus of the level being left; startedH: Days whose morning is over
float hp = 0, foe = 0;
int mine = 0, his = 0, hits = 0, hurts = 0;
bool over = false, won = false, wasDead = false, wasKilled = false, dayReady = false, keyWas[2] = {};
unsigned long long loadAt = 0;
int levelScene = -1;      // scene of the match, -1 while it is being loaded from the main menu
bool giveNow = false, greeted = false;
float emptyT = 0, shotT = 0, huntT = 0, npcT = 0, goneT = 0, lastAmmo = 2.f, ownReach = 0.f;
float msgT = 0; std::string msg;
bool quitting = false;

void Say(const char* t) { msg = t; msgT = 2.6f; }
Il2CppObject* Ref(Il2CppObject* o, int off) { Il2CppObject* r = o && off >= 0 ? il2::At<Il2CppObject*>(o, off) : nullptr; return il2::Alive(r) ? r : nullptr; }

// ---------------------------------------------------------------- settings of the run
struct Pref { const char* key; int value; };
const Pref kPrefs[] = {{"Grandpa", 2}, {"Granny", 0}, {"GrannyWP", 0}, {"Diff", 1}, {"SlendrinaEnemy", 0}, {"Extras", 0},
                       {"MoreTraps", 0}, {"PoisonTrap", 0}, {"GlitchesAndShit", 0}};
// The main menu reads its settings before the next Tick can end the mode: it must see the real ones.
bool LevelLeft() { return levelScene >= 0 && U::ActiveSceneIndex() != levelScene; }
bool Forced(Il2CppString* k, int& v) {
    if (phase == PH_Off || !k || LevelLeft()) return false;
    for (auto& p : kPrefs) {
        int n = (int)strlen(p.key);
        if (k->length != n) continue;
        bool same = true;
        for (int i = 0; same && i < n; ++i) same = k->chars[i] == (char16_t)p.key[i];
        if (!same) continue;
        v = p.value;
        // The house is loaded on Normal (light, no fog); Grandpa's speed, reaction and sight come from the chosen level.
        if (aiRead && !strcmp(p.key, "Diff")) v = std::clamp(g_cfg.pvpLevel, 0, 5);
        return true;
    }
    return false;
}
int hk_GetInt1(Il2CppString* k, const MethodInfo* mi) { int v; return Forced(k, v) ? v : o_GetInt1(k, mi); }
int hk_GetInt2(Il2CppString* k, int def, const MethodInfo* mi) { int v; return Forced(k, v) ? v : o_GetInt2(k, def, mi); }
void hk_SetInt(Il2CppString* k, int value, const MethodInfo* mi) { int v; if (!Forced(k, v)) o_SetInt(k, value, mi); }

// ---------------------------------------------------------------- hits
void PlaySound(Il2CppObject* clip, V3 at) {
    if (!m_Clip || !il2::Alive(clip)) return;
    void* args[2] = {clip, &at};
    il2::Invoke(m_Clip, nullptr, args);
}
Il2CppObject* AiOf(Il2CppObject* ec) {
    Il2CppObject* a = il2::GcGet(aiH);
    if (il2::Alive(a)) return a;
    il2::GcFree(aiH); aiH = 0;
    Il2CppArray* l = U::ComponentsIn(Ref(ec, O.grandpa), k_AI, false, true);
    if (il2::ArrayLen(l) <= 0) return nullptr;
    a = (Il2CppObject*)l->items[0];
    aiH = il2::GcNew(a);
    return a;
}

void hk_ShootUpdate(Il2CppObject* self, const MethodInfo* mi) { inShot = On(); o_ShootUpdate(self, mi); inShot = false; }
void hk_NormalDeath(Il2CppObject* self, const MethodInfo* mi) {
    if (g_cfg.god) return;
    if (phase == PH_Run) {
        if (over) return;
        if (inShot && !il2::At<bool>(self, off_killed)) {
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
void hk_GrandpaDeathS(Il2CppObject* self, const MethodInfo* mi) {
    if (phase == PH_Run) {
        if (over) return;
        Il2CppObject *ai = AiOf(self), *cam = U::MainCamera();
        float k = 1.f;
        if (ai && cam) {        // full damage up to 5 m, 40 % from 20 m
            float d = U::Len(U::Pos(U::TransformOf(ai)) - U::Pos(U::TransformOf(cam)));
            k = std::clamp(1.f - (d - 5.f) / 15.f * 0.6f, 0.4f, 1.f);
        }
        foe -= g_cfg.pvpDmgMine * k;
        ++hits;
        if (foe > 0.5f) {
            if (ai && m_Chase && !g_cfg.invisible) il2::Invoke(m_Chase, ai, nullptr);     // he turns on the attacker
            if (ai && m_Play) il2::Invoke(m_Play, Ref(ai, O.hit), nullptr);
            return;
        }
        foe = 0;
    }
    o_GrandpaDeathS(self, mi);
}
// In the normal game Grandpa goes to bed at some waypoints; here he just stands for a moment.
void hk_Sleep(Il2CppObject* self, int spot, const MethodInfo* mi) {
    Il2CppObject* ai = phase == PH_Run ? AiOf(self) : nullptr;
    if (!ai) { o_Sleep(self, spot, mi); return; }
    il2::At<bool>(ai, O.walking) = false;
    il2::At<bool>(ai, O.idle) = true;
}
void hk_AiStart(Il2CppObject* self, const MethodInfo* mi) {
    aiRead = On(); o_AiStart(self, mi); aiRead = false;
    if (On()) ownReach = il2::At<float>(self, O.reach);
}
void hk_EyesUpdate(Il2CppObject* self, const MethodInfo* mi) { aiRead = On(); o_EyesUpdate(self, mi); aiRead = false; }

// ---------------------------------------------------------------- flow
void Reset() {
    hp = g_cfg.pvpHpMine; foe = g_cfg.pvpHpHis;
    mine = his = hits = hurts = 0;
    over = won = wasDead = wasKilled = dayReady = quitting = false;
    emptyT = shotT = npcT = goneT = 0; lastAmmo = 2.f; huntT = 6.f;
    il2::GcFree(aiH); aiH = 0;
    msg.clear(); msgT = 0; giveNow = greeted = false;
}
void Publish() {
    Il2CppObject* st = il2::GcGet(statusH);
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    PvpSnap& s = g_snap.pvp;
    s.on = On(); s.fight = phase == PH_Run && il2::Alive(st);
    s.hp = hp; s.hpMax = g_cfg.pvpHpMine; s.foe = foe; s.foeMax = g_cfg.pvpHpHis;
    s.mine = mine; s.his = his; s.need = g_cfg.pvpRounds;
    s.over = over; s.won = won; s.hits = hits; s.hurts = hurts;
    s.respawn = wasKilled && !over ? std::max(0.f, g_cfg.pvpRespawn - goneT) : 0.f;
    s.ammo = (int)std::lround(lastAmmo); s.dead = wasDead;
    s.msg = msgT > 0 ? msg : std::string(); s.msgT = msgT;
}
void Off(const char* why) {
    if (!On()) return;
    phase = PH_Off;
    il2::GcFree(statusH); il2::GcFree(aiH); il2::GcFree(oldH); statusH = aiH = oldH = 0;
    LOG("pvp: off (%s)", why);
    Publish();
}
bool PauseAlive() { return pz::selfH && il2::Alive(il2::GcGet(pz::selfH)) && U::FrameCount() - pz::lastFrame <= 10; }

void Start() {
    if (!ready) { Toast("Режим PvP не работает с этой версией игры", TK_Error, TC_Game); return; }
    Il2CppObject* mm = g_inMenu ? il2::GcGet(g_mainMenuH) : nullptr;
    const MethodInfo* play = il2::Method(k_MainMenu, "OnClickPlay", 0);
    if (g_inGame && PauseAlive()) {
        if (pz::leaving) return;
        Il2CppArray* a = U::FindObjectsOfType(k_PlayerStatus);
        il2::GcFree(oldH);
        oldH = il2::ArrayLen(a) > 0 ? il2::GcNew((Il2CppObject*)a->items[0]) : 0;
        levelScene = U::ActiveSceneIndex();
        Reset(); phase = PH_Loading; loadAt = GetTickCount64();
        pz::after.push_back([] { pz::Do(BA_Restart); });        // the game's own Restart Run: it also ends the pause
    } else if (il2::Alive(mm) && play) {
        if (phase == PH_Loading) return;
        levelScene = -1;
        il2::GcFree(oldH); oldH = 0;
        Reset(); phase = PH_Loading; loadAt = GetTickCount64();
        il2::Invoke(play, mm, nullptr);
    } else { Toast("Откройте главное меню или начните забег", TK_Warning, TC_Game); return; }
    LOG("pvp: starting (level %d, first to %d)", g_cfg.pvpLevel, g_cfg.pvpRounds);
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
    LOG("pvp: match over %d:%d", mine, his);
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
    if (ammo < lastAmmo - 0.5f) { shotT = 0; huntT = 0; }      // Grandpa hears the shot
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
        if (n.type == 1 || n.type == 7) continue;       // Grandpa; the crow only guards its nest
        Il2CppArray* a = U::FindObjectsOfType(n.klass);
        for (int i = 0; i < il2::ArrayLen(a); ++i) {
            Il2CppObject* go = U::GameObjectOf((Il2CppObject*)a->items[i]);
            static int logged = 0;
            if (++logged <= 30) LOG("pvp: %s switched off", U::Name(go).c_str());
            U::SetActive(go, false);
        }
    }
}

void Grandpa(Il2CppObject* ec, float dt, bool dead) {
    Il2CppObject *go = Ref(ec, O.grandpa), *ai = AiOf(ec);
    if (!go || !ai) return;
    bool killed = il2::At<bool>(ec, O.killed);
    if (killed && !wasKilled) {
        goneT = 0; foe = 0;
        if (!over && !dead) {
            ++mine;
            if (mine >= g_cfg.pvpRounds) Finish(true); else Say("Дед повержен");
            if (g_cfg.pvpHeal) hp = g_cfg.pvpHpMine;
        }
        il2::At<float>(ec, O.timerMax) = over ? 1e9f : g_cfg.pvpRespawn;
        il2::At<float>(ec, O.timer) = 0.f;
        if (Il2CppObject* t = Ref(ec, O.gone)) {      // the game's line says how long its own difficulty would take
            char b[64]; snprintf(b, sizeof b, over ? "Grandpa is gone " : "Grandpa will be back in %.0f seconds ", g_cfg.pvpRespawn);
            U::SetTextOf(t, b);
        }
    }
    if (killed) goneT += dt;
    if (!killed && wasKilled) {
        foe = g_cfg.pvpHpHis; huntT = 3.f;
        if (i_Find && fb::destroy) if (Il2CppObject* r = i_Find(il2::Str("GranpaRagdoll(Clone)"))) fb::destroy(r, 0.f);
    }
    wasKilled = killed;
    if (over) { if (!won && dayReady && !dead && U::ActiveSelf(go)) U::SetActive(go, false); return; }
    if (killed || !U::ActiveInHierarchy(go)) return;
    // the shotgun object is what makes him shoot instead of using the cane
    Il2CppObject* gun = Ref(ai, O.shotgun);
    if (gun && !U::ActiveSelf(gun)) U::SetActive(gun, true);
    il2::At<float>(ai, O.reach) = g_cfg.pvpGrab ? ownReach : -1.f;
    huntT -= dt;
    auto flag = [&](int off) -> bool& { return il2::At<bool>(ai, off); };
    if (!g_cfg.pvpHunt || g_cfg.invisible || huntT > 0 || !dayReady || dead || flag(O.chasing) || flag(O.dying) || flag(O.caught) || flag(O.blind)) return;
    Il2CppObject* pl = Ref(ai, O.player);
    if (!pl) return;
    huntT = 4.f;
    il2::At<V3>(ai, O.target) = U::Pos(pl);
    flag(O.walking) = true; flag(O.idle) = flag(O.searching) = flag(O.sound) = false;
}

void Tick(float dt) {
    if (!On()) return;
    if (phase == PH_Loading) {
        bool old = il2::Alive(il2::GcGet(oldH));       // the level being left is still there
        if (LevelLeft()) { Off("main menu"); return; }
        if (!old && g_inGame && !g_inMenu) phase = PH_Run;
        else if (GetTickCount64() - loadAt > (old ? 20000u : 120000u)) { Off("the level did not load"); Toast("Не удалось запустить режим PvP", TK_Error, TC_Game); return; }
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
    if (dayReady && !greeted) { greeted = true; Say("К бою!"); }
    Il2CppObject *ec = Ref(st, O.psEC), *pick = Ref(st, O.psPick), *days = Ref(st, O.psDays);
    bool dead = il2::At<bool>(st, off_killed) || il2::At<bool>(st, O.psJump);
    if (dead && !wasDead) {
        hp = 0; dayReady = false;
        if (!over) { ++his; if (his >= g_cfg.pvpRounds) Finish(false); else Say("Дед победил в раунде"); }
    }
    if (!dead && wasDead) { hp = g_cfg.pvpHpMine; foe = g_cfg.pvpHpHis; }
    wasDead = dead;
    if (days && off_curDay >= 0 && dead) il2::At<float>(days, off_curDay) = 1.f;     // there is no last day here
    if (dt > 0 && ec) Grandpa(ec, dt, dead);
    if (dt > 0 && pick && dayReady && !dead && !g_menuOpen) Weapon(pick, dt);
    if (dt > 0 && (npcT -= dt) <= 0) { npcT = 1.f; RemoveOthers(); }
    bool down[2] = {Key(VK_RETURN), Key(VK_BACK)};
    if (over && !quitting && !g_menuOpen && !pz::shown && GameFocused()) {
        if (down[0] && !keyWas[0]) Start();
        else if (down[1] && !keyWas[1]) Leave();
    }
    keyWas[0] = down[0]; keyWas[1] = down[1];
    Publish();
}

// The wake-up sequence is over: the player can move.
void DayStarted(Il2CppObject* days) {
    il2::GcFree(startedH);
    startedH = il2::Alive(days) ? il2::GcNew(days) : 0;
    if (On()) { dayReady = giveNow = true; emptyT = 0; huntT = 5.f; }
}

void Init() {
    void *ps = k_PlayerStatus, *pr = il2::Class(GAME, "", "PickRay"), *ec = il2::Class(GAME, "", "EnemyController");
    k_AI = il2::Class(GAME, "", "AI_Grandpa");
    void* prefs = il2::Class("UnityEngine.CoreModule.dll", "UnityEngine", "PlayerPrefs");
    void* audio = il2::Class("UnityEngine.AudioModule.dll", "UnityEngine", "AudioSource");
    k_Anim = il2::Class("UnityEngine.AnimationModule.dll", "UnityEngine", "Animation");
    const struct { int* off; void* k; const char* name; } fields[] = {
        {&O.psPick, ps, "PickRay"}, {&O.psEC, ps, "EC"}, {&O.psDays, ps, "Days"}, {&O.psJump, ps, "IsJumpscared"}, {&O.psHurt, ps, "SoundHurt"},
        {&O.hand, pr, "H_DSH"}, {&O.drop, pr, "Drop1"}, {&O.ammo, pr, "AmmoAmount"},
        {&O.grandpa, ec, "Grandpa"}, {&O.killed, ec, "GrandpaKilled"}, {&O.timer, ec, "TimerGrandpaRecover"}, {&O.timerMax, ec, "MaxTimerRecoverGrandpa"}, {&O.gone, ec, "GrandpaGoneText"},
        {&O.shotgun, k_AI, "Shotgun"}, {&O.target, k_AI, "CurrentTarget"}, {&O.player, k_AI, "Player"}, {&O.reach, k_AI, "DistanceJumpscare"}, {&O.hit, k_AI, "HitSound"},
        {&O.dying, k_AI, "IsDying"}, {&O.caught, k_AI, "CaughtPlayer"}, {&O.blind, k_AI, "IsBlind"}, {&O.walking, k_AI, "IsWalking"}, {&O.idle, k_AI, "IsIdle"},
        {&O.searching, k_AI, "IsSearching"}, {&O.sound, k_AI, "IsFollowingSound"}, {&O.chasing, k_AI, "IsChasing"}};
    bool ok = off_killed >= 0;
    for (auto& f : fields) { *f.off = f.k ? il2::FieldOffset(f.k, f.name) : -1; if (*f.off < 0) { LOG("pvp: no field %s", f.name); ok = false; } }
    m_PickShooty = il2::Method(pr, "PickShooty", 0);
    m_Chase = il2::Method(k_AI, "ChaseAction", 0);
    m_Play = il2::Method(audio, "Play", 0);
    m_Clip = il2::Method(audio, "PlayClipAtPoint", 2);
    i_Find = reinterpret_cast<decltype(i_Find)>(il2::ResolveICall("UnityEngine.GameObject::Find(System.String)"));
    int hooks = 0;
    if (ok && m_PickShooty && k_Anim) {
        hooks += Hook(il2::Fn(prefs, "GetInt", 1), reinterpret_cast<void*>(&hk_GetInt1), &o_GetInt1);
        hooks += Hook(il2::Fn(ec, "GrandpaDeathS", 0), reinterpret_cast<void*>(&hk_GrandpaDeathS), &o_GrandpaDeathS);
        hooks += Hook(il2::Fn(il2::Class(GAME, "", "ShootLogic"), "Update", 0), reinterpret_cast<void*>(&hk_ShootUpdate), &o_ShootUpdate);
        hooks += Hook(il2::Fn(k_AI, "Start", 0), reinterpret_cast<void*>(&hk_AiStart), &o_AiStart);
        hooks += Hook(il2::Fn(il2::Class(GAME, "", "Eyes_Grandpa"), "FixedUpdate", 0), reinterpret_cast<void*>(&hk_EyesUpdate), &o_EyesUpdate);
        hooks += Hook(il2::Fn(ec, "GrandpaySleep", 1), reinterpret_cast<void*>(&hk_Sleep), &o_Sleep);
        hooks += Hook(il2::Fn(prefs, "SetInt", 2), reinterpret_cast<void*>(&hk_SetInt), &o_SetInt);
        if (void* f = il2::Fn(prefs, "GetInt", 2)) Hook(f, reinterpret_cast<void*>(&hk_GetInt2), &o_GetInt2);
    }
    ready = hooks == 7 && o_NormalDeath;
    LOG("pvp: ready=%d fields=%d hooks=%d/7 death=%d methods=%d%d%d%d find=%d", ready, ok, hooks, o_NormalDeath != nullptr, !!m_PickShooty, !!m_Chase, !!m_Play, !!m_Clip, i_Find != nullptr);
}
} // namespace pvp
