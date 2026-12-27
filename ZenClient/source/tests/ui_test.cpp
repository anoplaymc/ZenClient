// ZenClient - interface tests without the game: the real ui.cpp drawn by a software D3D11 device.
//   ui_test.exe shots <dir>   pictures of every tab and menu look       ui_test.exe click    presses real widgets, checks results
//   ui_test.exe fuzz <seed>   random clicks, keys and sizes              ui_test.exe perf     time and allocations per frame
//   ui_test.exe same <dir>    raw frames that must match another build   ui_test.exe diff <dir a> <dir b>
// The working folder is used as ZenClient's folder (fonts\, configs\ ...); use a copy, never the real one.
// UI_SRC = path of ui.cpp; ZEN_BASE = the source is ZenClient 1.0.
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <d3d11.h>
#include <wincodec.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#undef GetOpenFileNameW
#undef GetSaveFileNameW
#undef ShellExecuteW
#define GetOpenFileNameW(p) (g_dialogs++, FALSE)     // nothing of the test may leave the process
#define GetSaveFileNameW(p) (g_dialogs++, FALSE)
#define ShellExecuteW(...) (g_shells++, (HINSTANCE)0)
static std::atomic<int> g_dialogs{0}, g_shells{0};
static std::atomic<size_t> g_allocs{0};
void* operator new(size_t n) { ++g_allocs; if (void* p = malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }

#include UI_SRC

static ID3D11Device* g_dev;
static ID3D11DeviceContext* g_ctx;

// ---- stubs of the game side
#ifndef ZEN_BASE
int NpcTypeCount() { return 15; }
const char* NpcTypeName(int i) { static const char* n[] = {"Гренни", "Дед", "Слендрина", "Паучиха", "Паук", "Крыса", "Робот", "Ворона", "Лепрекон", "Снеговик", "Призрак Гренни", "Кролик", "Гоблин", "Санни", "Скелет"}; return n[i]; }
#endif
static int g_presses = 0;
void ActionGiveCoins(double, bool) {}
#ifndef ZEN_BASE
static std::string g_pressed;
static int g_gameAct = -1, g_gameActs = 0;
void ActionGame(int act) { g_gameAct = act; ++g_gameActs; }
static int g_pvpStarts = 0, g_pvpLeaves = 0;
void ActionPvp(bool start) { ++(start ? g_pvpStarts : g_pvpLeaves); }
static int g_given = -1;
void ActionGiveItem(int i) { g_given = i; }
static int g_wAct = -1, g_wActs = 0; static float g_wX = 0, g_wZ = 0; static std::string g_wName; static size_t g_rules = 0;
void ActionWorld(int act, float x, float, float z, const std::string& name) { g_wAct = act; g_wX = x; g_wZ = z; g_wName = name; ++g_wActs; }
void ActionRules(const std::vector<world::Rule>& r) { g_rules = r.size(); }
static int g_gAct = -1, g_gI = -2, g_gActs = 0; static std::string g_gName; static guide::Route g_gRoute; static bool g_gKeep = false; static guide::Kit g_gKit;
void ActionGuide(int act, int i, const std::string& name) { g_gAct = act; g_gI = i; g_gName = name; ++g_gActs; }
void ActionRoute(const guide::Route& r, bool keep) { g_gRoute = r; g_gKeep = keep; }
void ActionKit(const guide::Kit& k) { g_gKit = k; }
void ActionUiPress(const UiElem& e, int, float) { ++g_presses; g_pressed = e.label; }
#else
void ActionUiPress(const UiElem&, int, float) { ++g_presses; }
#endif

// ---- harness
struct Image { int w = 0, h = 0; std::vector<uint32_t> px; };
static float g_w = 1920, g_h = 1080;
#ifndef ZEN_BASE
static bool g_testBlur = false, g_scene = false;     // blur at work; a picture with details behind the interface
static DXGI_FORMAT g_testFmt = DXGI_FORMAT_R8G8B8A8_UNORM;
static int g_testMs = 1;
static bool g_stateKept = true;
#endif
static void Frame(int n = 1, Image* out = nullptr) {
    for (int i = 0; i < n; ++i) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(g_w, g_h);
        io.DeltaTime = 1 / 60.f;
        UiPreFrame();
        ImGui_ImplDX11_NewFrame();
        ImGui::NewFrame();
#ifndef ZEN_BASE
        if (g_testBlur && UiWantsBlur()) BlurPrepare(g_dev, g_ctx, (int)g_w, (int)g_h, g_testFmt); else BlurOff();
#endif
        UiFrame(1 / 60.f);
        ImGui::Render();
    }
    if (!out) return;
    int w = (int)g_w, h = (int)g_h;
    D3D11_TEXTURE2D_DESC td{};
    td.Width = w; td.Height = h; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D *rt, *rd; ID3D11RenderTargetView* v;
    g_dev->CreateTexture2D(&td, nullptr, &rt);
    g_dev->CreateRenderTargetView(rt, nullptr, &v);
    const float clear[4] = {0.17f, 0.20f, 0.23f, 1};
    g_ctx->ClearRenderTargetView(v, clear);
#ifndef ZEN_BASE
    if (g_scene) {
        std::vector<uint32_t> px((size_t)w * h);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            float cx = (float)x / w, cy = (float)y / h;
            bool in = (x / 24 + y / 24) & 1;
            int R = (int)(40 + 190 * cx * (in ? 1 : 0.35f)), G = (int)(50 + 150 * (1 - cy) * (in ? 0.5f : 1)), B = (int)(60 + 170 * cy * (in ? 1 : 0.6f));
            px[(size_t)y * w + x] = IM_COL32(R, G, B, 255);
        }
        g_ctx->UpdateSubresource(rt, 0, nullptr, px.data(), w * 4, 0);
    }
    if (g_testFmt != td.Format || g_testMs > 1) {        // the game may draw into other kinds of targets
        D3D11_TEXTURE2D_DESC o = td; o.Format = g_testFmt; o.SampleDesc.Count = g_testMs;
        ID3D11Texture2D *ot = nullptr; ID3D11RenderTargetView* ov = nullptr;
        if (SUCCEEDED(g_dev->CreateTexture2D(&o, nullptr, &ot)) && SUCCEEDED(g_dev->CreateRenderTargetView(ot, nullptr, &ov))) {
            g_ctx->ClearRenderTargetView(ov, clear);
            g_ctx->OMSetRenderTargets(1, &ov, nullptr);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            ID3D11RenderTargetView* now = nullptr; g_ctx->OMGetRenderTargets(1, &now, nullptr);
            g_stateKept = g_stateKept && now == ov; if (now) now->Release();
        } else g_stateKept = false;
        if (ov) ov->Release();
        if (ot) ot->Release();
        g_ctx->OMSetRenderTargets(0, nullptr, nullptr); v->Release(); rt->Release(); return;
    }
#endif
    g_ctx->OMSetRenderTargets(1, &v, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
#ifndef ZEN_BASE
    { ID3D11RenderTargetView* now = nullptr; g_ctx->OMGetRenderTargets(1, &now, nullptr); g_stateKept = g_stateKept && now == v; if (now) now->Release(); }
#endif
    td.BindFlags = 0; td.Usage = D3D11_USAGE_STAGING; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    g_dev->CreateTexture2D(&td, nullptr, &rd);
    g_ctx->CopyResource(rd, rt);
    D3D11_MAPPED_SUBRESOURCE m;
    g_ctx->Map(rd, 0, D3D11_MAP_READ, 0, &m);
    out->w = w; out->h = h; out->px.resize((size_t)w * h);
    for (int y = 0; y < h; ++y) memcpy(&out->px[(size_t)y * w], (char*)m.pData + y * m.RowPitch, w * 4);
    g_ctx->Unmap(rd, 0);
    rd->Release(); v->Release(); rt->Release();
}
static void SavePng(const Image& im, const std::string& path) {
    IWICImagingFactory* f = nullptr; IWICStream* st = nullptr; IWICBitmapEncoder* en = nullptr; IWICBitmapFrameEncode* fr = nullptr;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f));
    f->CreateStream(&st);
    st->InitializeFromFilename(std::wstring(path.begin(), path.end()).c_str(), GENERIC_WRITE);
    f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &en);
    en->Initialize(st, WICBitmapEncoderNoCache);
    en->CreateNewFrame(&fr, nullptr);
    fr->Initialize(nullptr); fr->SetSize(im.w, im.h);
    WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
    fr->SetPixelFormat(&pf);
    std::vector<uint8_t> b((size_t)im.w * im.h * 3);
    for (size_t i = 0; i < im.px.size(); ++i) { b[i * 3] = im.px[i] >> 16; b[i * 3 + 1] = im.px[i] >> 8; b[i * 3 + 2] = im.px[i]; }
    fr->WritePixels(im.h, im.w * 3, (UINT)b.size(), b.data());
    fr->Commit(); en->Commit();
    fr->Release(); en->Release(); st->Release(); f->Release();
}
static Image Grid(const std::vector<Image>& v, int cols, int div = 1) {   // tiles, optionally averaged down
    int cw = 0, ch = 0;
    for (auto& i : v) { cw = std::max(cw, i.w / div); ch = std::max(ch, i.h / div); }
    int rows = ((int)v.size() + cols - 1) / cols;
    Image o; o.w = cols * (cw + 6); o.h = rows * (ch + 6); o.px.assign((size_t)o.w * o.h, 0xFF602060);
    for (size_t k = 0; k < v.size(); ++k)
        for (int y = 0; y < v[k].h / div; ++y) for (int x = 0; x < v[k].w / div; ++x) {
            unsigned r = 0, g = 0, b = 0;
            for (int j = 0; j < div; ++j) for (int i = 0; i < div; ++i) { uint32_t p = v[k].px[(size_t)(y * div + j) * v[k].w + x * div + i]; r += p & 255; g += p >> 8 & 255; b += p >> 16 & 255; }
            int d = div * div;
            o.px[(size_t)((k / cols) * (ch + 6) + y) * o.w + (k % cols) * (cw + 6) + x] = 0xFF000000 | b / d << 16 | g / d << 8 | r / d;
        }
    return o;
}
static Image Crop(const Image& s, int x, int y, int w, int h) {
    Image o; o.w = std::min(w, s.w - x); o.h = std::min(h, s.h - y); o.px.resize((size_t)o.w * o.h);
    for (int j = 0; j < o.h; ++j) memcpy(&o.px[(size_t)j * o.w], &s.px[(size_t)(y + j) * s.w + x], o.w * 4);
    return o;
}

static void FakeMenu(bool settings = false) {
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    g_snap.inMainMenu = true; g_snap.inGame = false; g_snap.coins = 1234; g_snap.ui.clear();
#ifndef ZEN_BASE
    g_snap.inPause = false; g_snap.uiTexts.clear();
#endif
    auto add = [&](UiKind k, const char* label, const char* group, float y, bool on = false, float val = 0) {
        UiElem e; e.kind = k; e.handle = (uint32_t)(g_snap.ui.size() + 1); e.id = (settings ? 5000 : 1000) + g_snap.ui.size(); e.label = label; e.group = group; e.sx = 300; e.sy = y; e.on = on; e.value = val;
        if (k == UiKind::Dropdown) e.count = 4;
        g_snap.ui.push_back(e);
    };
    if (!settings) {
        add(UiKind::Button, "Играть", "Меню", 900); g_snap.ui.back().primary = true;
        add(UiKind::Button, "Настройки", "Меню", 800); add(UiKind::Button, "Магазин", "Меню", 700); add(UiKind::Button, "Достижения", "Меню", 600);
        add(UiKind::Button, "Выход", "Меню", 500);
    } else {
        add(UiKind::Dropdown, "Сложность", "Игра", 900, false, 1); add(UiKind::Toggle, "Дополнительный день", "Игра", 850, true); add(UiKind::Toggle, "Кошмар", "Игра", 800);
        add(UiKind::Slider, "Громкость", "Звук", 700, false, 0.6f); add(UiKind::Slider, "Чувствительность", "Звук", 650, false, 0.3f);
        add(UiKind::Button, "Назад", "Звук", 500); add(UiKind::Button, "Начать игру", "Звук", 450); g_snap.ui.back().primary = true;
    }
}
static void FakeGame() {
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    
#ifndef ZEN_BASE
    g_snap.inPause = false; g_snap.uiTexts.clear();
#endif
    g_snap.inMainMenu = false; g_snap.inGame = true; g_snap.ui.clear(); g_snap.coins = 1234; g_snap.day = 2; g_snap.dayMax = 5; g_snap.screenW = 1920; g_snap.screenH = 1080;
    g_snap.esp.clear();
    auto box = [&](float x, float y, float w, float h, bool npc, const char* n, float d, int type) {
        EspEntry e{}; e.npc = npc; e.label = n; e.dist = d;
        for (int i = 0; i < 8; ++i) { float k = i & 4 ? 0.12f : 0.f; e.pts[i][0] = x + (i & 1 ? w : 0) + w * k; e.pts[i][1] = y + (i & 2 ? h : 0) - h * k; }
#ifndef ZEN_BASE
        e.type = type;
#endif
        (void)type; g_snap.esp.push_back(e);
    };
    box(300, 300, 150, 360, true, "Гренни", 6, 0); box(700, 380, 110, 260, true, "Дед", 17, 1);
    box(1000, 700, 70, 50, false, "Car Key", 5, 0); box(1150, 640, 60, 60, false, "Hammer", 9, 1); box(1300, 720, 60, 40, false, "Electric Baton", 12, 2); box(1450, 660, 50, 50, false, "Spark Plug", 14, 3); box(1600, 720, 50, 40, false, "Book", 18, 4);
#ifndef ZEN_BASE
    g_snap.radar = {{3, 5, true, 0, 6}, {-40, 9, true, 1, 41}, {-4, 4, false, 0, 5}, {6, -8, false, 1, 9}, {9, 7, false, 3, 12}};
    g_snap.nearName = "Гренни"; g_snap.nearDist = 6; g_snap.itemCount = 5; g_snap.pos[0] = 1.5f; g_snap.pos[1] = 2; g_snap.pos[2] = -7.25f;
#endif
}
#ifndef ZEN_BASE
// 0 the pause menu, 1 "Rebind Keys", 2 restart?, 3 the pause menu with the run information, 4 waiting for a key
static void FakePause(int screen) {
    FakeGame();
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    g_snap.inPause = true;
    auto add = [&](UiKind k, const char* label, float val = 0) -> UiElem& {
        UiElem e; e.kind = k; e.handle = (uint32_t)(g_snap.ui.size() + 1); e.id = 20000 + (screen == 3 ? 0 : screen == 4 ? 1 : screen) * 100 + g_snap.ui.size(); e.label = label; e.group = "Пауза"; e.value = val; e.on = val > 0;
        g_snap.ui.push_back(e); return g_snap.ui.back();
    };
    if (screen == 0 || screen == 3) {
        add(UiKind::Button, "Продолжить").primary = true; add(UiKind::Button, "Начать забег заново"); add(UiKind::Slider, "Громкость", 0.7f); add(UiKind::Slider, "Чувствительность мыши", 0.4f);
        add(UiKind::Toggle, "Музыка", 1); add(UiKind::Button, "Клавиши игры"); add(UiKind::Button, "Выйти в главное меню");
        if (screen == 3) g_snap.uiTexts = {"Сложность\tImpossible", "Гренни\tвкл", "Дед\tвкл", "Дополнения\tвыкл", "Доп. ловушки\tвкл", "Расстановка\t3"};
    } else if (screen == 1 || screen == 4) {
        UiElem& k = add(UiKind::Button, "Основное действие"); k.note = screen == 4 ? "…" : "Mouse0"; k.enabled = screen == 1;
        add(UiKind::Button, "Следующее действие").enabled = screen == 1; UiElem& b = add(UiKind::Button, "Назад"); b.back = true; b.enabled = screen == 1;
        g_snap.uiTexts = {screen == 4 ? "Нажмите новую клавишу, затем Enter, чтобы сохранить." : "Клавиши самой игры. Нажмите на действие, чтобы назначить другую клавишу."};
    } else {
        add(UiKind::Button, "Да, начать заново").primary = true; add(UiKind::Button, "Нет, вернуться").back = true;
        g_snap.uiTexts = {"Начать забег заново? Текущий прогресс пропадёт."};
    }
}
#endif
#ifndef ZEN_BASE
static void FakePvp(bool on, float hp = 100, float foe = 150, int mode = 0) {
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    PvpSnap s; s.on = s.fight = on; s.mode = mode; s.hp = hp; s.foe[1] = {true, foe, 150, 0}; s.foe[0] = {kGameModes[mode].granny, foe * 0.6f, 150, 0};
    s.mine = 2; s.his = 1; s.wave = 4; s.lives = 2; s.clock = 84; g_snap.pvp = s;
}
#endif
static void Fresh() { g_cfg = Config(); g_cuiRules.clear(); g_cuiPages.clear(); g_toasts.clear(); }

