#include "mapworld.hpp"
#include "maps.hpp"
#include "state.hpp"
#include "log.hpp"
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>
#include <vector>

using U::V3;

namespace {

struct Color { float r, g, b, a; };
struct Quat { float x, y, z, w; };

Il2CppObject* (*i_CreatePrimitive)(int);
Il2CppObject* (*i_Find)(Il2CppString*);
void (*i_SetActive)(Il2CppObject*, bool);
Il2CppObject* (*i_AddComp)(Il2CppObject*, Il2CppObject*);
void (*i_CreateGo)(Il2CppObject*, Il2CppString*);
Il2CppObject* (*i_Clone)(Il2CppObject*);
void (*i_Destroy)(Il2CppObject*, float);
void (*i_SetName)(Il2CppObject*, Il2CppString*);
void (*i_SetRot)(Il2CppObject*, Quat*);
void (*i_GetRot)(Il2CppObject*, Quat*);
void (*i_SetScale)(Il2CppObject*, V3*);
void (*i_GetScale)(Il2CppObject*, V3*);
Il2CppObject* (*i_GetMaterial)(Il2CppObject*);
Il2CppObject* (*i_GetSharedMaterial)(Il2CppObject*);
void (*i_SetMaterial)(Il2CppObject*, Il2CppObject*);
void (*i_SetColor)(Il2CppObject*, int, Color*);
Il2CppObject* (*i_GetShader)(Il2CppObject*);
int (*i_PropId)(Il2CppString*);
void (*i_SetCarving)(Il2CppObject*, bool);
void (*i_LightType)(Il2CppObject*, int);
void (*i_LightRange)(Il2CppObject*, float);
void (*i_LightIntensity)(Il2CppObject*, float);
void (*i_LightColor)(Il2CppObject*, Color*);
bool (*i_GetFog)();
void (*i_SetFog)(bool);
void (*i_GetFogColor)(Color*);
void (*i_SetFogColor)(Color*);
int (*i_GetFogMode)();
void (*i_SetFogMode)(int);
float (*i_GetFogStart)();
void (*i_SetFogStart)(float);
float (*i_GetFogEnd)();
void (*i_SetFogEnd)(float);
void (*i_GetAmb)(Color*);
void (*i_SetAmb)(Color*);
int (*i_GetAmbMode)();
void (*i_SetAmbMode)(int);
void *k_Obstacle, *k_Light, *k_MeshRenderer;
bool g_core = false, g_fogOk = false, g_ambOk = false;

template <typename T> void R(T& f, const char* name) { f = reinterpret_cast<T>(il2::ResolveICall(name)); }

// ---- selection (any thread)
std::mutex g_mtx;
std::string g_status = "Появится после начала игры";
std::atomic<unsigned> g_request{0};
void Status(const std::string& s) { std::lock_guard<std::mutex> lk(g_mtx); g_status = s; }

// ---- main thread state
struct Moved { uint32_t go; V3 pos, scale; Quat rot; };
std::shared_ptr<MapLayout> g_layout;      // selected map
bool g_built = false;                     // everything of g_layout is in the level
size_t g_step = 0;                        // objects created so far
std::vector<uint32_t> g_made, g_hidden;
std::vector<Moved> g_moved;
uint32_t g_levelPlayer = 0, g_fallback = 0;
V3 g_origin{0, 0, 0}, g_home{0, 0, 0};
int g_day = 0, g_colorId = -1, g_missing = 0;
bool g_teleported = false, g_env = false;
float g_wait = 0.f;
struct { bool fog; Color fogColor; int fogMode; float fogStart, fogEnd; Color amb; int ambMode; } g_old;

V3 At(const float* p) { return g_origin + V3{p[0], p[1], p[2]}; }

// Unity's Euler order: Z, then X, then Y.
Quat Euler(const float* deg) {
    const float k = 3.14159265f / 360.f;
    float cx = std::cos(deg[0] * k), sx = std::sin(deg[0] * k), cy = std::cos(deg[1] * k), sy = std::sin(deg[1] * k), cz = std::cos(deg[2] * k), sz = std::sin(deg[2] * k);
    return {cy * sx * cz + sy * cx * sz, sy * cx * cz - cy * sx * sz, cy * cx * sz - sy * sx * cz, cy * cx * cz + sy * sx * sz};
}

// GameObject -> Transform (U::TransformOf takes components only).
Il2CppObject* TransformOfGo(Il2CppObject* go) {
    static const auto fn = reinterpret_cast<Il2CppObject* (*)(Il2CppObject*, const MethodInfo*)>(il2::Fn(U::C.GameObject, "get_transform", 0));
    return il2::Alive(go) && fn ? fn(go, nullptr) : nullptr;
}
Il2CppObject* ComponentOfGo(Il2CppObject* go, void* klass) {
    Il2CppObject* tr = TransformOfGo(go);
    return tr && klass ? U::GetComponent(tr, klass) : nullptr;
}

void Place(Il2CppObject* tr, const MapPose& p, bool world) {
    if (p.hasPos) U::SetPos(tr, world ? At(p.pos) : V3{p.pos[0], p.pos[1], p.pos[2]});
    if (p.hasRot) { Quat q = Euler(p.rot); i_SetRot(tr, &q); }
    if (p.hasScale) { V3 s{p.scale[0], p.scale[1], p.scale[2]}; i_SetScale(tr, &s); }
}

// The default material uses a shader the game may not ship; then a material of the level is used instead.
bool ShaderMissing(Il2CppObject* mat) {
    if (!il2::Alive(mat)) return true;
    Il2CppObject* sh = i_GetShader ? i_GetShader(mat) : nullptr;
    return i_GetShader && (!il2::Alive(sh) || U::Name(sh).find("InternalError") != std::string::npos);
}
Il2CppObject* FallbackMaterial() {
    Il2CppObject* m = il2::GcGet(g_fallback);
    if (il2::Alive(m)) return m;
    il2::GcFree(g_fallback);
    g_fallback = 0;
    if (!i_GetSharedMaterial || !k_MeshRenderer) return nullptr;
    Il2CppArray* a = U::FindObjectsOfType(k_MeshRenderer);
    for (int i = 0; i < il2::ArrayLen(a); ++i) {
        m = i_GetSharedMaterial((Il2CppObject*)a->items[i]);
        if (ShaderMissing(m) || U::Name(m).find("Default-") == 0) continue;
        g_fallback = il2::GcNew(m);
        LOG("map: default shader is missing, using material '%s'", U::Name(m).c_str());
        return m;
    }
    return nullptr;
}
void Paint(Il2CppObject* go, const float* c) {
    Il2CppObject* r = ComponentOfGo(go, k_MeshRenderer);
    if (!r || !i_GetMaterial) return;
    Il2CppObject* m = i_GetMaterial(r);
    if (ShaderMissing(m) && i_SetMaterial) {
        Il2CppObject* f = FallbackMaterial();
        if (!f) return;
        i_SetMaterial(r, f);
        m = i_GetMaterial(r);
    }
    if (g_colorId < 0 && i_PropId) g_colorId = i_PropId(il2::Str("_Color"));
    Color col{c[0], c[1], c[2], c[3]};
    if (il2::Alive(m) && i_SetColor && g_colorId >= 0) i_SetColor(m, g_colorId, &col);
}

Il2CppObject* FindGo(const std::string& name) {
    Il2CppObject* go = i_Find(il2::Str(name.c_str()));
    if (!il2::Alive(go)) { if (++g_missing <= 10) LOG("map: object not found: %s", name.c_str()); return nullptr; }
    return go;
}

void MakeObject(const MapObject& o) {
    Il2CppObject* go = i_CreatePrimitive(o.shape);
    if (!il2::Alive(go)) { ++g_missing; return; }
    g_made.push_back(il2::GcNew(go));
    if (i_SetName) i_SetName(go, il2::Str("ZenMap"));
    Place(TransformOfGo(go), o.pose, true);
    Paint(go, o.color);
    if (!o.collider) U::SetColliderEnabled(ComponentOfGo(go, U::C.Collider), false);
    if (o.navBlock && k_Obstacle && i_SetCarving) {
        Il2CppObject* ob = i_AddComp(go, il2::TypeObject(k_Obstacle));   // 1x1x1 by default, scaled with the object
        if (il2::Alive(ob)) i_SetCarving(ob, true);
    }
}
void MakeClone(const MapClone& c) {
    Il2CppObject* src = FindGo(c.source);
    Il2CppObject* go = src ? i_Clone(src) : nullptr;
    if (!il2::Alive(go)) return;
    g_made.push_back(il2::GcNew(go));
    Place(TransformOfGo(go), c.pose, true);
    i_SetActive(go, true);
}
void MakeLight(const MapLight& l) {
    if (!k_Light || !i_LightType) return;
    Il2CppObject* go = il2::New(U::C.GameObject);
    if (!go) return;
    i_CreateGo(go, il2::Str("ZenMap Light"));
    if (!il2::Alive(go)) return;
    g_made.push_back(il2::GcNew(go));
    U::SetPos(TransformOfGo(go), At(l.pos));
    Il2CppObject* li = i_AddComp(go, il2::TypeObject(k_Light));
    if (!il2::Alive(li)) return;
    i_LightType(li, 2);                       // Point
    if (i_LightRange) i_LightRange(li, l.range);
    if (i_LightIntensity) i_LightIntensity(li, l.intensity);
    Color c{l.color[0], l.color[1], l.color[2], 1.f};
    if (i_LightColor) i_LightColor(li, &c);
}
void MoveObject(const MapEdit& e) {
    Il2CppObject* go = FindGo(e.target);
    Il2CppObject* tr = TransformOfGo(go);
    if (!tr) return;
    Moved m{il2::GcNew(go), U::Pos(tr), {1, 1, 1}, {0, 0, 0, 1}};
    i_GetScale(tr, &m.scale);
    i_GetRot(tr, &m.rot);
    g_moved.push_back(m);
    Place(tr, e.pose, true);
}
void HideObject(const std::string& name) {
    if (Il2CppObject* go = FindGo(name)) { g_hidden.push_back(il2::GcNew(go)); i_SetActive(go, false); }
}

void SetEnvironment(const MapLayout& l) {
    if (g_env) return;
    bool fog = l.hasFog && g_fogOk, amb = l.hasAmbient && g_ambOk;
    if (!fog && !amb) return;
    g_env = true;
    if (g_fogOk) { g_old.fog = i_GetFog(); i_GetFogColor(&g_old.fogColor); g_old.fogMode = i_GetFogMode(); g_old.fogStart = i_GetFogStart(); g_old.fogEnd = i_GetFogEnd(); }
    if (g_ambOk) { g_old.ambMode = i_GetAmbMode(); i_GetAmb(&g_old.amb); }
    if (fog) {
        Color c{l.fogColor[0], l.fogColor[1], l.fogColor[2], 1.f};
        i_SetFog(l.fog);
        i_SetFogColor(&c);
        i_SetFogMode(1);                      // Linear
        i_SetFogStart(l.fogStart);
        i_SetFogEnd(l.fogEnd);
    }
    if (amb && !g_cfg.fullBright) {           // full bright sets its own ambient light
        Color c{l.ambient[0], l.ambient[1], l.ambient[2], 1.f};
        i_SetAmbMode(3);                      // Flat
        i_SetAmb(&c);
    }
}

void FreeAll(std::vector<uint32_t>& v) { for (auto h : v) il2::GcFree(h); v.clear(); }

// The level is gone (or is about to be): only the bookkeeping has to be dropped.
void Forget() {
    FreeAll(g_made); FreeAll(g_hidden);
    for (auto& m : g_moved) il2::GcFree(m.go);
    g_moved.clear();
    il2::GcFree(g_levelPlayer); g_levelPlayer = 0;
    g_built = g_teleported = g_env = false;
    g_step = 0; g_wait = 0.f; g_missing = 0;
}

// Puts the level back as it was.
void Undo(void (*teleport)(V3)) {
    if (g_teleported) teleport(g_home);
    for (auto h : g_made) { Il2CppObject* go = il2::GcGet(h); if (il2::Alive(go)) i_Destroy(go, 0.f); }
    for (auto h : g_hidden) { Il2CppObject* go = il2::GcGet(h); if (il2::Alive(go)) i_SetActive(go, true); }
    for (auto& m : g_moved) {
        Il2CppObject* tr = TransformOfGo(il2::GcGet(m.go));
        if (!tr) continue;
        U::SetPos(tr, m.pos);
        i_SetRot(tr, &m.rot);
        i_SetScale(tr, &m.scale);
    }
    if (g_env) {
        if (g_fogOk) { i_SetFog(g_old.fog); i_SetFogColor(&g_old.fogColor); i_SetFogMode(g_old.fogMode); i_SetFogStart(g_old.fogStart); i_SetFogEnd(g_old.fogEnd); }
        if (g_ambOk && !g_cfg.fullBright) { i_SetAmbMode(g_old.ambMode); i_SetAmb(&g_old.amb); }
    }
    LOG("map: removed (%zu objects, %zu hidden, %zu moved)", g_made.size(), g_hidden.size(), g_moved.size());
    Forget();
}

std::shared_ptr<MapLayout> g_next;        // set by the main queue, taken by the next tick
bool g_hasNext = false;

} // namespace

