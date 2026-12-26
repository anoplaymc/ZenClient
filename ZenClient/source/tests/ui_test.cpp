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
void ActionUiPress(const UiElem& e, int, float) { ++g_presses; g_pressed = e.label; }
#else
void ActionUiPress(const UiElem&, int, float) { ++g_presses; }
#endif

// ---- harness
struct Image { int w = 0, h = 0; std::vector<uint32_t> px; };
static float g_w = 1920, g_h = 1080;
static void Frame(int n = 1, Image* out = nullptr) {
    for (int i = 0; i < n; ++i) {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(g_w, g_h);
        io.DeltaTime = 1 / 60.f;
        UiPreFrame();
        ImGui_ImplDX11_NewFrame();
        ImGui::NewFrame();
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
    g_ctx->OMSetRenderTargets(1, &v, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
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
static std::string Now() { return ConfigToJson(""); }
static bool Shown(const char* part) { for (auto& t : g_toastLog) if (t.text.find(part) != std::string::npos) return true; return false; }

static void Clicks() {
    Fresh(); FakeMenu(); UiSetMenuOpen(true); Frame(30);
    for (int t = 0; t < kTabCount; ++t) { ImGuiWindow* w = Win("##zenmenu"); char id[16]; snprintf(id, sizeof id, "##tab%d", t); Press(In(w->ID, id)); CHECK(g_cfg.tab == t); }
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
    for (int st = 0; st < 4; ++st) for (int dec = 0; dec < 6; ++dec) {
        Fresh(); FakeMenu(); g_cfg.menuStyle = st; g_cfg.menuDecor = dec; g_cfg.tab = 0; UiSetMenuOpen(true); Frame(60);
        CHECK(Win("##zenmenu") && Win(st == 1 ? "##col0" : "##content"));
        UiSetMenuOpen(false); Frame(80); CHECK(!Win("##zenmenu") && !UiWantsInput());
        CHECK(!dec || ImGui::GetBackgroundDrawList()->VtxBuffer.Size == 0);                   // decorations leave with the menu
    }
    for (int st = 2; st < 4; ++st) {
        Fresh(); FakeMenu(); g_cfg.menuStyle = st; UiSetMenuOpen(true); Frame(40);
        for (int t = 0; t < kTabCount; ++t) { char id[16]; snprintf(id, sizeof id, "##tab%d", t); Press(In(Win("##zenmenu")->ID, id)); CHECK(g_cfg.tab == t); }
        Tab(1); Row("god"); CHECK(g_cfg.god);
        Tab(4); Seg("mstyle", 0); CHECK(g_cfg.menuStyle == 0); UiSetMenuOpen(false); Frame(60);
    }
    Fresh(); FakeMenu(); UiSetMenuOpen(true); Tab(4); Seg("mstyle", 1); CHECK(g_cfg.menuStyle == 1); Frame(40);
    UiSetMenuOpen(false); Frame(60);
    for (int t = 0; t < kTabCount; ++t) {                                                     // opens at the last used column
        char id[16]; g_cfg.tab = t; UiSetMenuOpen(true); Frame(40);
        snprintf(id, sizeof id, "##col%d", t); ImGuiWindow* w = Win(id);
        CHECK(w && w->Pos.x >= 0 && w->Pos.x + w->Size.x <= g_w && w->Pos.y + w->Size.y <= g_h);
        snprintf(id, sizeof id, "##tab%d", t); ImGuiID tab = In(Win("##cols")->ID, id);
        ImGui::GetIO().AddMousePosEvent(-100, -100); Frame(1);
        Press(tab); CHECK(g_cfg.menuFold == 1 << t); Frame(60); Press(tab); CHECK(g_cfg.menuFold == 0); Frame(60);
        UiSetMenuOpen(false); Frame(60);
    }
    g_cfg.tab = 1; UiSetMenuOpen(true); Frame(40); g_contentPart = "##col1"; Row("god"); CHECK(g_cfg.god);
    UiSetMenuOpen(false); Frame(60); g_cfg.tab = kTabKeys; UiSetMenuOpen(true); Frame(40); g_contentPart = "##col8";
    g_cfg.tab = 0; Btn("bk0"); CHECK(UiCapturingKey()); UiKeyDown(VK_F6); Frame(2); CHECK(g_cfg.binds[BA_Restart] == VK_F6);
    UiSetMenuOpen(false); Frame(60); g_cfg.tab = 4; UiSetMenuOpen(true); Frame(40); g_contentPart = "##col4";
    before = Now(); Press(In(In(Content(), 1007), "##theme")); CHECK(ThemePreviewActive() && g_cfg.menuDecor == 1 && g_cfg.menuStyle == 1); Bar("pvno"); CHECK(Now() == before);
    { ImGuiWindow* c = Win("##cols"); float x = c->Scroll.x; ImGuiIO& io = ImGui::GetIO();                  // Shift + wheel moves the row, the wheel alone a column
      ImGuiWindow* col = Win("##col4"); io.AddMousePosEvent(col->Pos.x + 100, col->Pos.y + 300); Frame(3);
      io.AddMouseWheelEvent(0, -2); Frame(10); CHECK(c->Scroll.x == x && col->Scroll.y > 0); Frame(120);
      io.AddKeyEvent(ImGuiMod_Shift, true); Frame(2); io.AddMouseWheelEvent(0, 2); Frame(10); io.AddKeyEvent(ImGuiMod_Shift, false); Frame(2); CHECK(c->Scroll.x < x); }
    { ImGuiWindow* w = Win("##zenmenu"); Press(In(In(w->ID, "lclose"), "##b")); CHECK(!g_menuOpen); }
    g_contentPart = "##content"; Frame(60);
    Fresh(); FakeGame(); Frame(60);
    printf("click: %d checks, %d failed\n", g_checks, g_failed);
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
            g_cfg.menuStyle = rnd(4); g_cfg.menuDecor = rnd(6); g_cfg.pvpMode = rnd(GM_Count); FakePvp(rnd(2), (float)rnd(120), (float)rnd(150), rnd(GM_Count)); g_snap.pvp.over = rnd(4) == 0; g_snap.pvp.hurts = rnd(9); }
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
    for (int st = 1; st < 4; ++st) for (int k = 0; k < 2; ++k) {
        UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); g_cfg.menuStyle = st; g_cfg.tab = k ? 4 : 0;
        if (k) g_cfg.menuFold = 0b0110;
        UiSetMenuOpen(true); shot(120);
    }
    SavePng(Grid(v, 2), dir + "\\styles.png"); v.clear();
    for (int k = 0; k < 2; ++k) { UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); g_cfg.watermark = g_cfg.hudOn = g_cfg.radarOn = true; g_cfg.menuStyle = 1; g_cfg.menuDecor = k; g_cfg.tab = k ? 9 : 0; UiSetMenuOpen(true); shot(150); }
    SavePng(Grid(v, 1), dir + "\\list.png"); v.clear();
    for (int d = 0; d < 5; ++d) { UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); ThemeApplyBuiltin(7 + d); g_cfg.tab = 9; UiSetMenuOpen(true); shot(150); }
    UiSetMenuOpen(false); Frame(60); Fresh(); FakeGame(); ThemeApplyBuiltin(7); g_cfg.menuStyle = 1; UiSetMenuOpen(true); shot(150);
    SavePng(Grid(v, 2), dir + "\\decor.png"); v.clear();
    static const ImVec2 sz[] = {{800, 600}, {1280, 720}, {640, 480}};
    for (auto s : sz) for (int st = 1; st < 4; ++st) { UiSetMenuOpen(false); Frame(60); Fresh(); FakeMenu(); g_cfg.menuStyle = st; g_cfg.menuDecor = 1; g_w = s.x; g_h = s.y; UiOnResize(g_w, g_h); g_cfg.tab = 9; UiSetMenuOpen(true); shot(120); }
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
    Fresh(); g_w = 1920; g_h = 1080; UiSetMenuOpen(false); Frame(60); g_cfg.menuStyle = 1; g_cfg.tab = kTabPvp; UiSetMenuOpen(true); shot(120);
    SavePng(v[0], dir + "\\modes_list.png"); v.clear();
    for (int k = 0; k < 6; ++k) {
        Fresh(); if (k == 1) FakeMenu(); else FakeGame(); g_w = 860; g_h = k == 5 ? 480 : 1000; if (k == 5) g_w = 640; g_menuPos = ImVec2(-1, -1); g_cfg.watermark = false; g_cfg.menuH = 950; g_cfg.tab = kTabItems;
        g_itemCat = k == 2 ? (int)IT_Weapon : -1; strcpy(g_itemFind, k == 3 ? "ключ" : k == 4 ? "qwe" : ""); g_snap.held = k == 1 ? -1 : 2; UiSetMenuOpen(true); shot(90);
    }
    SavePng(Grid(v, 3), dir + "\\items.png"); v.clear(); g_itemFind[0] = 0; g_itemCat = -1;
    Fresh(); FakeGame(); g_w = 1920; g_h = 1080; UiSetMenuOpen(false); Frame(60); g_cfg.menuStyle = 1; g_cfg.tab = kTabItems; UiSetMenuOpen(true); shot(120);
    SavePng(v[0], dir + "\\items_list.png");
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
    static const char* n[] = {"tab visuals", "tab player", "tab resources", "tab interface", "tab theme", "tab client", "tab configs", "tab notifications", "tab key binds", "tab pvp", "tab items"};
    for (int i = 0; i < kTabCount; ++i) { g_cfg.tab = i; run(n[i]); }
#ifndef ZEN_BASE
    g_cfg.menuStyle = 1; run("list"); g_cfg.menuDecor = 1; run("list, New Year");
    g_cfg.menuDecor = 4; run("list, matrix"); g_cfg.menuStyle = 0; run("window, matrix");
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
    if (mode == "same") {
        for (auto& [n, im] : CommonScenes()) if (FILE* f = fopen((arg + "\\" + n + ".raw").c_str(), "wb")) { fwrite(im.px.data(), 4, im.px.size(), f); fclose(f); }
    } else if (mode == "perf") Perf();
#ifndef ZEN_BASE
    else if (mode == "shots") Shots(arg);
    else if (mode == "styles") Styles(arg);
    else if (mode == "click") Clicks();
    else if (mode == "fuzz") Fuzz(atoi(arg.c_str()));
    rc = g_failed != 0;
#endif
    printf("%s done\n", mode.c_str());
    fflush(stdout);
    ExitProcess(rc);
}