// Frames without the ZenClient window: these must look the same as in the previous version.
static std::vector<std::pair<std::string, Image>> CommonScenes() {
    std::vector<std::pair<std::string, Image>> v;
    auto shot = [&](const std::string& n) { Image i; Frame(1, &i); v.push_back({n, std::move(i)}); };
    for (int p = 0; p < 6; ++p) for (int s = 0; s < 2; ++s) {
        Fresh(); CuiPreset(p); g_cfg.customUi = true;
        FakeMenu(s); Frame(240);
        char n[32]; snprintf(n, sizeof n, "cui_%d%s", p, s ? "_settings" : ""); shot(n);
    }
    Fresh(); FakeGame(); g_cfg.hitboxes = true; Frame(200);
    for (int b = 0; b < 3; ++b) { g_cfg.espBox = b; g_cfg.espTracers = b == 1; g_cfg.espFill = b * 0.2f; Frame(5); shot("esp_" + std::to_string(b)); }
    Fresh(); g_cfg.wmCoins = g_cfg.wmStatus = true;
    for (int p = 0; p < 6; ++p) { g_cfg.wmPos = p; g_cfg.wmStyle = p % 3; Frame(90); shot("wm_" + std::to_string(p)); }
    Fresh();
    for (int p = 0; p < 4; ++p) { g_cfg.toastPos = p; g_toasts.clear(); Toast("Информация: обычное сообщение", 0); Toast("Настройки сохранены", 1); Toast("Длинное предупреждение, которое должно перенестись на несколько строк", 2); Frame(60); shot("toast_" + std::to_string(p)); }
    g_toasts.clear(); Fresh();
    return v;
}

#ifndef ZEN_BASE
static int g_checks = 0, g_failed = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

static ImGuiWindow* Win(const char* part) {
    for (ImGuiWindow* w : ImGui::GetCurrentContext()->Windows) if (w->WasActive && strstr(w->Name, part)) return w;
    return nullptr;
}
static ImGuiID In(ImGuiID s, const char* n) { return ImHashStr(n, 0, s); }
static ImGuiID In(ImGuiID s, int n) { return ImHashData(&n, sizeof n, s); }
static void Press(ImGuiID id) { ImGui::ActivateItemByID(id); Frame(2); }
static const char* g_contentPart = "##content";
static ImGuiID Content() { ImGuiWindow* w = Win(g_contentPart); return w ? w->ID : 0; }
static void Btn(const char* id) { Press(In(In(Content(), id), "##b")); }
static void Btn(const std::string& scope, const char* id) { Press(In(In(In(Content(), scope.c_str()), id), "##b")); }
static void Row(const char* id) { Press(In(In(Content(), id), "##row")); }
static void Seg(const char* id, int i) { Press(In(In(In(Content(), id), i), "##o")); }
static void Bar(const char* id) { ImGuiWindow* w = Win("##zenmenu"); Press(In(In(w->ID, id), "##b")); }
static void Type(ImGuiID id, const char* t) {
    ImGui::ActivateItemByID(id);
    ImGui::GetCurrentContext()->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
    Frame(2);
    ImGui::GetIO().AddInputCharactersUTF8(t);
    Frame(3);
}
static void Tab(int t) { g_cfg.tab = t; Frame(20); }
static void ClickTab(int t) {
    if (g_cfg.menuStyle == 2 && g_cfg.menuRows == 0 && GroupOf(g_cfg.tab) != GroupOf(t)) { char g[16]; snprintf(g, sizeof g, "##grp%d", GroupOf(t)); Press(In(Win("##zenmenu")->ID, g)); Frame(30); CHECK(GroupOf(g_cfg.tab) == GroupOf(t)); }
    char id[16]; snprintf(id, sizeof id, "##tab%d", t);
    if (g_cfg.tab != t) Press(In(Win("##zenmenu")->ID, id));
    CHECK(g_cfg.tab == t);
}
static std::string Now() { return ConfigToJson(""); }
static bool Shown(const char* part) { for (auto& t : g_toastLog) if (t.text.find(part) != std::string::npos) return true; return false; }

// a house of two storeys, or nothing at all
static void FakeWorld(bool on) {
    std::lock_guard<std::mutex> lk(world::g_world.m);
    auto& w = world::g_world;
    w.live = w.control = w.runOn = on; w.rewinding = false; w.hold = 0; w.active = on ? 1 : 0; ++w.cellsRev;
    w.cells.clear(); w.marks.clear(); w.foes.clear(); w.items.clear(); w.danger.clear(); w.curve.clear(); w.runs.clear(); w.cur = world::Run();
    if (!on) return;
    auto room = [&](float x0, float z0, float x1, float z1, float y, bool mine) { for (float x = x0; x < x1; x += 0.5f) for (float z = z0; z < z1; z += 0.5f) w.cells.push_back({{x + 0.2f, y, z + 0.2f}, 1 + rand() % 60, mine}); };
    room(-2, -9, 2, 9, 0, true); room(-10, -8, -2, -3, 0, true); room(-10, 1, -3, 7, 0, true); room(3, -6, 11, -1, 0, true); room(3, 2, 9, 8, 0, false); room(-6, -6, 6, 5, 3.2f, true);
    w.me = {0, 0, -4}; w.yaw = 0.6f; w.marks = {{"Подвал", {-7, 0, -5}}, {"Выход", {8, 0, -3}}};
    w.foes = {{{5, 0, 5}, "Гренни", 0}, {{-6, 0, 3}, "Дед", 1}}; w.items = {{{-8, 0.8f, 5}, "Молоток", IT_Tool}, {{9, 0.7f, -4}, "Ключ от машины", IT_Key}, {{1, 0.9f, 7}, "Мясо", IT_Other}};
    for (int i = 0; i < 120; ++i) { w.danger.push_back(12 + 11 * std::sin(i * 0.11f)); w.curve.push_back(14 + 12 * std::sin(i * 0.07f)); } w.history = 60;
    w.cur.time = 754; w.cur.dist = 1240; w.cur.nearest = 2.4f; w.cur.meets = 5; w.cur.day = 2; w.cur.rewinds = 3; w.cur.jumps = 4;
    for (int k = 0; k < 6; ++k) { world::Run r; r.start = 1798300000 - k * 90000; r.time = 300.f + k * 411; r.dist = 500.f + k * 300; r.nearest = 1.5f; r.meets = k + 1; r.caught = k % 3; for (int i = 0; i < world::kGraph; ++i) r.graph[i] = i % 9 == 0 ? -1 : (int)(120 + 110 * std::sin(i * 0.3f + k)); w.runs.push_back(r); }
}