std::string MapWorldStatus() { std::lock_guard<std::mutex> lk(g_mtx); return g_status; }

void ActionMapSelect(const std::string& id) {
    unsigned req = ++g_request;
    if (id.empty()) { PostMain([req] { if (req == g_request) { g_next = nullptr; g_hasNext = true; } }); return; }
    Status("Проверяю файлы карты…");
    std::thread([id, req] {                   // checksums are read from disk: not on the game's thread
        auto l = std::make_shared<MapLayout>();
        std::string err;
        bool ok = MapLoadLayout(id, *l, &err);
        if (req != g_request) return;         // another map was chosen meanwhile
        if (!ok) {
            LOG("map %s rejected: %s", id.c_str(), err.c_str());
            Status("Не загружена: " + err);
            Toast("Карта не загружена. " + err, TK_Error, TC_Maps);
            l = nullptr;
        } else Status("Появится после начала игры");
        PostMain([l, req] { if (req == g_request) { g_next = l; g_hasNext = true; } });
    }).detach();
}

void MapWorldInit() {
    R(i_CreatePrimitive, "UnityEngine.GameObject::CreatePrimitive");
    R(i_Find, "UnityEngine.GameObject::Find");
    R(i_SetActive, "UnityEngine.GameObject::SetActive");
    R(i_AddComp, "UnityEngine.GameObject::Internal_AddComponentWithType");
    R(i_CreateGo, "UnityEngine.GameObject::Internal_CreateGameObject");
    R(i_Clone, "UnityEngine.Object::Internal_CloneSingle");
    R(i_Destroy, "UnityEngine.Object::Destroy");
    R(i_SetName, "UnityEngine.Object::SetName");
    R(i_SetRot, "UnityEngine.Transform::set_rotation_Injected");
    R(i_GetRot, "UnityEngine.Transform::get_rotation_Injected");
    R(i_SetScale, "UnityEngine.Transform::set_localScale_Injected");
    R(i_GetScale, "UnityEngine.Transform::get_localScale_Injected");
    R(i_GetMaterial, "UnityEngine.Renderer::GetMaterial");
    R(i_GetSharedMaterial, "UnityEngine.Renderer::GetSharedMaterial");
    R(i_SetMaterial, "UnityEngine.Renderer::SetMaterial");
    R(i_SetColor, "UnityEngine.Material::SetColorImpl_Injected");
    R(i_GetShader, "UnityEngine.Material::get_shader");
    R(i_PropId, "UnityEngine.Shader::PropertyToID");
    R(i_SetCarving, "UnityEngine.AI.NavMeshObstacle::set_carving");
    R(i_LightType, "UnityEngine.Light::set_type");
    R(i_LightRange, "UnityEngine.Light::set_range");
    R(i_LightIntensity, "UnityEngine.Light::set_intensity");
    R(i_LightColor, "UnityEngine.Light::set_color_Injected");
    R(i_GetFog, "UnityEngine.RenderSettings::get_fog");
    R(i_SetFog, "UnityEngine.RenderSettings::set_fog");
    R(i_GetFogColor, "UnityEngine.RenderSettings::get_fogColor_Injected");
    R(i_SetFogColor, "UnityEngine.RenderSettings::set_fogColor_Injected");
    R(i_GetFogMode, "UnityEngine.RenderSettings::get_fogMode");
    R(i_SetFogMode, "UnityEngine.RenderSettings::set_fogMode");
    R(i_GetFogStart, "UnityEngine.RenderSettings::get_fogStartDistance");
    R(i_SetFogStart, "UnityEngine.RenderSettings::set_fogStartDistance");
    R(i_GetFogEnd, "UnityEngine.RenderSettings::get_fogEndDistance");
    R(i_SetFogEnd, "UnityEngine.RenderSettings::set_fogEndDistance");
    R(i_GetAmb, "UnityEngine.RenderSettings::get_ambientSkyColor_Injected");
    R(i_SetAmb, "UnityEngine.RenderSettings::set_ambientSkyColor_Injected");
    R(i_GetAmbMode, "UnityEngine.RenderSettings::get_ambientMode");
    R(i_SetAmbMode, "UnityEngine.RenderSettings::set_ambientMode");
    k_Obstacle = il2::Class("UnityEngine.AIModule.dll", "UnityEngine.AI", "NavMeshObstacle");
    k_Light = il2::Class("UnityEngine.CoreModule.dll", "UnityEngine", "Light");
    k_MeshRenderer = il2::Class("UnityEngine.CoreModule.dll", "UnityEngine", "MeshRenderer");
    bool tr = il2::Fn(U::C.GameObject, "get_transform", 0) != nullptr;
    g_core = i_CreatePrimitive && i_Find && i_SetActive && i_AddComp && i_CreateGo && i_Clone && i_Destroy && i_SetRot && i_GetRot && i_SetScale && i_GetScale && tr;
    g_fogOk = i_GetFog && i_SetFog && i_GetFogColor && i_SetFogColor && i_GetFogMode && i_SetFogMode && i_GetFogStart && i_SetFogStart && i_GetFogEnd && i_SetFogEnd;
    g_ambOk = i_GetAmb && i_SetAmb && i_GetAmbMode && i_SetAmbMode;
    LOG("maps: core=%d (transform=%d) fog=%d ambient=%d obstacle=%d light=%d paint=%d", g_core, tr, g_fogOk, g_ambOk, k_Obstacle && i_SetCarving, k_Light && i_LightType, i_GetMaterial && i_SetColor);
}

