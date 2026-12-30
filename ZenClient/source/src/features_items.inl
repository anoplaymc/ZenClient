// ZenClient - puts any item of the game into the player's hands (the list: items.hpp).
// Included from features.cpp inside its anonymous namespace. Unity main thread only.
//
// The game does the work, as if the item had been picked up from the floor: PickRay.CheckItemDropping drops what is
// held, Inventory.PickupItem shows the new item. The double shotgun, the crossbow and the two traps are not in the
// Inventory list; PickRay handles them apart, and so does this file.
namespace items {
void *k_PickRay = nullptr;
const MethodInfo *m_Drop = nullptr, *m_Pickup = nullptr, *m_Shotgun = nullptr, *m_Shooty = nullptr, *m_Sound = nullptr;
struct { int pick = -1, jump = -1, inv = -1, defs = -1, name = -1, hand = -1, drop1 = -1, as = -1, clip = -1, clipCross = -1, charged = -1, loaded = -1, ammo = -1, spray = -1, baton = -1; } O;
int apart[kGameItemCount];              // offset of the hand object in PickRay, 0: the item is in the Inventory list
bool ready = false;
uint32_t statusH = 0;
float timer = 0;

Il2CppObject* Ref(Il2CppObject* o, int off) { Il2CppObject* r = o && off >= 0 ? il2::At<Il2CppObject*>(o, off) : nullptr; return il2::Alive(r) ? r : nullptr; }
Il2CppObject* Status() {
    Il2CppObject* st = il2::GcGet(statusH);
    if (il2::Alive(st)) return st;
    il2::GcFree(statusH); statusH = 0;
    Il2CppArray* a = U::FindObjectsOfType(k_PlayerStatus);
    if (il2::ArrayLen(a) <= 0) return nullptr;
    st = (Il2CppObject*)a->items[0];
    statusH = il2::GcNew(st);
    return st;
}
bool Same(Il2CppString* s, const char* t) {
    int n = (int)strlen(t);
    if (!s || s->length != n) return false;
    for (int i = 0; i < n; ++i) if (s->chars[i] != (char16_t)t[i]) return false;
    return true;
}
// The object shown in the hands for item i; null when this level does not have it.
Il2CppObject* HandOf(Il2CppObject* pick, int i) {
    if (apart[i]) return Ref(pick, apart[i]);
    Il2CppObject *inv = Ref(pick, O.inv), *list = inv ? il2::At<Il2CppObject*>(inv, O.defs) : nullptr;     // List<ItemDefs>
    Il2CppArray* arr = list ? il2::At<Il2CppArray*>(list, 0x10) : nullptr;
    int n = arr ? std::min(il2::At<int>(list, 0x18), (int)il2::ArrayLen(arr)) : 0;
    for (int k = 0; k < n; ++k) {
        Il2CppObject* d = (Il2CppObject*)arr->items[k];
        if (d && Same(il2::At<Il2CppString*>(d, O.name), kGameItems[i].key)) return Ref(d, O.hand);
    }
    return nullptr;
}
// Weapons are given ready to use. False: the item has nothing to charge.
bool Charge(Il2CppObject* pick, const char* key) {
    auto is = [&](const char* k) { return !strcmp(key, k); };
    if (is("H_DSH")) il2::At<float>(pick, O.ammo) = 2.f;
    else if (is("H_CR")) il2::At<bool>(pick, O.charged) = true;
    else if (is("RegShotgun")) il2::At<bool>(pick, O.loaded) = true;
    else if (is("Spray")) il2::At<float>(pick, O.spray) = 6.f;              // the game's own full values
    else if (is("ElectricBaton")) il2::At<float>(pick, O.baton) = 2.f;
    else return false;
    return true;
}

void Give(int i) {
    if (i < 0 || i >= kGameItemCount) return;
    const GameItemDef& d = kGameItems[i];
    auto say = [&](const std::string& t, int kind) { Toast(t, kind, TC_Game); };
    if (!ready) { say("Выдача предметов не работает с этой версией игры", TK_Error); return; }
    Il2CppObject *st = g_inGame ? Status() : nullptr, *pick = Ref(st, O.pick);
    if (!pick) { say("Предметы можно брать только во время забега", TK_Warning); return; }
    if (il2::At<bool>(st, off_killed) || il2::At<bool>(st, O.jump) || !U::ActiveInHierarchy(U::GameObjectOf(pick))) { say("Сейчас взять предмет нельзя, подождите начала дня", TK_Warning); return; }
    Il2CppObject* hand = HandOf(pick, i);
    if (!hand) { say(std::string("Этого предмета нет на уровне: ") + d.name, TK_Error); return; }
    ti::Cheat();
    if (pvp::On()) pvp::cheated |= !pvp::over;          // no records with items out of nowhere
    if (U::ActiveSelf(hand)) {
        say(std::string(Charge(pick, d.key) ? "Заряжено: " : "Уже в руках: ") + d.name, TK_Info);
        return;
    }
    il2::Invoke(m_Drop, pick, nullptr);
    Charge(pick, d.key);
    bool ok = true;
    if (apart[i]) {
        if (!strcmp(d.key, "H_DSH")) il2::Invoke(m_Shooty, pick, nullptr, &ok);
        U::SetActive(hand, true);
        Il2CppObject *as = Ref(pick, O.as), *clip = Ref(pick, strcmp(d.key, "H_CR") ? O.clip : O.clipCross);
        void* a[1] = {clip};
        if (m_Sound && as && clip) il2::Invoke(m_Sound, as, a);
    } else {
        void* a[1] = {il2::Str(d.key)};
        il2::Invoke(m_Pickup, Ref(pick, O.inv), a, &ok);
        if (!strcmp(d.key, "RegShotgun")) il2::Invoke(m_Shotgun, pick, nullptr);
    }
    U::SetActive(Ref(pick, O.drop1), true);             // the "drop" hint: something is held
    ok = ok && U::ActiveSelf(hand);
    LOG("items: %s ok=%d", d.key, ok);
    say((ok ? "В руках: " : "Не удалось взять: ") + std::string(d.name), ok ? TK_Success : TK_Error);
    timer = 0;
}

int HeldNow() {
    if (ready && g_inGame)
        if (Il2CppObject* pick = Ref(Status(), O.pick))
            for (int i = 0; i < kGameItemCount; ++i) if (U::ActiveSelf(HandOf(pick, i))) return i;
    return -1;
}
// What is held, for the menu.
void Tick(float dt) {
    if ((timer -= dt) > 0) return;
    timer = 0.25f;
    int held = g_menuOpen ? HeldNow() : -1;

    std::lock_guard<std::mutex> lk(g_snap.mtx);
    g_snap.held = held;
}

void Init() {
    k_PickRay = il2::Class(GAME, "", "PickRay");
    void *inv = il2::Class(GAME, "", "Inventory"), *def = il2::Class(GAME, "", "ItemDefs");
    bool ok = off_killed >= 0;
    auto field = [&](int& off, void* k, const char* name) { off = k ? il2::FieldOffset(k, name) : -1; if (off < 0) { LOG("items: no field %s", name); ok = false; } };
    field(O.pick, k_PlayerStatus, "PickRay"); field(O.jump, k_PlayerStatus, "IsJumpscared");
    field(O.inv, k_PickRay, "Inventory"); field(O.drop1, k_PickRay, "Drop1"); field(O.as, k_PickRay, "AS"); field(O.clip, k_PickRay, "PickUp"); field(O.clipCross, k_PickRay, "PickCross");
    field(O.charged, k_PickRay, "IsCharged"); field(O.loaded, k_PickRay, "LoadedGun"); field(O.ammo, k_PickRay, "AmmoAmount"); field(O.spray, k_PickRay, "SprayLeft"); field(O.baton, k_PickRay, "ChargePoints");
    field(O.defs, inv, "ItemDefs"); field(O.name, def, "itemName"); field(O.hand, def, "handObject");
    for (int i = 0; i < kGameItemCount; ++i) { apart[i] = 0; if (!strncmp(kGameItems[i].key, "H_", 2)) field(apart[i], k_PickRay, kGameItems[i].key); }
    m_Drop = il2::Method(k_PickRay, "CheckItemDropping", 0);
    m_Shotgun = il2::Method(k_PickRay, "PickShotgun", 0);
    m_Shooty = il2::Method(k_PickRay, "PickShooty", 0);
    m_Pickup = il2::Method(inv, "PickupItem", 1);
    m_Sound = il2::Method(il2::Class("UnityEngine.AudioModule.dll", "UnityEngine", "AudioSource"), "PlayOneShot", 1);
    ready = ok && m_Drop && m_Shotgun && m_Shooty && m_Pickup;
    LOG("items: ready=%d fields=%d methods=%d%d%d%d%d", ready, ok, !!m_Drop, !!m_Shotgun, !!m_Shooty, !!m_Pickup, !!m_Sound);
}
} // namespace items