static void FakeGuide(bool on) {
    std::lock_guard<std::mutex> lk(guide::g_guide.m);
    auto& s = guide::g_guide;
    s.live = on; s.cur = on ? 1 : 0; s.held = -1; s.speed = on ? 3.4f : 0; s.top = on ? 5.1f : 0; s.target = {}; s.things.clear();
    for (int i = 0; i < 3; ++i) { s.moment[i] = on && i == 0; s.momentItem[i] = i == 0 ? guide::ItemOfKey("Hammer") : -1; }
    if (!on) return;
    s.things = {{guide::ItemOfKey("Hammer"), "Hammer", IT_Tool, {-8, 0.8f, 5}, 4.2f}, {guide::ItemOfKey("CarKey"), "Car Key", IT_Key, {9, 3.9f, -4}, 9.1f}, {guide::ItemOfKey("Code"), "Padlock Code", IT_Key, {2, 0.7f, 1}, 12.f}, {-1, "Strange Thing", IT_Other, {1, -3.f, 7}, 15.6f}};
    s.target.has = s.target.front = true; s.target.name = "Молоток"; s.target.dist = 12.4f; s.target.dy = 3; s.target.sx = 0.62f; s.target.sy = 0.4f; s.target.rx = 1; s.target.rz = 2;
}
static void GuideClicks() {
    g_routes.clear(); g_routesLoaded = true; g_routeEdit = true;
    Fresh(); FakeGame(); FakeWorld(true); FakeGuide(true); g_cfg.menuH = 950; UiSetMenuOpen(true); g_cfg.routeName.clear();
    // ---- search
    Tab(kTabFind);
    auto thing = [](int k, const char* b) { ImGuiID id = In(Content(), 5000 + k); return !strcmp(b, "##lead") ? In(id, b) : In(In(id, b), "##b"); };
    Press(thing(0, "##lead")); CHECK(g_gAct == GA_Find && g_gI == guide::ItemOfKey("Hammer"));
    Press(thing(3, "##lead")); CHECK(g_gAct == GA_Find && g_gI == -1 && g_gName == "Strange Thing");
    int n = g_gActs; Press(thing(1, "go")); CHECK(g_gActs == n && g_wAct == WA_Goto && g_wX == 9 && g_wZ == -4);
    Press(thing(1, "add")); CHECK(g_gActs == n && g_routes.size() == 1 && g_routes[0].steps.size() == 1 && g_routes[0].steps[0].item == "CarKey" && g_cfg.routeName == g_routes[0].name); Frame(2); CHECK(g_gRoute.steps.size() == 1);
    Btn("fdc1"); CHECK(g_findCat == 0); Btn("fdc0"); strcpy(g_findText, "молот"); Frame(5); Press(thing(0, "##lead")); CHECK(g_gI == guide::ItemOfKey("Hammer")); g_findText[0] = 0;
    { std::lock_guard<std::mutex> lk(guide::g_guide.m); guide::g_guide.target.manual = true; } Frame(3); Btn("fdoff"); CHECK(g_gAct == GA_FindOff); Press(thing(0, "##lead")); CHECK(g_gAct == GA_FindOff); { std::lock_guard<std::mutex> lk(guide::g_guide.m); guide::g_guide.target.manual = false; }
    // ---- route: templates, steps, order, text, clipboard
    Tab(kTabRoute); g_routeSub = 0; Frame(5);
    Btn("rtt0"); CHECK(g_routes.size() == 2 && g_cfg.routeName == "Главная дверь" && g_gRoute.steps.size() == 5 && !g_gKeep);
    auto step = [](int k) { return In(In(Content(), 6000 + k), "##step"); };
    auto sbtn = [](int k, const char* b) { return In(In(In(Content(), 6000 + k), b), "##b"); };
    Press(step(0)); CHECK(g_routeSel == 0); std::string first = g_routes[1].steps[0].item;
    Press(sbtn(0, "sb2")); CHECK(g_routes[1].steps[1].item == first && g_routeSel == 1); Press(sbtn(1, "sb1")); CHECK(g_routes[1].steps[0].item == first && g_gKeep);
    Press(sbtn(0, "sb0")); CHECK(g_gAct == GA_Jump && g_gI == 0); Press(sbtn(0, "sb3")); CHECK(g_routes[1].steps.size() == 4 && g_routeSel == -1);
    Btn("rtgo0"); CHECK(g_gAct == GA_Prev); Btn("rtgo1"); CHECK(g_gAct == GA_Next); Btn("rtgo2"); CHECK(g_gAct == GA_Jump && g_gI == 0);
    Btn("rtb1"); std::string clip = ImGui::GetClipboardText(); CHECK(clip.rfind("route Главная дверь\nitem ", 0) == 0);
    Btn("rtb2"); CHECK(g_routes.size() == 3 && g_cfg.routeName == "Главная дверь 2" && g_routes[2].steps.size() == 4);
    ImGui::SetClipboardText("{\"not\":\"a route\"}"); Btn("rtb2"); CHECK(g_routes.size() == 3);
    Btn("rtb3"); CHECK(g_routes.size() == 3); Btn("rtb3"); CHECK(g_routes.size() == 2 && g_cfg.routeName == "Главная дверь");
    Btn("rtt3"); CHECK(g_routes.size() == 3 && g_routes[2].steps.size() == 3);                  // the unknown thing is left out
    Btn("rtsort"); CHECK(g_routes[2].steps.size() == 3);
    Seg("rtadd", 2); Btn("rtnote"); CHECK(g_routes[2].steps.size() == 3); strcpy(g_routeText, "Открыть сейф"); Btn("rtnote"); CHECK(g_routes[2].steps.size() == 4 && g_routes[2].steps[3].text == "Открыть сейф" && !g_routeText[0]);
    Seg("rtadd", 1); Btn("rthere"); CHECK(g_routes[2].steps.size() == 5 && g_routes[2].steps[4].kind == guide::SK_Place && g_routes[2].steps[4].p.z == -4);
    Press(In(In(In(Content(), 6500), "mk"), "##b")); CHECK(g_routes[2].steps.size() == 6 && g_routes[2].steps[5].text == "Подвал");
    Seg("rtadd", 0); Press(In(In(In(Content(), "rtitems"), "it9"), "##b")); CHECK(g_routes[2].steps.size() == 7 && g_routes[2].steps[6].item == kGameItems[9].key);
    { std::string text; CHECK(ReadFileU8(RoutesPath(), text)); auto back = guide::RoutesParse(text); CHECK(back.size() == 3 && back[2].steps.size() == 7 && back[2].steps[3].text == "Открыть сейф"); }
    Btn("rtb0"); CHECK(g_routes.size() == 4 && g_routes[3].steps.empty() && g_cfg.routeName == "Маршрут");
    Row("rton"); CHECK(!g_cfg.routeOn); Row("rton");
    g_routeSub = 1; Frame(5); Row("gdon"); CHECK(!g_cfg.guideOn); Row("gdon"); for (int i = 0; i < 3; ++i) { Seg("gdst", i); CHECK(g_cfg.guideStyle == i); } Row("gdnm"); Row("gdds"); Row("gdln"); CHECK(!g_cfg.guideName && !g_cfg.guideDist && g_cfg.guideLine);
    Btn("bk21"); CHECK(g_bindCapture == BA_Guide && UiCapturingKey()); UiKeyDown('H'); CHECK(g_cfg.binds[BA_Guide] == 'H');
    g_routeSub = 2; Frame(5); Row("rpon"); CHECK(!g_cfg.routePanel); Row("rpon"); for (int i = 0; i < 4; ++i) { Seg("rpps", i); CHECK(g_cfg.routePos == i); }
    g_routeSub = 3; Frame(5); Row("rtea"); CHECK(!g_cfg.routeEarly); Row("rtau"); CHECK(!g_cfg.routeAuto); Btn("bk19"); UiKeyDown('N'); CHECK(g_cfg.binds[BA_StepNext] == 'N');
    // ---- training
    Tab(kTabTrain);
    auto mom = [](int k, const char* b) { ImGuiID id = In(Content(), 7000 + k); return !strcmp(b, "##slot") ? In(id, b) : In(In(id, b), "##b"); };
    Press(mom(1, "##slot")); CHECK(g_cfg.momentSlot == 1); Press(mom(2, "save")); CHECK(g_gAct == GA_MomentSave && g_gI == 2 && g_cfg.momentSlot == 1); Press(mom(0, "load")); CHECK(g_gAct == GA_MomentLoad && g_gI == 0);
    for (int i = 0; i < 3; ++i) { Seg("caac", i); CHECK(g_cfg.caughtAct == i); }
    auto pick = [](const char* id, const char* b) { Press(In(In(In(Content(), id), b), "##b")); };
    pick("slot0", "pick"); CHECK(g_pickOpen == "slot0"); Press(In(In(In(Content(), "slot0"), "it10"), "##b")); CHECK(g_cfg.slotItem[0] == kGameItems[10].key && g_pickOpen.empty());
    Btn("bk25"); UiKeyDown('J'); CHECK(g_cfg.binds[BA_Slot1] == 'J');
    Row("kton"); CHECK(g_cfg.kitOn); pick("ktit", "pick"); Press(In(In(In(Content(), "ktit"), "it0"), "##b")); CHECK(g_cfg.kitItem == "H_DSH"); Press(In(In(In(Content(), "ktmk"), "next"), "##b")); CHECK(g_cfg.kitMark == "Подвал"); Frame(2); CHECK(g_gKit.on && g_gKit.item == 0 && g_gKit.mark == "Подвал" && !g_gKit.day);
    pick("ktit", "none"); Frame(2); CHECK(g_gKit.item == -1);
    // ---- the keys outside of the menu
    g_cfg.binds[BA_MomentSave] = 'K'; g_cfg.binds[BA_MomentLoad] = 'L'; g_cfg.binds[BA_Slot2] = 'M'; UiSetMenuOpen(false); Frame(40); g_given = -1;
    UiKeyDown('J'); CHECK(g_given == 10); g_given = -1; UiKeyDown('M'); CHECK(g_given == -1); UiKeyDown('N'); CHECK(g_gAct == GA_Next); UiKeyDown('K'); CHECK(g_gAct == GA_MomentSave && g_gI == 1); UiKeyDown('L'); CHECK(g_gAct == GA_MomentLoad && g_gI == 1);
    bool was = g_cfg.guideOn; UiKeyDown('H'); CHECK(g_cfg.guideOn != was);
    // ---- overlay
    UiSetMenuOpen(true); Tab(kTabOver); g_overSub = 0; Frame(5);
    for (int i = 0; i < 6; ++i) { char id[8]; snprintf(id, sizeof id, "crl%d", i); g_cfg.crossOn = false; Btn(id); CHECK(g_cfg.crossOn && g_cfg.crossStyle == kCrossLooks[i].style && g_cfg.crossSize == kCrossLooks[i].size); }
    for (int i = 0; i < 6; ++i) { Seg("crst", i); CHECK(g_cfg.crossStyle == i); }
    Seg("ovsub", 1); CHECK(g_overSub == 1); Row("kson"); CHECK(g_cfg.keysOn); for (int i = 0; i < 3; ++i) { Seg("kslk", i); CHECK(g_cfg.keysLook == i); }
    Seg("ovsub", 2); Row("spon"); CHECK(g_cfg.speedOn); Btn("sprs"); CHECK(g_gAct == GA_TopSpeed);
    // ---- nothing over the clean screen, something otherwise
    UiSetMenuOpen(false); Fresh(); FakeGame(); g_cfg.watermark = false; g_snap.esp.clear(); g_cfg.hitboxes = false; g_cfg.crossOn = g_cfg.keysOn = g_cfg.speedOn = true; g_cfg.routeName = "Главная дверь"; g_cfg.toastOn = false; g_toasts.clear(); Frame(90);
    CHECK(ImGui::GetBackgroundDrawList()->VtxBuffer.Size > 0 && ImGui::GetForegroundDrawList()->VtxBuffer.Size > 0);
    g_cfg.cleanScreen = true; Frame(120); CHECK(ImGui::GetBackgroundDrawList()->VtxBuffer.Size == 0 && ImGui::GetForegroundDrawList()->VtxBuffer.Size == 0);
    FakeGuide(false); FakeWorld(false); g_routes.clear(); g_routeSub = g_overSub = 0;
}