void MapWorldTick(bool inGame, Il2CppObject* player, bool active, int day, void (*teleport)(V3)) {
    bool alive = inGame && il2::Alive(player);
    // another player object = the level was loaded again and everything built before is gone
    if (g_levelPlayer && (!inGame || (alive && il2::GcGet(g_levelPlayer) != player))) {
        Forget();
        if (g_layout) Status("Появится после начала игры");
    }
    if (g_hasNext) {
        g_hasNext = false;
        if (g_levelPlayer) Undo(teleport);
        g_layout = g_next;
        g_next = nullptr;
        if (g_layout && !g_core) { Status("Эта сборка игры не даёт строить карты"); g_layout = nullptr; }
    }
    if (!g_layout || !alive || !active) return;
    const MapLayout& l = *g_layout;
    if (!g_levelPlayer) {
        // the first second belongs to the game's own start-up
        g_wait += std::min(U::DeltaTime(), 0.1f);
        if (g_wait < 1.f) return;
        g_levelPlayer = il2::GcNew(player);
        g_home = U::Pos(U::TransformOf(player));
        g_origin = (l.fromPlayer ? g_home : V3{0, 0, 0}) + V3{l.offset[0], l.offset[1], l.offset[2]};
        g_day = day;
        LOG("map %s: building at (%.1f %.1f %.1f)", l.id.c_str(), g_origin.x, g_origin.y, g_origin.z);
    }
    if (!g_built) {
        // clones first (their sources may be hidden or moved by the same map); a limited number per frame
        const size_t a = l.clones.size(), b = a + l.objects.size(), c = b + l.lights.size(), d = c + l.moves.size(), e = d + l.hide.size();
        for (int n = 0; n < 60 && g_step < e; ++n, ++g_step) {
            if (g_step < a) MakeClone(l.clones[g_step]);
            else if (g_step < b) MakeObject(l.objects[g_step - a]);
            else if (g_step < c) MakeLight(l.lights[g_step - b]);
            else if (g_step < d) MoveObject(l.moves[g_step - c]);
            else HideObject(l.hide[g_step - d]);
        }
        if (g_step < e) return;
        g_built = true;
        SetEnvironment(l);
        LOG("map %s: built, %zu objects, %d problems", l.id.c_str(), g_made.size(), g_missing);
        Status(g_missing ? "Построена, не найдено объектов: " + std::to_string(g_missing) : "Построена в текущем уровне");
        if (l.hasSpawn) { teleport(At(l.spawn)); g_teleported = true; }
        Toast("Карта «" + l.name + "» построена", g_missing ? TK_Warning : TK_Success, TC_Maps);
        return;
    }
    if (day != g_day && day > 0) {            // a new day starts in the bed: back to the map
        g_day = day;
        if (l.hasSpawn) { teleport(At(l.spawn)); g_teleported = true; }
    }
}