static void Clicks() {
    CHECK(g_cfg.tab == kTabHome);                                                             // every launch opens the first tab
    Fresh(); FakeMenu(); UiSetMenuOpen(true); Frame(30);
    for (int t = 0; t < kTabCount; ++t) ClickTab(t);
    // ---- themes: preview, revert, apply, undo
    Tab(4);
    std::string before = Now();
    for (int i = 0; i < ThemeBuiltinCount(); ++i) {
        Press(In(In(Content(), 1000 + i), "##theme"));
        CHECK(ThemePreviewActive()); CHECK(g_cfg.theme == ThemeBuiltinName(i));
        Bar("pvno");
        CHECK(!ThemePreviewActive()); CHECK(Now() == before);
    }
    Press(In(In(Content(), 1002), "##theme")); Press(In(In(Content(), 1003), "##theme"));
    CHECK(g_cfg.theme == ThemeBuiltinName(3));
    Bar("pvyes");
    CHECK(!ThemePreviewActive() && g_cfg.theme == ThemeBuiltinName(3) && Now() != before);
    Btn("thundo");
    CHECK(Now() == before);
    Press(In(In(Content(), 1001), "##theme"));   // closing the menu drops the preview
    UiSetMenuOpen(false); Frame(40);
    CHECK(!ThemePreviewActive() && Now() == before);
    UiSetMenuOpen(true); Frame(30);
    // ---- undo after a menu preset restores the layout as well
    Tab(3); g_cfg.cuiLayout = 1; g_cfg.cuiTitle1 = "Моё"; before = Now();
    Btn("pre4"); CHECK(g_cfg.cuiLayout == 2 && Now() != before);
    CHECK(ThemeUndo()); CHECK(Now() == before);
    // ---- own themes
    Tab(4); g_cfg.accent[0] = 0.9f; g_cfg.accent[1] = 0.2f;
    Type(In(Content(), "##newtheme"), "Моя тема"); Btn("svtheme");
    CHECK(ThemeList() == std::vector<std::string>{"Моя тема"});
    g_cfg.accent[0] = 0.1f; Frame(3);
    Btn("utМоя тема", "see"); CHECK(ThemePreviewActive() && g_cfg.accent[0] > 0.89f); Bar("pvno"); CHECK(g_cfg.accent[0] < 0.11f);
    Btn("utМоя тема", "del"); CHECK(ThemeList().size() == 1); Btn("utМоя тема", "del"); CHECK(ThemeList().empty());
    int d0 = g_dialogs; Btn("thexp"); Sleep(60); Frame(3); CHECK(g_dialogs == d0 + 1 && !DialogBusy());
    // ---- configs
    Tab(6);
    Type(In(Content(), "##newcfg"), "Первый"); Btn("create");
    CHECK(ProfileExists("Первый") && g_cfg.profile == "Первый");
    g_cfg.god = true; g_cfg.wmScale = 1.4f; Frame(100);
    Press(In(In(Content(), "Первый"), "##card")); Frame(80);
    CHECK(g_cfgSel == "Первый"); CHECK(g_diff.size() == 2); CHECK(g_diffErr.empty());
    Type(In(In(Content(), "Первый"), "##desc"), "для проверки"); Btn("Первый", "descb");
    CHECK(!g_profiles.empty() && g_profiles[0].description == "для проверки");
    Btn("Первый", "copy"); CHECK(g_profiles.size() == 2);
    Btn("save"); CHECK(ProfileBackups("Первый").size() >= 1);
    g_cfg.god = false; Btn("Первый", "load"); CHECK(g_cfg.god);
    Btn("unload"); CHECK(!g_cfg.god && g_beforeLoad.empty());
    std::string copy; for (auto& p : g_profiles) if (p.name != "Первый") copy = p.name;
    Press(In(In(Content(), copy.c_str()), "##card")); Btn(copy, "del"); CHECK(ProfileExists(copy)); Btn(copy, "del"); CHECK(!ProfileExists(copy));
    WriteFileUtf8(ProfilesFolder() + "Битый.json", "{\"zenclient\": 1, \"settings\": {");
    RefreshProfiles(); Frame(5);
    CHECK(std::any_of(g_profiles.begin(), g_profiles.end(), [](const ProfileInfo& p) { return p.name == "Битый" && !p.error.empty(); }));
    before = Now(); Btn("Битый", "load"); CHECK(Now() == before); CHECK(g_toastLog.back().kind == TK_Error);
    ImGui::SetClipboardText("не json"); Btn("paste"); CHECK(Now() == before && g_toastLog.back().kind == TK_Error);
    Btn("copyj"); std::string clip = ImGui::GetClipboardText(); ConfigData cd; std::string err; CHECK(ConfigParse(clip, cd, &err));
    // ---- notifications
    Tab(7); g_toasts.clear();
    size_t log = g_toastLog.size();
    Btn("te3"); CHECK(g_toastLog.size() == log + 1 && g_toasts.size() == 1 && g_toasts[0].kind == TK_Error);
    Row("tm0"); CHECK(g_cfg.toastMute == 1); Btn("te0"); CHECK(g_toasts.size() == 1 && g_toastLog.size() == log + 2); Row("tm0"); CHECK(g_cfg.toastMute == 0);
    for (int i = 0; i < 12; ++i) Btn("te1");
    CHECK((int)g_toasts.size() == g_cfg.toastMax);
    for (int i = 0; i < 150; ++i) Toast("много");
    CHECK(g_toastLog.size() == 100);
    Btn("thclr"); CHECK(g_toastLog.empty());
    // ---- clean screen hides everything but the menu
    Tab(5); g_cfg.hudOn = g_cfg.radarOn = g_cfg.hitboxes = true; FakeGame(); UiSetMenuOpen(false); Frame(120);
    CHECK(ImGui::GetForegroundDrawList()->VtxBuffer.Size > 100);
    g_cfg.cleanScreen = true; Frame(300);
    CHECK(ImGui::GetForegroundDrawList()->VtxBuffer.Size == 0 && ImGui::GetBackgroundDrawList()->VtxBuffer.Size == 0);
    // ---- reset
    UiSetMenuOpen(true); Tab(6); Btn("reset"); CHECK(g_cfg.cleanScreen); Btn("reset"); CHECK(!g_cfg.cleanScreen && !g_cfg.radarOn);
    // ---- closing the game right after a change
    g_cfg.wmScale = 1.33f; ConfigMarkDirty(); ConfigFlush(); g_cfg.wmScale = 1.f; ConfigLoad(); CHECK(std::fabs(g_cfg.wmScale - 1.33f) < 0.001f);
    // ---- key binds
    Fresh(); FakeGame(); UiSetMenuOpen(true); Tab(kTabKeys); g_toastLog.clear();
    CHECK(!UiCapturingKey() && !UiKeyUsed(VK_F6));
    Btn("bk0"); CHECK(UiCapturingKey());
    UiKeyDown(VK_RSHIFT); CHECK(UiCapturingKey() && g_cfg.binds[BA_Restart] == 0);          // the menu key is refused
    UiKeyDown(VK_F6); Frame(2); CHECK(!UiCapturingKey() && g_cfg.binds[BA_Restart] == VK_F6 && UiKeyUsed(VK_F6));
    Btn("bk0"); UiCancelKey(); Frame(1); CHECK(!UiCapturingKey() && g_cfg.binds[BA_Restart] == VK_F6);
    Btn("bk0"); Btn("bk0"); CHECK(!UiCapturingKey());
    Btn("bk3"); UiKeyDown(VK_F6); Frame(2); CHECK(g_cfg.binds[BA_God] == VK_F6 && g_cfg.binds[BA_Restart] == 0 && Shown("Раньше: Restart Run"));
    Btn("bk0"); UiKeyDown(VK_F7); Frame(2); Btn("bk6"); UiKeyDown(VK_XBUTTON1); Frame(2); Btn("bk7"); UiKeyDown('N'); Frame(2); Btn("bk1"); UiKeyDown(VK_F8); Frame(2);
    Btn("bk2"); g_cfg.tab = 0; Frame(2); CHECK(!UiCapturingKey()); Tab(kTabKeys); CHECK(!UiCapturingKey());
    UiKeyDown(VK_F6); CHECK(!g_cfg.god);                                                     // nothing while the menu is open
    ConfigFlush(); { int k = g_cfg.binds[BA_Fly]; g_cfg.binds[BA_Fly] = 0; ConfigLoad(); CHECK(k == VK_XBUTTON1 && g_cfg.binds[BA_Fly] == k && g_cfg.binds[BA_Noclip] == 'N'); }
    before = Now(); CHECK(before.find("bind_") == std::string::npos);                        // not a part of configs
    { std::string e2; CHECK(ConfigFromJson(before, nullptr, &e2)); CHECK(g_cfg.binds[BA_God] == VK_F6); ConfigResetAll(); CHECK(g_cfg.binds[BA_God] == VK_F6); }
    UiSetMenuOpen(false); Frame(30);
    UiKeyDown(VK_F6); CHECK(g_cfg.god && Shown("God Mode: включено")); UiKeyDown(VK_F6); CHECK(!g_cfg.god);
    UiKeyDown(VK_XBUTTON1); CHECK(g_cfg.fly); UiKeyDown('N'); CHECK(g_cfg.noclip && !g_cfg.fly); UiKeyDown(VK_XBUTTON1); CHECK(g_cfg.fly && !g_cfg.noclip);
    g_gameActs = 0; UiKeyDown(VK_F7); CHECK(g_gameActs == 1 && g_gameAct == BA_Restart); UiKeyDown(VK_F8); CHECK(g_gameActs == 2 && g_gameAct == BA_Pause);
    g_cfg.bindConfirm = true; UiKeyDown(VK_F7); CHECK(g_gameActs == 2); UiKeyDown(VK_F7); CHECK(g_gameActs == 3); UiKeyDown(VK_F7); CHECK(g_gameActs == 3); Frame(200); UiKeyDown(VK_F7); CHECK(g_gameActs == 3); UiKeyDown(VK_F8); CHECK(g_gameActs == 4);
    g_gameKeyWait = true; UiKeyDown(VK_F8); CHECK(g_gameActs == 4); g_gameKeyWait = false;     // the game is choosing its own key
    g_disclaimerOpen = true; UiKeyDown(VK_F8); CHECK(g_gameActs == 4); g_disclaimerOpen = false;
    UiSetMenuOpen(true); Tab(kTabKeys); Btn("bx6"); CHECK(g_cfg.binds[BA_Fly] == 0); Btn("bclr"); CHECK(g_cfg.binds[BA_God] != 0); Btn("bclr"); CHECK(std::all_of(std::begin(g_cfg.binds), std::end(g_cfg.binds), [](int k) { return k == 0; }));
    UiSetMenuOpen(false); Frame(30);
    // ---- pause menu
    auto press = [](uintptr_t id, const char* part, const char* widget) { ImGuiWindow* w = Win(part); g_pressed.clear(); if (w) { void* ptr = reinterpret_cast<void*>(id); Press(In(ImHashData(&ptr, sizeof ptr, w->ID), widget)); } return g_pressed; };
    auto esc = [] { g_pressed.clear(); g_escBackRequest = true; Frame(3); return g_pressed; };
    Fresh(); g_cfg.customUi = true; FakeGame(); Frame(60); CHECK(!UiPauseActive() && !UiWantsInput());
    FakePause(0); Frame(60); CHECK(UiPauseActive() && UiWantsInput() && !UiCustomActive() && g_pauseLook && g_page.size() == 7);
    CHECK(Classify(g_page).more.empty() && Classify(g_page).pinned.size() == 1);
    CHECK(press(20001, "##cuilist", "##btn") == "Начать забег заново");
    CHECK(press(20000, "##customui", "##btn") == "Продолжить");
    CHECK(esc().empty());                                                                    // the game continues by itself
    FakePause(2); Frame(60); CHECK(g_pageHistory.size() == 1 && g_pageTexts.size() == 1 && Classify(g_page).pinned.empty());
    CHECK(esc() == "Нет, вернуться"); Frame(30); CHECK(press(20200, "##cuilist", "##btn") == "Да, начать заново");
    FakePause(0); Frame(60); CHECK(g_pageHistory.empty() && g_pageTexts.empty());
    FakePause(1); Frame(60); CHECK(esc() == "Назад"); Frame(30); CHECK(press(20100, "##cuilist", "##btn") == "Основное действие");
    FakePause(4); Frame(30); CHECK(press(20100, "##cuilist", "##btn").empty() && esc().empty());
    FakePause(3); Frame(60); CHECK(g_pageTexts.size() == 6 && g_pageHistory.empty());
    g_cfg.cuiSubMode = 1; FakePause(2); Frame(90); CHECK(g_subPop.open && g_subPop.texts.size() == 1); CHECK(press(20201, "##plist", "##btn") == "Нет, вернуться");
    FakePause(0); Frame(60);
    { std::string k = ElemKey(g_page[4]); g_cuiRules[k].place = CP_More; Frame(5); g_moreOpen = true; Frame(5); CHECK(g_uiModal); esc(); CHECK(!g_moreOpen && g_uiModal); Frame(20); CHECK(!g_uiModal); }
    UiSetMenuOpen(true); Frame(5); CHECK(!UiPauseActive() && UiWantsInput()); UiSetMenuOpen(false);
    g_escBackRequest = true; FakeGame(); Frame(90); CHECK(!UiPauseActive() && !UiWantsInput() && g_customAnim < 0.01f);
    FakeMenu(true); Frame(60); CHECK(!g_pauseLook && UiCustomActive() && g_pageTexts.empty() && g_pageHistory.empty() && !g_escBackRequest);
    // ---- items
    Fresh(); FakeGame(); UiSetMenuOpen(true); Tab(kTabItems);
    Btn("it0"); CHECK(g_given == 0 && g_menuOpen); Btn("it4"); CHECK(g_given == 4);
    { auto shown = [] { int n = 0; for (int i = 0; i < kGameItemCount; ++i) { std::string f = FoldCase(g_itemFind); n += (g_itemCat < 0 || kGameItems[i].cat == g_itemCat) && (FoldCase(kGameItems[i].name).find(f) != std::string::npos || FoldCase(kGameItems[i].en).find(f) != std::string::npos); } return n; };
      CHECK(shown() == 56);
      Btn("itc1"); CHECK(g_itemCat == IT_Key && shown() == 11); Btn("it9"); CHECK(g_given == 9);
      Btn("itc0"); CHECK(g_itemCat == -1);
      strcpy(g_itemFind, " МОЛОТ "); Frame(3); CHECK(shown() == 1); int hammer = 0; while (strcmp(kGameItems[hammer].key, "Hammer")) ++hammer;
      char id[16]; snprintf(id, sizeof id, "it%d", hammer); Btn(id); CHECK(g_given == hammer);
      strcpy(g_itemFind, "елочный"); CHECK(shown() == 2); strcpy(g_itemFind, "CROSSBOW"); CHECK(shown() == 1); strcpy(g_itemFind, "яяя"); CHECK(shown() == 0); Frame(5); g_itemFind[0] = 0; }
    for (int i = 0; i < kGameItemCount; ++i) for (int k = 0; k < i; ++k) CHECK(strcmp(kGameItems[i].key, kGameItems[k].key) && strcmp(kGameItems[i].name, kGameItems[k].name));
    // ---- PvP tab and its panel
    Fresh(); FakeGame(); UiSetMenuOpen(true); Tab(kTabPvp);
    Btn("pvpgo"); CHECK(g_pvpStarts == 1 && !g_menuOpen);
    UiSetMenuOpen(true); FakePvp(true); Frame(30); Btn("pvpquit"); CHECK(g_pvpLeaves == 1 && !g_menuOpen);
    UiSetMenuOpen(true); Frame(30);
    for (int i = 1; i <= GM_Count; ++i) { Btn("mdnext"); Frame(20); CHECK(g_cfg.pvpMode == i % GM_Count); }                 // leafing goes round
    Btn("mdprev"); CHECK(g_cfg.pvpMode == GM_Count - 1); Press(In(Content(), "##mdot4")); CHECK(g_cfg.pvpMode == GM_Waves);
    { std::string e3, was = Now(); g_cfg.pvpBestWave = 7; CHECK(Now() == was); CHECK(ConfigFromJson(was, nullptr, &e3)); CHECK(g_cfg.pvpBestWave == 7); ConfigResetAll(); CHECK(g_cfg.pvpBestWave == 7 && g_cfg.pvpMode == 0); g_cfg.tab = kTabPvp; Frame(30); }
    Btn("plv", "next"); CHECK(g_cfg.pvpLevel == 2); Row("phu"); CHECK(!g_cfg.pvpHunt); Row("pgr"); CHECK(g_cfg.pvpGrab); Row("phe"); CHECK(!g_cfg.pvpHeal); Row("pfx"); CHECK(!g_cfg.pvpFx);
    { std::lock_guard<std::mutex> lk(g_snap.mtx); g_snap.inGame = g_snap.inMainMenu = false; g_snap.pvp = PvpSnap(); }
    Btn("pvpgo"); CHECK(g_pvpStarts == 1 && g_menuOpen);                                      // the game is still loading
    UiSetMenuOpen(false); Fresh(); g_cfg.watermark = false; FakeGame(); g_snap.esp.clear(); Frame(200);
    int empty = ImGui::GetBackgroundDrawList()->VtxBuffer.Size;
    FakePvp(true); Frame(60); CHECK(ImGui::GetBackgroundDrawList()->VtxBuffer.Size > empty + 100);
    { std::lock_guard<std::mutex> lk(g_snap.mtx); g_snap.inPause = true; } Frame(200); CHECK(ImGui::GetBackgroundDrawList()->VtxBuffer.Size == empty);
    FakeGame(); g_snap.esp.clear(); g_cfg.cleanScreen = true; Frame(200); CHECK(ImGui::GetBackgroundDrawList()->VtxBuffer.Size == 0);
    FakePvp(false); Frame(60);
    // ---- looks of the menu: the same things must work in each of them
    for (int st : {2, 3}) for (int dec = 0; dec < 6; ++dec) {
        Fresh(); FakeMenu(); g_cfg.menuStyle = st; g_cfg.menuDecor = dec; g_cfg.tab = 0; UiSetMenuOpen(true); Frame(60);
        CHECK(Win("##zenmenu") && Win("##content"));
        UiSetMenuOpen(false); Frame(80); CHECK(!Win("##zenmenu") && !UiWantsInput());
        CHECK(!dec || ImGui::GetBackgroundDrawList()->VtxBuffer.Size == 0);                   // decorations leave with the menu
    }
    for (int st = 2; st < 4; ++st) {
        Fresh(); FakeMenu(); g_cfg.menuStyle = st; UiSetMenuOpen(true); Frame(40);
        for (int rows = 0; rows < 2; ++rows) { g_cfg.menuRows = rows; Frame(5); for (int t = 0; t < kTabCount; ++t) ClickTab(t); }
        Tab(1); Row("god"); CHECK(g_cfg.god);
        Tab(4); g_themeSub = 2; Frame(5); Seg("mstyle", 0); CHECK(g_cfg.menuStyle == 2); UiSetMenuOpen(false); Frame(60);
    }
    Fresh(); FakeMenu(); UiSetMenuOpen(true); Tab(4); g_themeSub = 2; Frame(5);               // no list and no window any more: 2 and 3
    CHECK(Config().menuStyle == 2); Seg("mstyle", 1); CHECK(g_cfg.menuStyle == 3); Row("mgc"); CHECK(!g_cfg.menuGroupCaps); Seg("mstyle", 0); CHECK(g_cfg.menuStyle == 2);
    for (int i = 0; i < 3; ++i) { Seg("mtl", i); CHECK(g_cfg.menuTabLook == i); }
    Seg("mrows", 1); CHECK(g_cfg.menuRows == 1); Seg("mrows", 0); CHECK(g_cfg.menuRows == 0);
    // ---- the tabs are big enough and their names are whole, whatever the window is
    for (float wide : {640.f, 800.f, 1300.f}) for (int g = 0; g < kGroupCount; ++g) {
        Fresh(); FakeMenu(); g_cfg.menuW = wide; UiSetMenuOpen(true); for (int i = 0; i < kTabCount; ++i) if (GroupOf(i) == g) { Tab(i); break; }
        int n = 0; for (int i = 0; i < kTabCount; ++i) n += GroupOf(i) == g;
        const float room = Win("##zenmenu")->Size.x - 40 * S; const int cols = std::clamp((int)((room + 6 * S) / (98 * S)), 1, n); const float cw = (room - 6 * S * (cols - 1)) / cols;
        for (int i = 0; i < kTabCount; ++i) if (GroupOf(i) == g) { CHECK(TextSize(F_Small, kTabs[i].name).x <= cw - 8 * S); CHECK(cw >= 90 * S); }
    }
    Fresh(); FakeMenu(); UiSetMenuOpen(true); Tab(1); ClickTab(9); ClickTab(12); Press(In(Win("##zenmenu")->ID, "##grp1")); CHECK(g_cfg.tab == 9);     // a group remembers its tab
    // ---- the first tab
    Fresh(); FakeGame(); UiSetMenuOpen(true); g_cfg.menuH = 950; CHECK(TabList()[0] == kTabHome); Tab(kTabHome);
    auto home = [&](const char* id) { Press(In(In(Content(), id), "##home")); };
    for (auto& h : kHome) { home(h.id); CHECK(g_cfg.*h.flag); home(h.id); CHECK(!(g_cfg.*h.flag)); }
    home("fly"); home("nc"); CHECK(g_cfg.noclip && !g_cfg.fly); home("fly"); CHECK(!g_cfg.noclip && g_cfg.fly); home("god"); CHECK(g_cfg.god);
    Btn("homeoff"); CHECK(!g_cfg.god && !g_cfg.fly);
    for (int i = 0; i < kTabCount; ++i) if (i != kTabHome) { Tab(kTabHome); Press(In(In(Content(), 100 + i), "##go")); CHECK(g_cfg.tab == i); }
    g_cfg.menuHide = 1 << 9; Tab(kTabHome); Press(In(In(Content(), 100 + 9), "##go")); CHECK(g_cfg.tab == kTabHome); g_cfg.menuHide = 0;
    g_cfg.menuOrder = "9,2,1"; CHECK(TabList()[0] == kTabHome && TabList()[1] == 9 && TabList()[2] == 2 && TabList()[3] == 1); g_cfg.menuOrder.clear();
    GuideClicks();
    Fresh(); FakeGame(); UiSetMenuOpen(true); g_cfg.menuH = 950; Tab(kTabHome);
    // ---- map: a click on a walked place, on a thing, on nothing
    FakeWorld(true); Tab(kTabMap); Frame(120);
    auto click = [&](float x, float y) { ImGuiIO& io = ImGui::GetIO(); io.AddMousePosEvent(x, y); Frame(2); io.AddMouseButtonEvent(0, true); Frame(2); io.AddMouseButtonEvent(0, false); Frame(2); };
    {
        ImGuiWindow* c = Win("##content"); float x = c->Pos.x + c->WorkRect.GetWidth() * 0.5f, y = c->Pos.y - c->Scroll.y + 38 * S + 165 * S;
        int n = g_wActs; click(x, y); CHECK(g_wActs == n + 1 && g_wAct == WA_Goto && std::fabs(g_wX) < 12 && std::fabs(g_wZ) < 12);
        n = g_wActs; click(c->Pos.x + 6 * S, y - 150 * S); CHECK(g_wActs == n);                                    // an empty corner
        ImGuiIO& io = ImGui::GetIO(); io.AddMousePosEvent(x, y); Frame(2); io.AddMouseButtonEvent(0, true); Frame(1); io.AddMousePosEvent(x + 80, y + 10); Frame(2); io.AddMouseButtonEvent(0, false); Frame(2); CHECK(g_wActs == n && g_mapPan.x != 0);   // a drag moves the map
        Btn("mzi"); CHECK(g_mapZoom > 0); Btn("mza"); CHECK(g_mapZoom == 0 && g_mapPan.x == 0); Btn("mf1"); CHECK(g_mapFloor == 1); Btn("mfa"); CHECK(g_mapFloor == -1);
        io.AddMousePosEvent(-100, -100); Frame(2);
    }
    Type(In(Content(), "##markname"), "Кухня"); ImGui::ClearActiveID(); Frame(2); CHECK(!strcmp(g_markName, "Кухня")); Btn("mkadd");      // a mouse press on the button leaves the field first CHECK(g_wAct == WA_Mark && g_wName == "Кухня" && !g_markName[0]);
    auto nth = [&](int i, const char* id) { Press(In(In(In(Content(), i), id), "##b")); };
    nth(1, "mkgo"); CHECK(g_wAct == WA_GoMark && g_wX == 1); nth(0, "mkdel"); CHECK(g_wAct == WA_DelMark && g_wX == 0);
    Row("wlog"); CHECK(!g_cfg.worldLog); Row("wlog"); Btn("mapclr"); CHECK(g_wAct != WA_ClearMap); Btn("mapclr"); CHECK(g_wAct == WA_ClearMap);
    // ---- time
    Tab(kTabTime); Btn("rw10"); CHECK(g_wAct == WA_Rewind && g_wX == 10); Row("rwf"); CHECK(!g_cfg.rewindFoes);
    Btn(("bk" + std::to_string(BA_Rewind)).c_str()); CHECK(UiCapturingKey()); UiKeyDown('Z'); Frame(2); CHECK(g_cfg.binds[BA_Rewind] == 'Z' && !UiCapturingKey());
    g_cfg.binds[BA_Mark] = VK_F7; g_cfg.binds[BA_Return] = VK_F8; UiSetMenuOpen(false); Frame(60);
    { int n = g_wActs, k = g_gameActs; UiKeyDown('Z'); CHECK(g_wActs == n && g_gameActs == k); UiKeyDown(VK_F7); CHECK(g_wAct == WA_Mark); UiKeyDown(VK_F8); CHECK(g_wAct == WA_GoMark && g_wX == -1); }
    UiSetMenuOpen(true); Frame(30);
    // ---- rules
    Tab(kTabAuto);
    for (int i = 0; i < 6; ++i) { Press(In(In(Content(), i), "##ready")); Frame(2); CHECK(g_rules == (size_t)i + 1); }
    for (int i = 0; i < 9; ++i) { Press(In(In(Content(), 0), "##ready")); Frame(2); } CHECK(g_rules == (size_t)world::kMaxRules);
    while (world::RulesParse(g_cfg.autoRules).size() > 1) { size_t n = g_rules; nth(100, "rdel"); Frame(2); CHECK(g_rules == n - 1); if (g_rules == n) break; }
    Btn("radd"); Frame(2); CHECK(g_rules == 2); Press(In(In(In(Content(), 101), "ron"), "##row")); CHECK(!world::RulesParse(g_cfg.autoRules)[1].on);
    Press(In(In(In(In(Content(), 101), "rc"), "next"), "##b")); { auto r = world::RulesParse(g_cfg.autoRules); CHECK(r[1].cond == world::WC_Far && r[1].val == 20); }
    Press(In(In(In(In(Content(), 101), "ra"), "next"), "##b")); CHECK(world::RulesParse(g_cfg.autoRules)[1].act == world::WD_Freeze);
    { std::string js = Now(), err; g_cfg.autoRules.clear(); Frame(2); CHECK(g_rules == 0 && ConfigFromJson(js, nullptr, &err)); Frame(2); CHECK(g_rules == 2); }
    // ---- statistics, sense
    Tab(kTabStats); Btn("runclr"); CHECK(g_wAct != WA_ClearRuns); Btn("runclr"); CHECK(g_wAct == WA_ClearRuns);
    Tab(0); Row("sns"); CHECK(g_cfg.senseOn);
    // ---- watermark: every ready look, line, text and row
    {
        FakeWorld(true); Fresh(); FakeGame(); g_cfg.menuH = 950; Tab(5); g_cfg.menuHide = 1 << kTabWm; Btn("wmgo"); CHECK(g_cfg.tab == kTabWm && g_cfg.menuHide == 0); Tab(kTabWm);
        auto look = [&](int i) { Press(In(In(Content(), i), "##look")); Frame(3); };
        g_cfg.wmText = "Моё"; g_cfg.wmPos = 3; g_cfg.wmScale = 1.2f;
        for (int i = (int)std::size(kWmLooks) - 1; i >= 0; --i) { look(i); Config want; WmLook(i, want); Config a, b; WmCopyLook(a, want); WmCopyLook(b, g_cfg); CHECK(a.wmStyle == b.wmStyle && a.wmFx == b.wmFx && a.wmEdge == b.wmEdge && a.wmHeight == b.wmHeight && !memcmp(a.wmBgCol, b.wmBgCol, 12)); }
        CHECK(g_cfg.wmText == "Моё" && g_cfg.wmPos == 3 && g_cfg.wmScale == 1.2f); Btn("wmback"); CHECK(g_cfg.wmEdge == 0 && g_cfg.wmStyle == 2); Btn("wmback"); CHECK(g_cfg.wmStyle == 0);
        auto sub = [&](int i) { Seg("wmsub", i); Frame(30); CHECK(g_wmSub == i); };
        auto el = [&](int i, const char* n) { ImGuiID s = In(Content(), 4000 + i); Press(!strncmp(n, "##", 2) ? In(s, n) : In(In(s, n), "##b")); Frame(1); };
        sub(1); for (int i = 0; i < WE_Count; ++i) { bool was = g_cfg.*kWmEls[i].on; el(i, "##on"); CHECK(g_cfg.*kWmEls[i].on == !was); if (was) el(i, "##on"); }
        Frame(5); { WmData d = WmRead(); CHECK(WmParts(d).size() == (size_t)WE_Count && d.enemy == "Дед" && std::fabs(d.dist - 9.2f) < 0.1f && d.run == 754 && WmValue(WE_Run, d) == "12:34"); }
        el(WE_Fps, "dn"); CHECK(WmOrder()[2] == WE_Fps && WmOrder()[1] == WE_Frame); el(WE_Name, "up"); CHECK(WmOrder()[0] == WE_Name); el(WE_Version, "up"); CHECK(WmOrder().back() == WE_Mods); Btn("wmord"); CHECK(g_cfg.wmOrder.empty() && WmOrder()[1] == WE_Fps);
        g_cfg.wmOrder = "7,99,-3,x,7,2"; CHECK(WmOrder().size() == (size_t)WE_Count && WmOrder()[0] == 7 && WmOrder()[1] == 2 && WmOrder()[2] == 0); g_cfg.wmOrder.clear();
        { WmData d; d.coins = 5; d.day = 3; d.mods = 2; CHECK(WmExpand("{coins}/{day}/{mods} {нет} {", d) == "5/3/2 {нет} {" && WmExpand("{dist}{enemy}{run}", d) == "——0:00" && WmExpand("", d).empty() && WmUpper("Привет, ёж! zen") == "ПРИВЕТ, ЁЖ! ZEN"); }
        Seg("wtf", 1); CHECK(g_cfg.wmTimeFmt == 1 && WmClock().size() == 8); Seg("wgk", 1); CHECK(g_cfg.wmGraphKind == 1);
        auto rows = [&](std::initializer_list<std::pair<const char*, bool Config::*>> v) { for (auto& [id, f] : v) { bool was = g_cfg.*f; Row(id); CHECK(g_cfg.*f == !was); } };
        sub(2); for (int i : {1, 2, 3, 4, 0}) { Seg("wsty", i); Frame(5); CHECK(g_cfg.wmStyle == i); }
        rows({{"wcl", &Config::wmColumn}, {"wcl", &Config::wmColumn}, {"wro", &Config::wmRadOn}, {"wup", &Config::wmUpper}, {"wou", &Config::wmOutline}, {"wpu", &Config::wmPulse}, {"wdt", &Config::wmDot}}); Seg("wfo", 3); Seg("wse", 2); Seg("wli", 3); CHECK(g_cfg.wmFont == 3 && g_cfg.wmSep == 2 && g_cfg.wmLine == 3);
        sub(3); Seg("wfi", 2); CHECK(g_cfg.wmFill == 2); rows({{"wta", &Config::wmTextAccent}, {"wco", &Config::wmColOn}, {"wbl", &Config::blurHud}, {"wbl", &Config::blurHud}});
        sub(4); Press(In(In(In(Content(), "wfx"), "next"), "##b")); CHECK(g_cfg.wmFx == 1); Frame(3); rows({{"wfa", &Config::wmFxAll}}); Press(In(In(In(Content(), "wed"), "next"), "##b")); CHECK(g_cfg.wmEdge == 1); rows({{"wbo", &Config::wmBorder}});
        Btn("wmreset"); CHECK(g_cfg.wmFx == 1); Btn("wmreset"); CHECK(g_cfg.wmFx == 0 && g_cfg.wmFont == 0 && g_cfg.wmStyle == 0 && g_cfg.wmText == "Моё" && g_cfg.wmTimeFmt == 1);
        // ---- dragged to each of the six places, with the real mouse
        sub(5); g_cfg.wmScale = 1; g_cfg.wmPos = 0; g_cfg.wmNoteOn = g_cfg.wmMods = g_cfg.wmEnemy = g_cfg.wmRun = g_cfg.wmDate = g_cfg.wmVersion = g_cfg.wmStatus = g_cfg.wmCoins = g_cfg.wmFrame = g_cfg.wmGraph = false; Frame(120);
        ImGuiIO& io = ImGui::GetIO();
        auto drag = [&](float tx, float ty) {
            float hx = 20, hy = 10; io.AddMousePosEvent(g_wmRect.x + hx, g_wmRect.y + hy); Frame(2); io.AddMouseButtonEvent(0, true); Frame(2); CHECK(g_wmDrag);
            for (int i = 1; i <= 8; ++i) { io.AddMousePosEvent(g_wmRect.x + hx + (tx - g_wmRect.x) * i / 8, g_wmRect.y + hy + (ty - g_wmRect.y) * i / 8); Frame(1); }
            io.AddMousePosEvent(tx + hx, ty + hy); Frame(2); io.AddMouseButtonEvent(0, false); Frame(3); CHECK(!g_wmDrag);
        };
        auto lies = [&](float x, float y) { return std::fabs(g_wmRect.x - x) < 9 * S && std::fabs(g_wmRect.y - y) < 9 * S; };
        const int at[6] = {1, 0, 2, 3, 4, 5}; ImVec2 menu = g_menuPos;
        for (int i = 0; i < 6; ++i) { float ww = g_wmRect.z - g_wmRect.x, x = 60 + (i % 3) * ((g_w - ww) * 0.5f - 60) , y = i < 3 ? 70.f : g_h - 130.f; drag(x, y); CHECK(g_cfg.wmPos == at[i] && lies(x, y)); }
        CHECK(g_menuPos.x == menu.x && g_menuPos.y == menu.y);                                                     // the window did not move along
        drag(12 * S + 3, 12 * S + 2); CHECK(g_cfg.wmPos == 1 && g_cfg.wmOffX == 0 && g_cfg.wmOffY == 0); drag(300, 200); CHECK(g_cfg.wmOffX != 0); Btn("wmzero"); CHECK(g_cfg.wmOffX == 0 && g_cfg.wmOffY == 0);
        io.AddMousePosEvent(-100, -100); Tab(0); Frame(5); io.AddMousePosEvent(g_wmRect.x + 20, g_wmRect.y + 10); Frame(2); io.AddMouseButtonEvent(0, true); Frame(2); CHECK(!g_wmDrag); io.AddMouseButtonEvent(0, false); io.AddMousePosEvent(-100, -100); Frame(2);      // only on its own tab
        // ---- when it is shown
        auto seen = [&](int show, bool game, bool open) { g_cfg.wmShow = show; if (game) FakeGame(); else FakeMenu(); UiSetMenuOpen(open); Frame(120); return g_wmAnim > 0.9f; };
        CHECK(seen(0, true, true) && seen(1, true, false) && !seen(1, false, false) && !seen(2, true, false) && seen(2, false, false) && !seen(3, true, true) && seen(3, true, false));
        UiSetMenuOpen(true); FakeGame(); Fresh(); g_cfg.menuH = 950; Frame(30); g_wmSub = 0; g_wmHasPrev = false;
    }
    FakeWorld(false); for (int t : {(int)kTabWm, (int)kTabMap, (int)kTabTime, (int)kTabAuto, (int)kTabStats}) { Tab(t); ImGuiWindow* w = Win("##content"); CHECK(w && w->ContentSize.x <= w->InnerRect.GetWidth() + 1); }
    UiSetMenuOpen(false); Frame(60);
    g_contentPart = "##content"; g_themeSub = 0; Frame(60);
    Fresh(); FakeGame(); Frame(60);
    printf("click: %d checks, %d failed\n", g_checks, g_failed);
}

// Sharpness of a picture inside a rectangle: mean difference of neighbours.
static double Detail(const Image& im, int x0, int y0, int x1, int y1) {
    double sum = 0; size_t n = 0;
    for (int y = y0; y < y1; ++y) for (int x = x0; x + 1 < x1; ++x) { uint32_t a = im.px[(size_t)y * im.w + x], b = im.px[(size_t)y * im.w + x + 1]; for (int s = 0; s < 24; s += 8) sum += abs((int)(a >> s & 255) - (int)(b >> s & 255)); ++n; }
    return sum / (double)n;
}
// 3.0: blur and the settings of the look
static void Look30() {
    g_checks = g_failed = 0;
    g_contentPart = "##content";
    // ---- every section of the tab opens in every look of the menu, nothing wider than its column
    for (int st : {2, 3}) for (int sub = 0; sub < 6; ++sub) {
        Fresh(); FakeMenu(); g_cfg.menuStyle = st; g_cfg.tab = kTabTheme; g_themeSub = sub; UiSetMenuOpen(true); Frame(40);
        ImGuiWindow* w = Win("##content"); CHECK(w && w->ContentSize.x <= w->InnerRect.GetWidth() + 1);
        UiSetMenuOpen(false); Frame(40);
    }
    Fresh(); FakeMenu(); UiSetMenuOpen(true); Tab(kTabTheme); Frame(20);
    for (int i = 5; i >= 0; --i) { Seg("thsub", i); CHECK(g_themeSub == i); }
    // ---- elements
    g_themeSub = 3; Frame(5);
    for (int i = 0; i < 4; ++i) { Seg("msw", i); CHECK(g_cfg.menuSwitch == i); }
    for (int i = 0; i < 3; ++i) { Seg("msl", i); CHECK(g_cfg.menuSlider == i); }
    Row("mds"); CHECK(!g_cfg.menuDesc); Row("mic"); CHECK(!g_cfg.menuIcons);
    { float h0 = Win("##content")->ContentSize.y; g_cfg.menuRow = 1.4f; g_cfg.menuGap = 20; Frame(3); CHECK(Win("##content")->ContentSize.y > h0 * 1.2f); }
    // ---- window
    g_themeSub = 2; Frame(5);
    for (int i = 0; i < 3; ++i) { Seg("mol", i); CHECK(g_cfg.menuOutline == i); }
    { Seg("mstyle", 1); Frame(5); float x = Win("##content")->Pos.x; Row("msr"); CHECK(g_cfg.menuSideRight); Frame(5); CHECK(Win("##content")->Pos.x < x - 100); Press(In(Win("##zenmenu")->ID, "##tab1")); CHECK(g_cfg.tab == 1); Tab(kTabTheme); Seg("mstyle", 0); }
    // ---- colours, font
    g_themeSub = 1; Frame(5);
    Seg("mfl", 1); CHECK(g_cfg.menuFill == 1); Seg("mpt", 2); CHECK(g_cfg.menuPattern == 2);
    { float a = g_accent[0]; Row("rbw"); CHECK(g_cfg.accentRainbow); std::string js = Now(); Frame(200); CHECK(std::fabs(g_accent[0] - a) > 0.02f || std::fabs(g_accent[2] - g_cfg.accent[2]) > 0.02f); CHECK(Now() == js); Row("rbw"); Frame(2); CHECK(g_accent[0] == g_cfg.accent[0]); }
    for (int f = 0; f < kMenuFontCount; ++f) { g_cfg.menuFont = f; Frame(2); CHECK(g_appliedFont == f && F_Body && F_Body->FindGlyphNoFallback(0x0416) && F_Body->FindGlyphNoFallback(0x2191)); }
    // ---- reset: the look only; undo brings it back
    g_cfg.god = true; g_cfg.menuKey = VK_F7; g_cfg.cuiLayout = 2; std::string before = Now();
    Btn("resettheme"); { Config d; CHECK(g_cfg.god && g_cfg.menuKey == VK_F7 && g_cfg.cuiLayout == 2 && g_cfg.menuFill == d.menuFill && g_cfg.menuGap == d.menuGap && !g_cfg.menuSideRight && g_cfg.menuOutline == 0 && g_cfg.menuDesc); }
    CHECK(ThemeUndo() && Now() == before);
    // ---- tabs: order and hiding
    Fresh(); FakeMenu(); Tab(kTabTheme); g_themeSub = 5; Frame(5);
    auto tabBtn = [&](int i, const char* n) { Press(In(In(In(Content(), 3000 + i), n), "##b")); };
    auto place = [](int tab) { auto& l = TabList(); return (int)(std::find(l.begin(), l.end(), tab) - l.begin()); };
    CHECK(TabList().size() == (size_t)kTabCount && TabList()[0] == kTabHome && place(1) == 1 && place(2) == 2);
    tabBtn(2, "up"); CHECK(place(2) == 1 && place(1) == 2); tabBtn(2, "up"); CHECK(place(2) == 1);        // a tab stays inside its group
    tabBtn(2, "dn"); CHECK(place(2) == 2);
    tabBtn(kTabFind, "grp"); CHECK(GroupOf(kTabFind) == 3 && place(kTabFind) > place(kTabStats)); for (int i = 0; i < 4; ++i) tabBtn(kTabFind, "grp"); CHECK(GroupOf(kTabFind) == 2 && g_cfg.menuGroups.empty());
    tabBtn(kTabWm, "grp"); CHECK(GroupOf(kTabWm) == 4); ClickTab(kTabWm); Tab(kTabTheme); g_cfg.menuGroupName[4] = "Моё"; Frame(3); CHECK(!strcmp(GroupName(4), "Моё"));
    Press(In(In(Content(), 3000 + 2), "##vis")); CHECK(g_cfg.menuHide == 4 && TabList().size() == (size_t)kTabCount - 1);
    { std::string js = Now(), err; g_cfg.menuHide = 0; g_cfg.menuOrder.clear(); CHECK(ConfigFromJson(js, nullptr, &err) && g_cfg.menuHide == 4 && GroupOf(kTabWm) == 4); }
    for (int i = 0; i < kTabCount; ++i) if (i != kTabTheme && i != 2) Press(In(In(Content(), 3000 + i), "##vis"));
    CHECK(TabList().size() == 1 && TabList()[0] == kTabTheme && g_cfg.tab == kTabTheme);
    for (int st : {2, 3}) { g_cfg.menuStyle = st; Frame(20); CHECK(Win("##zenmenu") && g_cfg.tab == kTabTheme); }
    g_cfg.menuStyle = 2; Frame(20); Btn("tabdef"); CHECK(TabList().size() == (size_t)kTabCount && TabList()[0] == kTabHome && place(1) == 1 && !strcmp(GroupName(4), kGroups[4].name));
    for (const char* o : {"99:1,-5:2,3", "abc", ":::", "1:9,2:-1", "17:4294967296", "17:"}) { g_cfg.menuGroups = o; Frame(2); CHECK(TabList().size() == (size_t)kTabCount); } g_cfg.menuGroups.clear();
    for (const char* o : {"99,-5,3,3,3", "abc", ",,,,", "10,9,8,7,6,5,4,3,2,1,0", "4294967296,2"}) { g_cfg.menuOrder = o; Frame(2); CHECK(TabList().size() == (size_t)kTabCount); }
    g_cfg.menuOrder.clear(); g_cfg.menuHide = 1 << 6; g_cfg.tab = 6; Frame(3); CHECK(g_cfg.tab == TabList()[0]);
    // ---- blur
    g_testBlur = g_scene = true; g_themeSub = 4;
    Fresh(); FakeGame(); g_snap.esp.clear(); g_cfg.watermark = false; UiSetMenuOpen(true); Tab(kTabTheme); Row("blr"); CHECK(!g_cfg.blurOn && !BlurReady()); Row("blr"); CHECK(g_cfg.blurOn && BlurReady());
    for (int k = 0; k < 5; ++k) { char id[8]; snprintf(id, sizeof id, "bl%d", k + 1); bool* f[] = {&g_cfg.blurMenu, &g_cfg.blurCui, &g_cfg.blurToast, &g_cfg.blurHud, &g_cfg.blurBack}; bool was = *f[k]; Row(id); CHECK(*f[k] == !was); Row(id); CHECK(*f[k] == was); }
    Btn("blx2"); CHECK(g_cfg.blurPower > 0.8f && g_cfg.blurTint < 0.3f); CHECK(ThemeUndo());
    {
        // an empty piece of the window: with blur the squares behind it are gone, without it (same density) they are there
        g_cfg.menuDim = 0; g_cfg.menuShadow = 0; g_cfg.blurTint = 0.3f; g_cfg.blurPower = 0.8f; g_cfg.tab = kTabTheme; g_themeSub = 4; g_menuPos = ImVec2(300, 100); Frame(60);
        Image on, off; Frame(1, &on);
        ImGuiWindow* w = Win("##zenmenu"); int x0 = (int)w->Pos.x + 8, x1 = (int)w->Pos.x + 20, y0 = (int)w->Pos.y + 60, y1 = (int)(w->Pos.y + w->Size.y) - 60;
        CHECK(w->Pos.x == 300);
        g_cfg.blurMenu = false; g_cfg.opacity = 0.3f; Frame(3); Frame(1, &off); g_cfg.opacity = 0.95f; g_cfg.blurMenu = true;
        double a = Detail(on, x0, y0, x1, y1), b = Detail(off, x0, y0, x1, y1), out = 0;
        printf("  detail behind the window: blur %.2f, plain %.2f\n", a, b);
        CHECK(b > 0.3 && a < b * 0.35);
        for (int y = 0; y < 90; ++y) for (int x = 0; x < 1900; ++x) out = std::max(out, (double)(on.px[(size_t)y * 1920 + x] != off.px[(size_t)y * 1920 + x]));
        CHECK(out == 0);                                         // nothing changes outside the window
        g_cfg.blurBack = true; Frame(3); Image back; Frame(1, &back); CHECK(Detail(back, 20, 100, 280, 900) < Detail(on, 20, 100, 280, 900) * 0.35); g_cfg.blurBack = false;
        double last = 1e9; for (float p : {0.f, 0.3f, 0.6f, 1.f}) { g_cfg.blurPower = p; g_cfg.blurBack = true; Frame(2); Image i; Frame(1, &i); double d = Detail(i, 20, 100, 280, 900); printf("  power %.1f: detail %.2f\n", p, d); CHECK(d < last); last = d; }
    }
    // ---- other kinds of screens, sizes, going back and forth
    for (DXGI_FORMAT f : {DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_R10G10B10A2_UNORM, DXGI_FORMAT_R16G16B16A16_FLOAT}) for (int ms : {1, 4}) {
        g_testFmt = f; g_testMs = ms; Fresh(); g_cfg.blurHud = g_cfg.blurBack = g_cfg.hudOn = g_cfg.radarOn = true; Frame(2); Image i; Frame(1, &i); CHECK(BlurReady() && g_stateKept);
    }
    g_testFmt = DXGI_FORMAT_R8G8B8A8_UNORM; g_testMs = 1;
    for (ImVec2 s : {ImVec2(640, 480), ImVec2(3440, 1440), ImVec2(1921, 1081), ImVec2(1920, 1080)}) { g_w = s.x; g_h = s.y; UiOnResize(g_w, g_h); Frame(2); Image i; Frame(1, &i); CHECK(BlurReady() && g_stateKept); }
    CHECK(!BlurPrepare(g_dev, g_ctx, 0, 0, g_testFmt) && !BlurPrepare(nullptr, nullptr, 100, 100, g_testFmt));
    CHECK(g_dev->GetDeviceRemovedReason() == S_OK);
    printf("look: %d checks, %d failed\n", g_checks, g_failed);
}
// pictures of the glass, the new themes and the sections of the tab
static void Glass30(const std::string& dir) {
    std::vector<Image> v;
    auto shot = [&](int frames) { Frame(frames); Image i; Frame(1, &i); v.push_back(std::move(i)); };
    g_scene = true;
    auto next = [&] { UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); g_cfg.watermark = g_cfg.hudOn = g_cfg.radarOn = true; g_themeSub = 0; };
    static const int th[] = {-1, 3, 12, 13, 14, 1};
    for (int t : th) { next(); if (t >= 0) ThemeApplyBuiltin(t); g_cfg.tab = 1; UiSetMenuOpen(true); Frame(100); Toast("Настройки сохранены", 1); shot(30); }
    SavePng(Grid(v, 2), dir + "\\glass.png"); v.clear();
    for (int st : {2, 3}) { next(); ThemeApplyBuiltin(st == 2 ? 12 : 13); g_cfg.menuStyle = st; g_cfg.menuSideRight = true; g_cfg.tab = 4; UiSetMenuOpen(true); shot(120); }
    next(); g_cfg.customUi = true; ThemeApplyBuiltin(12); g_cfg.cuiSubMode = 1; FakeMenu(0); shot(200);
    next(); g_cfg.customUi = true; CuiPreset(3); FakeMenu(1); shot(200);
    next(); g_cfg.customUi = true; ThemeApplyBuiltin(3); g_cfg.cuiSubMode = 1; FakePause(0); Frame(60); FakePause(1); shot(200);
    SavePng(Grid(v, 2), dir + "\\glass2.png"); v.clear();
    g_scene = false;
    for (int s = 0; s < 6; ++s) { UiSetMenuOpen(false); Frame(40); Fresh(); FakeMenu(); g_w = 820; g_h = 1150; g_menuPos = ImVec2(-1, -1); g_cfg.watermark = false; g_cfg.menuH = 1150; g_cfg.tab = 4; g_themeSub = s; if (s == 1) { g_cfg.menuFill = g_cfg.menuPattern = 1; } UiSetMenuOpen(true); shot(90); }
    SavePng(Grid(v, 3), dir + "\\theme_tab.png"); v.clear();
    for (int k = 0; k < 6; ++k) {
        UiSetMenuOpen(false); Frame(40); Fresh(); FakeMenu(); g_w = 860; g_h = 640; g_menuPos = ImVec2(-1, -1); g_cfg.watermark = false; g_cfg.menuH = 600; g_cfg.tab = k % 2 ? 1 : 4; g_themeSub = 3; g_cfg.menuFont = k + 1; g_cfg.menuSwitch = k % 4; g_cfg.menuSlider = k % 3;
        g_cfg.menuCardRadius = k * 4.f; g_cfg.menuRow = 0.85f + k * 0.1f; g_cfg.menuGap = k * 3.f; g_cfg.menuOutline = k % 3; UiSetMenuOpen(true); shot(90);
    }
    SavePng(Grid(v, 3), dir + "\\fonts.png"); v.clear();
}

static void Fuzz(unsigned seed) {
    srand(seed);
    auto rnd = [](int n) { return (int)((unsigned)(rand() << 15 ^ rand()) % (unsigned)n); };
    static const ImVec2 sizes[] = {{1920, 1080}, {1280, 720}, {800, 600}, {2560, 1440}, {3440, 1440}, {640, 480}};
    Fresh(); FakeMenu(); UiSetMenuOpen(true);
    ImGuiIO& io = ImGui::GetIO();
    int bad = 0;
    for (int step = 0; step < 2600; ++step) {
        if (step % 200 == 0) { ImVec2 s = sizes[rnd(6)]; g_w = s.x; g_h = s.y; UiOnResize(g_w, g_h); }
        if (step % 60 == 0) { int k = rnd(3); if (k == 0) FakeMenu(rnd(2)); else if (k == 1) FakeGame(); else FakePause(rnd(5)); }
        if (step % 25 == 0) { UiSetMenuOpen(rnd(5) != 0); g_cfg.tab = rnd(kTabCount); g_cfg.cuiSubTab = rnd(9); if (rnd(3) == 0) g_cfg.customUi = true;
            g_themeSub = rnd(6); g_cfg.menuStyle = 2 + rnd(2); if (rnd(2) == 0) g_cfg.tab = kTabHome + rnd(10); g_wmSub = rnd(6); g_routeSub = rnd(4); g_overSub = rnd(3); g_cfg.menuRows = rnd(2); g_cfg.menuTabLook = rnd(3); g_cfg.menuTabH = 30.f + rnd(21); FakeGuide(rnd(2)); g_cfg.crossOn = g_cfg.keysOn = g_cfg.speedOn = rnd(2); g_cfg.guideStyle = rnd(3); if (rnd(3) == 0) { g_cfg.menuGroups.clear(); for (int q = rnd(9); q > 0; --q) MoveToGroup(rnd(kTabCount), rnd(kGroupCount)); } if (rnd(2)) { WmLook(rnd(12), g_cfg); g_cfg.wmPos = rnd(6); g_cfg.wmShow = rnd(4); g_cfg.wmEnter = rnd(2); g_cfg.wmFx = rnd(7); g_cfg.wmFxAll = rnd(2); g_cfg.wmStyle = rnd(5); g_cfg.wmColumn = rnd(2); g_cfg.wmEdge = rnd(4); g_cfg.wmFill = rnd(3); g_cfg.wmIcon = rnd(11); g_cfg.wmSpace = (float)rnd(9); g_cfg.wmOutline = rnd(2); g_cfg.wmUpper = rnd(2); g_cfg.wmFont = rnd(4); for (auto& e : kWmEls) g_cfg.*e.on = rnd(2); g_cfg.wmText = rnd(3) ? "ZenClient" : rnd(2) ? "{fps} \xff\xd0 {" : ""; } FakeWorld(rnd(3) != 0); world::g_world.rewinding = rnd(4) == 0; world::g_world.hold = rnd(4) ? 0 : rnd(32); g_cfg.senseOn = rnd(2); g_cfg.menuDecor = rnd(6); if (rnd(3) == 0) { g_cfg.menuFont = rnd(7); g_cfg.menuHide = rnd(2097152); g_cfg.blurBack = rnd(2); g_cfg.menuSideRight = rnd(2); } g_cfg.pvpMode = rnd(GM_Count); FakePvp(rnd(2), (float)rnd(120), (float)rnd(150), rnd(GM_Count)); g_snap.pvp.over = rnd(4) == 0; g_snap.pvp.hurts = rnd(9); }
        io.AddMousePosEvent((float)rnd((int)g_w), (float)rnd((int)g_h));
        if (rnd(4) == 0) io.AddMouseWheelEvent(0, (float)(rnd(7) - 3));
        Frame(1);
        io.AddMouseButtonEvent(0, true); Frame(1 + rnd(2));
        if (rnd(3) == 0) { io.AddMousePosEvent((float)rnd((int)g_w), (float)rnd((int)g_h)); Frame(1); }
        io.AddMouseButtonEvent(0, false); Frame(1);
        if (rnd(6) == 0) io.AddInputCharactersUTF8(rnd(2) ? "Ж%s{\"" : "../x");
        if (rnd(10) == 0) { io.AddKeyEvent(ImGuiKey_Enter, true); Frame(1); io.AddKeyEvent(ImGuiKey_Enter, false); }
        if (rnd(3) == 0) UiKeyDown(3 + rnd(252));
        if (rnd(8) == 0) g_escBackRequest = true;
        if (rnd(12) == 0) { io.AddKeyEvent(ImGuiKey_Escape, true); Frame(1); io.AddKeyEvent(ImGuiKey_Escape, false); }
        if (step % 130 == 0) { Image im; Frame(1, &im); if (!g_stateKept || g_dev->GetDeviceRemovedReason() != S_OK) { ++bad; printf("step %d: drawing broke\n", step); } }
        if (step % 20 == 0) {              // the settings must always survive saving and loading
            std::string a = Now(), err; ConfigData d;
            if (!ConfigParse(a, d, &err)) { ++bad; printf("step %d: %s\n", step, err.c_str()); }
        }
    }
    printf("fuzz %u: %d bad, %zu animations, %d presses, dialogs %d\n", seed, bad, g_anim.size(), g_presses, (int)g_dialogs);
    g_failed += bad;
}

static void Shots(const std::string& dir) {
    // every tab at full height
    std::vector<Image> tabs;
    auto tall = [&](const std::string& name, int tab, int height) {
        g_w = 820; g_h = (float)height; g_menuPos = ImVec2(-1, -1);
        g_cfg.menuH = (float)height; g_cfg.tab = tab; UiSetMenuOpen(true); Frame(70);
        Image i; Frame(1, &i); (void)name; tabs.push_back(std::move(i));
    };
    auto flush = [&](const std::string& name) { SavePng(Grid(tabs, (int)tabs.size()), dir + "\\" + name + ".png"); tabs.clear(); };
    Fresh(); FakeGame(); g_cfg.watermark = false; g_cfg.hitboxes = g_cfg.espCatOn = true; tall("v", 0, 1800);
    Fresh(); g_cfg.watermark = false; g_cfg.radarOn = g_cfg.hudOn = false; tall("c", 5, 1800); flush("tab_visuals_client");
    Fresh(); g_cfg.watermark = false; ThemeSave("Моя зелёная", nullptr); tall("t", 4, 1900);
    ProfileSave("Стелс", nullptr); g_cfg.accent[0] = 0.9f; g_cfg.god = true; ProfileSave("Весёлый", nullptr); ProfileDescribe("Стелс", "Невидимость и тихие шаги", nullptr);
    g_cfgSel = "Стелс"; tall("cf", 6, 1900); flush("tab_theme_configs");
    Fresh(); g_cfg.watermark = false; g_cfg.toastColOn = true; Toast("Тема применена", TK_Info, TC_Themes); Toast("Не удалось прочитать файл", TK_Error, TC_Configs); g_toasts.clear(); tall("n", 7, 1500); flush("tab_notify");
    for (int s = 0; s < 9; ++s) { Fresh(); g_cfg.watermark = false; g_cfg.cuiSubTab = s; g_cfg.cuiBg = 4; g_cfg.cuiPattern = 1; tall("i", 3, 1250); if (s % 3 == 2) flush("tab_interface_" + std::to_string(s / 3)); }
    Fresh(); g_cfg.watermark = false; g_cfg.binds[BA_Restart] = VK_F6; g_cfg.binds[BA_God] = 'G'; g_cfg.binds[BA_Fly] = 'V'; g_cfg.binds[BA_Noclip] = VK_XBUTTON1; tall("k", kTabKeys, 1400);
    g_bindCapture = BA_ToMenu; g_cfg.menuH = 720; g_h = 760; Frame(30); { Image i; Frame(1, &i); tabs.push_back(std::move(i)); } flush("tab_keys");
    g_w = 1920; g_h = 1080; UiOnResize(g_w, g_h); UiSetMenuOpen(false);
    for (int i = 0; i < 9; ++i) {
        Fresh(); g_cfg.customUi = true; g_cfg.hudOn = g_cfg.radarOn = true;
        if (i >= 5) { ThemeApplyBuiltin(i - 5); CuiPreset(i - 4); }
        if (i == 7 || i == 8) g_cfg.cuiSubMode = i - 6;
        static const int sc[] = {0, 3, 1, 4, 2, 0, 3, 2, 1};
        FakeMenu(); Frame(5); FakeGame(); Frame(90); FakePause(0); Frame(60); FakePause(sc[i]); Frame(200); Image im; Frame(1, &im); tabs.push_back(std::move(im));
    }
    SavePng(Grid(tabs, 3, 2), dir + "\\pause.png"); tabs.clear();
    FakeGame(); Frame(90);
    // the usual window at several resolutions, a theme being previewed
    static const ImVec2 sz[] = {{1280, 720}, {1366, 768}, {800, 600}, {1920, 1080}};
    for (int i = 0; i < 4; ++i) {
        Fresh(); FakeMenu(); g_cfg.customUi = i != 3; g_w = sz[i].x; g_h = sz[i].y; UiOnResize(g_w, g_h); g_cfg.tab = 4; Frame(60);
        ThemePreviewBegin(); ThemeApplyBuiltin(i + 1); UiSetMenuOpen(true); Frame(120);
        Image im; Frame(1, &im); tabs.push_back(std::move(im)); ThemePreviewEnd(false);
    }
    SavePng(Grid(tabs, 2), dir + "\\resolutions.png"); tabs.clear();
    g_w = 1920; g_h = 1080; UiOnResize(g_w, g_h); UiSetMenuOpen(false);
    // custom main menu with every built-in theme, then every button style
    for (int i = 0; i < ThemeBuiltinCount(); ++i) { Fresh(); g_cfg.customUi = true; ThemeApplyBuiltin(i); FakeMenu(i & 1); Frame(260); Image im; Frame(1, &im); tabs.push_back(std::move(im)); }
    SavePng(Grid(tabs, 3, 2), dir + "\\themes.png"); tabs.clear();
    for (int i = 0; i < 9; ++i) {
        Fresh(); g_cfg.customUi = true; g_cfg.cuiBtnStyle = i; g_cfg.cuiPrimaryStyle = i % 4; g_cfg.cuiBg = i % 6; g_cfg.cuiPattern = i % 4; g_cfg.cuiPatternA = 0.2f; g_cfg.cuiVignette = i % 3 * 0.4f; g_cfg.cuiItemShadow = i % 2;
        if (i == 6) g_cfg.cuiColOn[CC_Button2] = true;
        FakeMenu(true); Frame(260); Image im; Frame(1, &im); tabs.push_back(Crop(im, 0, 0, 960, 1080));
    }
    SavePng(Grid(tabs, 5, 2), dir + "\\buttons.png"); tabs.clear();
    // overlay
    for (int i = 0; i < 4; ++i) {
        Fresh(); FakeGame(); g_cfg.hitboxes = g_cfg.espCatOn = g_cfg.radarOn = g_cfg.hudOn = g_cfg.hudCoins = g_cfg.hudCoords = g_cfg.espNear = g_cfg.god = true;
        g_cfg.espBox = i == 0 ? 0 : i + 1; g_cfg.espLabelStyle = i; g_cfg.wmFrame = g_cfg.wmGraph = true; g_cfg.wmTextAccent = i & 1; g_cfg.wmPos = i; g_cfg.wmStyle = i % 3;
        g_cfg.hudPos = i; g_cfg.radarPos = 3 - i; g_cfg.toastPos = i + (i > 1 ? 2 : 0); g_cfg.toastStyle = i % 3; g_cfg.toastTime = 10;
        Frame(60); for (int k = 0; k < 4; ++k) Toast(k == 2 ? "Длинное предупреждение, которое должно перенестись на несколько строк" : "Сообщение клиента", k);
        Frame(70); Image im; Frame(1, &im); tabs.push_back(std::move(im));
    }
    SavePng(Grid(tabs, 2, 1), dir + "\\overlay.png");
}
// looks of the menu and the PvP panel
static void Styles(const std::string& dir) {
    std::vector<Image> v;
    auto shot = [&](int frames) { Frame(frames); Image i; Frame(1, &i); v.push_back(std::move(i)); };
    for (int st : {2, 3}) for (int k = 0; k < 2; ++k) {
        UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); g_cfg.menuStyle = st; g_cfg.tab = k ? 4 : 0;
        UiSetMenuOpen(true); shot(120);
    }
    SavePng(Grid(v, 2), dir + "\\styles.png"); v.clear();
    for (int d = 0; d < 5; ++d) { UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); ThemeApplyBuiltin(7 + d); g_cfg.tab = 9; UiSetMenuOpen(true); shot(150); }
    UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); ThemeApplyBuiltin(7); g_cfg.menuStyle = 3; UiSetMenuOpen(true); shot(150);
    SavePng(Grid(v, 2), dir + "\\decor.png"); v.clear();
    g_themeSub = 0;
    static const ImVec2 sz[] = {{800, 600}, {1280, 720}, {640, 480}};
    for (auto s : sz) for (int st : {2, 3}) { UiSetMenuOpen(false); Frame(60); Fresh(); FakeMenu(); g_cfg.menuStyle = st; g_cfg.menuDecor = 1; g_w = s.x; g_h = s.y; UiOnResize(g_w, g_h); g_cfg.tab = 9; UiSetMenuOpen(true); shot(120); }
    SavePng(Grid(v, 3), dir + "\\small.png"); v.clear();
    UiSetMenuOpen(false); g_w = 1920; g_h = 1080; UiOnResize(g_w, g_h); Fresh(); FakeGame(); g_snap.esp.clear(); g_cfg.hudOn = g_cfg.radarOn = true; Frame(60);
    FakePvp(true, 100, 150); { std::lock_guard<std::mutex> lk(g_snap.mtx); g_snap.pvp.msg = "К бою!"; g_snap.pvp.msgT = 1.5f; } shot(90);
    FakePvp(true, 32, 90); g_snap.pvp.hits = 1; g_snap.pvp.hurts = 1; g_snap.pvp.ammo = 1; shot(8);
    FakePvp(true, 66, 0); g_snap.pvp.foe[1].respawn = 2.4f; g_snap.pvp.over = g_snap.pvp.won = true; shot(90);
    FakePvp(true, 0, 90); g_snap.pvp.over = g_snap.pvp.dead = true; shot(90);
    SavePng(Grid(v, 2), dir + "\\pvp.png"); v.clear();
    for (int m = 1; m < GM_Count; ++m) { FakePvp(true, 70, 100, m); if (m == GM_OneShot) g_snap.pvp.foe[1].respawn = 3; g_snap.pvp.hidden = m == GM_Survive; shot(90); }
    SavePng(Grid(v, 2, 2), dir + "\\hud.png"); v.clear();
    for (int m = GM_Waves; m < GM_Count; ++m) { FakePvp(true, 0, 100, m); g_snap.pvp.over = true; g_snap.pvp.record = m == GM_Waves; g_snap.pvp.cheated = m == GM_Time; shot(90); }
    SavePng(Grid(v, 3, 2), dir + "\\over.png"); v.clear();
    FakePvp(false);
    for (int m = 0; m < GM_Count; ++m) { Fresh(); FakeMenu(); g_w = 860; g_h = 1000; g_menuPos = ImVec2(-1, -1); g_cfg.watermark = false; g_cfg.menuH = 950; g_cfg.tab = kTabPvp; g_cfg.pvpMode = m; UiSetMenuOpen(true); shot(90); }
    SavePng(Grid(v, 4), dir + "\\modes.png"); v.clear();
    for (int k = 0; k < 6; ++k) {
        Fresh(); if (k == 1) FakeMenu(); else FakeGame(); g_w = 860; g_h = k == 5 ? 480 : 1000; if (k == 5) g_w = 640; g_menuPos = ImVec2(-1, -1); g_cfg.watermark = false; g_cfg.menuH = 950; g_cfg.tab = kTabItems;
        g_itemCat = k == 2 ? (int)IT_Weapon : -1; strcpy(g_itemFind, k == 3 ? "ключ" : k == 4 ? "qwe" : ""); g_snap.held = k == 1 ? -1 : 2; UiSetMenuOpen(true); shot(90);
    }
    SavePng(Grid(v, 3), dir + "\\items.png"); v.clear(); g_itemFind[0] = 0; g_itemCat = -1;
    for (int k = 0; k < 8; ++k) {
        UiSetMenuOpen(false); Frame(40); Fresh(); FakeGame(); FakeWorld(k != 6); g_w = k == 7 ? 640 : 860; g_h = k == 7 ? 480 : 1150; g_menuPos = ImVec2(-1, -1); g_cfg.watermark = false; g_cfg.menuH = 1150;
        const int tabs[] = {kTabHome, kTabMap, kTabTime, kTabAuto, kTabStats, 0, kTabMap, kTabMap}; g_cfg.tab = tabs[k]; g_cfg.senseOn = k == 5; g_cfg.binds[BA_Rewind] = 'Z'; g_mapZoom = 0; g_mapPan = ImVec2(0, 0); g_mapFloor = -1;
        g_cfg.autoRules = "1,0,0,5.00,0;1,2,1,2.00,4;"; UiSetMenuOpen(true); shot(150);
    }
    SavePng(Grid(v, 4), dir + "\\world.png"); v.clear();
    UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); FakeWorld(true); g_w = 1920; g_h = 1080; UiOnResize(g_w, g_h); g_cfg.senseOn = true;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); g_snap.radar = {{3, 2, true, 0, 3.6f}, {-9, 4, true, 1, 9.8f}, {1, -13, true, 2, 13}}; } world::g_world.hold = 1u << world::WD_Slow | 1; shot(90);
    world::g_world.rewinding = true; world::g_world.rewound = 7.4f; world::g_world.hold = 0; shot(90);
    SavePng(Grid(v, 2, 2), dir + "\\world_over.png"); v.clear(); Fresh();
    for (int k = 0; k < 8; ++k) {
        UiSetMenuOpen(false); Frame(40); Fresh(); FakeGame(); FakeWorld(true); g_w = k == 7 ? 640 : 860; g_h = k == 7 ? 480 : 1150; g_menuPos = ImVec2(-1, -1); g_cfg.menuH = 1150; g_cfg.tab = k == 6 ? 5 : kTabWm; g_wmSub = k < 6 ? k : 0;
        if (k && k < 6) WmLook(k == 1 ? 6 : k == 2 ? 2 : k == 3 ? 9 : k == 4 ? 3 : 7, g_cfg);
        if (k == 1) g_cfg.wmNoteOn = g_cfg.wmGraph = g_cfg.wmEnemy = true; UiSetMenuOpen(true); shot(150);
    }
    SavePng(Grid(v, 4), dir + "\\wm_tab.png"); v.clear();
    for (int i = 0; i < (int)std::size(kWmLooks) + 4; ++i) {
        UiSetMenuOpen(false); Frame(40); Fresh(); FakeGame(); FakeWorld(true); g_w = 620; g_h = i == 11 || i > 12 ? 230 : 90; g_cfg.wmScale = 1.5f; WmLook(i < 12 ? i : 2, g_cfg);
        if (i == 11) g_cfg.wmEnemy = g_cfg.wmRun = g_cfg.wmGraph = true; if (i == 12) { g_cfg.wmOutline = true; g_cfg.wmStyle = 2; g_cfg.wmFx = 1; g_cfg.wmFxAll = true; g_cfg.wmSpace = 3; } if (i == 13) { WmLook(7, g_cfg); g_cfg.wmColumn = true; g_cfg.wmPos = 2; } if (i == 14) { g_cfg.wmColumn = true; g_cfg.wmStyle = 2; g_cfg.wmPos = 0; g_cfg.wmFx = 5; } if (i == 15) { g_cfg.wmColumn = true; g_cfg.wmEdge = 2; g_cfg.wmGraph = true; g_cfg.wmGraphKind = 1; g_cfg.wmPos = 5; }
        UiOnResize(g_w, g_h); shot(170);
    }
    SavePng(Grid(v, 3), dir + "\\wm_looks.png"); v.clear();
    // the menu with its groups; the new tabs; what they draw
    g_w = 1920; g_h = 1080; UiOnResize(g_w, g_h); g_routes = {guide::Template(0), guide::Template(1)}; g_routes[0].steps[1].text = "в подвале у верстака"; g_routesLoaded = true;
    auto fresh = [&](float w, float h) { UiSetMenuOpen(false); Frame(40); Fresh(); FakeGame(); FakeWorld(true); FakeGuide(true); g_cfg.watermark = false; g_cfg.routeName = "Главная дверь"; g_cfg.routePanel = false; g_w = w; g_h = h; g_menuPos = ImVec2(-1, -1); g_cfg.menuH = std::min(950.f, h); };
    for (int k = 0; k < 9; ++k) { fresh(k == 7 ? 660 : 860, 560); g_cfg.menuTabLook = k == 5 ? 1 : k == 6 ? 2 : 0; g_cfg.menuRows = k == 8; const int tb[] = {kTabHome, 1, kTabRoute, 0, kTabTheme, 9, kTabMap, kTabMap, 1}; g_cfg.tab = tb[k]; UiSetMenuOpen(true); shot(120); }
    SavePng(Grid(v, 3), dir + "\\menu_top.png"); v.clear();
    for (int k = 0; k < 8; ++k) { fresh(860, 1500); g_cfg.menuH = 1500; const int tb[] = {kTabFind, kTabRoute, kTabRoute, kTabRoute, kTabTrain, kTabOver, kTabOver, kTabOver}; g_cfg.tab = tb[k]; g_routeSub = k > 1 && k < 4 ? k - 1 : 0; g_overSub = k > 5 ? k - 5 : 0; g_routeSel = k == 1 ? 1 : -1; g_cfg.kitOn = true; g_cfg.slotItem[0] = "Hammer"; g_cfg.binds[BA_Slot1] = 'J'; UiSetMenuOpen(true); shot(120); }
    SavePng(Grid(v, 4), dir + "\\guide_tabs.png"); v.clear(); g_routeSub = g_overSub = 0; g_routeSel = -1;
    for (int k = 0; k < 4; ++k) { fresh(1280, 720); UiOnResize(1280, 720); g_cfg.routePanel = g_cfg.crossOn = g_cfg.keysOn = g_cfg.speedOn = true; g_cfg.guideStyle = k == 2 ? 1 : 0; g_cfg.crossStyle = k; g_cfg.keysLook = k % 3; g_cfg.guideLine = k == 1; g_cfg.speedPos = k == 3; g_cfg.routePos = k; g_cfg.keysPos = 3 - k; if (k == 3) { std::lock_guard<std::mutex> lk(guide::g_guide.m); guide::g_guide.target.front = false; guide::g_guide.target.rz = -2; } shot(120); }
    SavePng(Grid(v, 2), dir + "\\guide_over.png"); v.clear(); g_w = 1920; g_h = 1080; UiOnResize(g_w, g_h);
    g_routes.clear(); FakeGuide(false); FakeWorld(false); Fresh();
}
#endif

static void Perf() {
    auto run = [](const char* name) {
        Frame(200);
        LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f);
        std::vector<double> t; size_t al = g_allocs;
        for (int i = 0; i < 1500; ++i) { QueryPerformanceCounter(&a); Frame(1); QueryPerformanceCounter(&b); t.push_back((b.QuadPart - a.QuadPart) * 1e6 / f.QuadPart); }
        double n = double(g_allocs - al) / 1500;
        std::sort(t.begin(), t.end());
        printf("  %-22s median %6.0f us   p99 %6.0f us   %5.1f allocations/frame\n", name, t[750], t[1485], n);
    };
    Fresh(); FakeGame(); run("in game, defaults");
    g_cfg.hitboxes = true; run("in game, hitboxes");
#ifndef ZEN_BASE
    g_cfg.radarOn = g_cfg.hudOn = true; run("in game, everything");
#endif
    Fresh(); FakeMenu(true); g_cfg.customUi = true; run("custom main menu");
#ifndef ZEN_BASE
    Fresh(); g_cfg.customUi = true; FakePause(3); run("custom pause menu"); Fresh(); FakeMenu(true); g_cfg.customUi = true;
#endif
    UiSetMenuOpen(true);
    static const char* n[] = {"tab visuals", "tab player", "tab resources", "tab interface", "tab theme", "tab client", "tab configs", "tab notifications", "tab key binds", "tab pvp", "tab items", "tab home", "tab map", "tab time", "tab rules", "tab statistics", "tab watermark", "tab search", "tab route", "tab training", "tab overlay"};
    for (int i = 0; i < kTabCount; ++i) { g_cfg.tab = i; run(n[i]); }
#ifndef ZEN_BASE
    g_cfg.menuDecor = 4; run("window, matrix");
#endif
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::string mode = argc > 1 ? argv[1] : "", arg = argc > 2 ? argv[2] : "";
    if (mode == "diff") {
        int bad = 0, n = 0;
        WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((arg + "\\*.raw").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) { printf("no frames\n"); return 1; }
        do {
            auto rd = [&](const std::string& p) { std::vector<uint8_t> v; if (FILE* f = fopen(p.c_str(), "rb")) { fseek(f, 0, SEEK_END); v.resize(ftell(f)); rewind(f); if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear(); fclose(f); } return v; };
            auto a = rd(arg + "\\" + fd.cFileName), b = rd(std::string(argv[3]) + "\\" + fd.cFileName);
            size_t diff = 0; int mx = 0, x0 = 9999, y0 = 9999, x1 = 0, y1 = 0;
            if (a.size() != b.size() || a.empty()) diff = 1, mx = 255;
            else for (size_t i = 0; i < a.size(); i += 4) { int d = std::max({abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]), abs(a[i + 2] - b[i + 2])}); if (d > 2) { ++diff; mx = std::max(mx, d); int x = i / 4 % 1920, y = i / 4 / 1920; x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } }
            ++n;
            if (diff) { ++bad; printf("  %-22s %zu pixels differ, max %d, area %d,%d - %d,%d\n", fd.cFileName, diff, mx, x0, y0, x1, y1); }
        } while (FindNextFileA(h, &fd));
        printf("diff: %d frames, %d differ\n", n, bad);
        return bad != 0;
    }
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &g_dev, nullptr, &g_ctx))) { printf("no device\n"); return 1; }
    char cwd[MAX_PATH]; GetCurrentDirectoryA(MAX_PATH, cwd);
    g_baseDir = std::string(cwd) + "\\";
    g_disclaimerOpen = false; g_ready = true;
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    static std::string clip;               // the real clipboard is not touched
    ImGui::GetPlatformIO().Platform_SetClipboardTextFn = [](ImGuiContext*, const char* t) { clip = t; };
    ImGui::GetPlatformIO().Platform_GetClipboardTextFn = [](ImGuiContext*) { return clip.c_str(); };
    UiInit(g_w, g_h);
    ImGui_ImplDX11_Init(g_dev, g_ctx);
    int rc = 0;
#ifndef ZEN_BASE
    g_testBlur = mode != "same" && mode != "click" && mode != "perf";      // "same": everything but the blur looks as before
#endif
    if (mode == "same") {
        for (auto& [n, im] : CommonScenes()) if (FILE* f = fopen((arg + "\\" + n + ".raw").c_str(), "wb")) { fwrite(im.px.data(), 4, im.px.size(), f); fclose(f); }
    } else if (mode == "perf") Perf();
#ifndef ZEN_BASE
    else if (mode == "shots") Shots(arg);
    else if (mode == "styles") Styles(arg);
    else if (mode == "click") Clicks();
    else if (mode == "look") Look30();
    else if (mode == "glass") Glass30(arg);
    else if (mode == "fuzz") Fuzz(atoi(arg.c_str()));
    rc = g_failed != 0;
#endif
    printf("%s done\n", mode.c_str());
    fflush(stdout);
    ExitProcess(rc);
}
