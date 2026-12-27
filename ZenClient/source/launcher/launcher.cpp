// ZenClient Launcher: a small GUI (Dear ImGui + D3D11) that starts Granny Legacy with ZenClient
// (ZenClient\ZenClient.dll is loaded into the game) and installs updates from the chosen channel.
// Works on Windows and under Steam Proton. Command line: --zen starts immediately without the GUI, --vanilla does the
// same without ZenClient.
#include "update.hpp"
#include "../src/version.hpp"
#include "../src/blur.hpp"
#include <windows.h>
#include <d3d11.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <atomic>
#include <thread>
#include <mutex>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
// An update replaces the files next to the launcher and starts the new ZenClient.exe (see update.hpp).

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
void ZenImAssert(const char*, const char*, int) {}

namespace {

// ------------------------------------------------------------------ paths & checks
std::wstring g_dir;
std::wstring Dir() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    std::wstring s(buf, n);
    return s.substr(0, s.find_last_of(L"\\/") + 1);
}
bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
std::string Utf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
bool IsWine() { return GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != nullptr; }

float g_accent[3] = {0.27f, 0.87f, 0.55f};
void LoadAccent() {
    FILE* f = _wfopen((g_dir + L"ZenClient\\config.ini").c_str(), L"r");
    if (!f) return;
    char line[256];
    int settings = 0;
    while (fgets(line, sizeof line, f)) {
        float v;
        sscanf(line, "settings_version=%d", &settings);
        if (settings < ZEN_SETTINGS) continue;       // reset by an update, the client will not use it either
        if (sscanf(line, "accent_r=%f", &v) == 1) g_accent[0] = v;
        if (sscanf(line, "accent_g=%f", &v) == 1) g_accent[1] = v;
        if (sscanf(line, "accent_b=%f", &v) == 1) g_accent[2] = v;
    }
    fclose(f);
    for (float& c : g_accent) c = std::clamp(c, 0.f, 1.f);
}

// ------------------------------------------------------------------ game launching (worker thread)
enum class St { Idle, Starting, Injecting, Running, Error };
std::atomic<St> g_state{St::Idle};
std::mutex g_msgMtx;
std::string g_msg;
HANDLE g_proc = nullptr;
void SetMsg(const std::string& m) { std::lock_guard<std::mutex> lk(g_msgMtx); g_msg = m; }
std::string GetMsg() { std::lock_guard<std::mutex> lk(g_msgMtx); return g_msg; }

bool ModuleLoaded(DWORD pid, const wchar_t* name) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W me{sizeof me};
    bool found = false;
    for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me))
        if (_wcsicmp(me.szModule, name) == 0) { found = true; break; }
    CloseHandle(snap);
    return found;
}

std::wstring g_extraArgs;

bool Launch(bool zen) {
    std::wstring exe = g_dir + L"Granny Legacy.exe";
    std::wstring dll = g_dir + L"ZenClient\\ZenClient.dll";
    if (!Exists(exe)) { SetMsg("Не найден «Granny Legacy.exe» рядом с лаунчером"); g_state = St::Error; return false; }
    if (zen && !Exists(dll)) { SetMsg("Не найден ZenClient\\ZenClient.dll"); g_state = St::Error; return false; }
    g_state = St::Starting;
    SetMsg("Запускаем Granny Legacy…");
    std::wstring cmd = L"\"" + exe + L"\"" + g_extraArgs;
    STARTUPINFOW si{sizeof si};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, g_dir.c_str(), &si, &pi)) {
        SetMsg("Не удалось запустить игру (код " + std::to_string(GetLastError()) + ")");
        g_state = St::Error;
        return false;
    }
    CloseHandle(pi.hThread);
    g_proc = pi.hProcess;
    if (zen) {
        g_state = St::Injecting;
        SetMsg("Подключаем ZenClient…");
        for (int i = 0; i < 400 && !ModuleLoaded(pi.dwProcessId, L"UnityPlayer.dll"); ++i)
            if (WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0) { SetMsg("Игра закрылась во время запуска"); g_state = St::Error; return false; }
        size_t bytes = (dll.size() + 1) * sizeof(wchar_t);
        void* mem = VirtualAllocEx(pi.hProcess, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        bool ok = false;
        if (mem && WriteProcessMemory(pi.hProcess, mem, dll.c_str(), bytes, nullptr)) {
            auto loadLib = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
            HANDLE th = CreateRemoteThread(pi.hProcess, nullptr, 0, loadLib, mem, 0, nullptr);
            if (th) {
                WaitForSingleObject(th, 15000);
                DWORD code = 0;
                GetExitCodeThread(th, &code);
                ok = code != 0;
                CloseHandle(th);
            }
            VirtualFreeEx(pi.hProcess, mem, 0, MEM_RELEASE);
        }
        if (!ok) { SetMsg("Игра запущена, но ZenClient подключить не удалось"); g_state = St::Error; return false; }
    }
    SetMsg(zen ? "Игра запущена с ZenClient · Правый Shift — меню" : "Оригинальная игра запущена");
    g_state = St::Running;
    return true;
}

// ------------------------------------------------------------------ D3D11 window
ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
IDXGISwapChain* g_sc = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
HWND g_hwnd = nullptr;
const int W = 900, H = 540, TITLE_H = 54;

void CreateRTV() {
    ID3D11Texture2D* bb = nullptr;
    g_sc->GetBuffer(0, IID_PPV_ARGS(&bb));
    if (bb) { g_dev->CreateRenderTargetView(bb, nullptr, &g_rtv); bb->Release(); }
}
bool CreateDevice(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    D3D_FEATURE_LEVEL fl;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &sd, &g_sc, &g_dev, &fl, &g_ctx);
    if (FAILED(hr)) hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &sd, &g_sc, &g_dev, &fl, &g_ctx);
    if (FAILED(hr)) return false;
    CreateRTV();
    return true;
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return TRUE;
    switch (m) {
    case WM_NCHITTEST: {
        POINT p{(short)LOWORD(l), (short)HIWORD(l)};
        ScreenToClient(h, &p);
        if (p.y >= 0 && p.y < TITLE_H && p.x < W - 110) return HTCAPTION;  // drag by the title bar
        return HTCLIENT;
    }
    case WM_SIZE:
        if (g_dev && w != SIZE_MINIMIZED) {
            if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
            g_sc->ResizeBuffers(0, LOWORD(l), HIWORD(l), DXGI_FORMAT_UNKNOWN, 0);
            CreateRTV();
        }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ------------------------------------------------------------------ UI helpers
ImFont *F_Item, *F_Body, *F_Semi, *F_Small, *F_Title, *F_Huge;
float g_dt = 1 / 60.f, g_time = 0;
inline ImU32 RGBA(int r, int g, int b, float a = 1.f) { return IM_COL32(r, g, b, (int)(std::clamp(a, 0.f, 1.f) * 255.f)); }
inline ImU32 Accent(float a = 1.f) { return ImGui::ColorConvertFloat4ToU32(ImVec4(g_accent[0], g_accent[1], g_accent[2], a)); }
inline ImU32 AccentMix(float k) {
    ImVec4 c(g_accent[0], g_accent[1], g_accent[2], 1);
    c.x += (1 - c.x) * k; c.y += (1 - c.y) * k; c.z += (1 - c.z) * k;
    return ImGui::ColorConvertFloat4ToU32(c);
}
ImU32 OnAccent() { return 0.299f * g_accent[0] + 0.587f * g_accent[1] + 0.114f * g_accent[2] > 0.6f ? RGBA(12, 14, 18) : RGBA(255, 255, 255); }
ImU32 Lerp(ImU32 a, ImU32 b, float t) {
    ImVec4 x = ImGui::ColorConvertU32ToFloat4(a), y = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t, x.z + (y.z - x.z) * t, x.w + (y.w - x.w) * t));
}
ImU32 Fade(ImU32 c, float a) { ImVec4 v = ImGui::ColorConvertU32ToFloat4(c); v.w *= a; return ImGui::ColorConvertFloat4ToU32(v); }
float Approach(float cur, float target, float speed) {
    float v = cur + (target - cur) * (1.f - std::exp(-speed * g_dt));
    return std::fabs(v - target) < 0.0005f ? target : v;
}
inline float EaseOut(float t) { return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }
ImGuiStorage g_animStore;
float Anim(ImGuiID id, float target, float speed = 14.f) {
    float* v = g_animStore.GetFloatRef(id, target);           // the first value is the target itself
    *v = Approach(*v, target, speed);
    return *v;
}
ImVec2 TS(ImFont* f, const char* t) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, t); }
float g_alpha = 1.f;
void Tx(ImDrawList* dl, ImFont* f, ImVec2 p, ImU32 c, const char* t) { dl->AddText(f, f->FontSize, p, Fade(c, g_alpha), t); }

void Check(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    dl->PathLineTo(ImVec2(c.x - r * 0.55f, c.y));
    dl->PathLineTo(ImVec2(c.x - r * 0.12f, c.y + r * 0.45f));
    dl->PathLineTo(ImVec2(c.x + r * 0.6f, c.y - r * 0.45f));
    dl->PathStroke(col, 0, 2.f);
}
void Cross(ImDrawList* dl, ImVec2 c, float r, ImU32 col, float th = 2.f) {
    dl->AddLine(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, th);
    dl->AddLine(ImVec2(c.x - r, c.y + r), ImVec2(c.x + r, c.y - r), col, th);
}
void Play(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    dl->AddTriangleFilled(ImVec2(c.x - r * 0.6f, c.y - r), ImVec2(c.x - r * 0.6f, c.y + r), ImVec2(c.x + r * 0.9f, c.y), col);
}

void Download(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r * 0.35f), col, 2.f);
    dl->PathLineTo(ImVec2(c.x - r * 0.55f, c.y - r * 0.15f)); dl->PathLineTo(ImVec2(c.x, c.y + r * 0.4f)); dl->PathLineTo(ImVec2(c.x + r * 0.55f, c.y - r * 0.15f));
    dl->PathStroke(col, 0, 2.f);
    dl->AddLine(ImVec2(c.x - r * 0.8f, c.y + r), ImVec2(c.x + r * 0.8f, c.y + r), col, 2.f);
}

// Frosted panel over whatever has been drawn so far (BlurCapture must have been called on this list).
void GlassPanel(ImDrawList* dl, ImVec2 a, ImVec2 b, float R, float density) {
    BlurRect(dl, a, b, R, g_alpha);
    dl->AddRectFilled(a, b, Fade(RGBA(15, 17, 22, BlurReady() ? density : 0.94f), g_alpha), R);
    dl->AddRect(a, b, Fade(RGBA(255, 255, 255, 0.09f), g_alpha), R);
}

// The main button. Returns true when clicked.
bool BigButton(const char* id, const char* title, const char* sub, ImVec2 p, ImVec2 size, bool update, bool enabled) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("##b", size) && enabled;
    bool hov = ImGui::IsItemHovered() && enabled;
    float ht = Anim(ImGui::GetID("h"), hov ? 1.f : 0.f, 14.f);
    float pr = Anim(ImGui::GetID("p"), ImGui::IsItemActive() && enabled ? 1.f : 0.f, 30.f);
    float en = Anim(ImGui::GetID("e"), enabled ? 1.f : 0.f, 10.f);
    ImGui::PopID();
    float sh = pr * 2.f, R = 16.f, al = g_alpha * (0.45f + 0.55f * en);
    ImVec2 a(p.x + sh, p.y + sh), b(p.x + size.x - sh, p.y + size.y - sh);
    for (int i = 5; i >= 1; --i) {
        float g = i * (2.f + 2.5f * ht);
        dl->AddRectFilled(ImVec2(a.x - g, a.y - g + 4), ImVec2(b.x + g, b.y + g + 4), Fade(Accent(0.035f + 0.03f * ht), al * en), R + g);
    }
    dl->AddRectFilled(a, b, Fade(AccentMix(0.10f * ht), al), R);
    dl->AddRectFilled(ImVec2(a.x + 2, a.y + 1), ImVec2(b.x - 2, (a.y + b.y) * 0.5f), Fade(RGBA(255, 255, 255, 0.09f + 0.05f * ht), al), R, ImDrawFlags_RoundCornersTop);
    ImU32 tc = OnAccent();
    ImVec2 ic(a.x + 40, (a.y + b.y) * 0.5f);
    dl->AddCircleFilled(ic, 20, Fade(RGBA(0, 0, 0, 0.14f), al), 32);
    if (update) Download(dl, ic, 8, Fade(tc, al)); else Play(dl, ImVec2(ic.x + 1 + ht * 2, ic.y), 8, Fade(tc, al));
    dl->AddText(F_Title, F_Title->FontSize, ImVec2(a.x + 74, a.y + 15), Fade(tc, al), title);
    dl->AddText(F_Small, F_Small->FontSize, ImVec2(a.x + 74, a.y + 44), Fade(tc, al * 0.75f), sub);
    return pressed;
}

// Quiet button with a text in the middle.
bool SmallButton(const char* id, const char* title, ImVec2 p, ImVec2 size, bool enabled) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    bool pressed = ImGui::InvisibleButton(id, size) && enabled;
    float ht = Anim(ImGui::GetID(id), ImGui::IsItemHovered() && enabled ? 1.f : 0.f, 14.f), al = g_alpha * (enabled ? 1.f : 0.45f);
    ImVec2 b(p.x + size.x, p.y + size.y), ts = TS(F_Item, title);
    dl->AddRectFilled(p, b, Fade(Accent(0.16f + 0.14f * ht), al), 11);
    dl->AddRect(p, b, Fade(Accent(0.45f + 0.35f * ht), al), 11, 0, 1.2f);
    float x = p.x + (size.x - ts.x - 22) * 0.5f;
    Download(dl, ImVec2(x + 6, p.y + size.y * 0.5f), 6, Fade(RGBA(240, 242, 246), al));
    dl->AddText(F_Item, F_Item->FontSize, ImVec2(x + 22, p.y + (size.y - ts.y) * 0.5f), Fade(RGBA(240, 242, 246), al), title);
    return pressed;
}

bool TitleButton(const char* id, ImVec2 p, ImVec2 s, bool close) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    bool c = ImGui::InvisibleButton(id, s);
    float ht = Anim(ImGui::GetID(id), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
    if (ht > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + s.x, p.y + s.y), close ? RGBA(232, 72, 85, ht) : RGBA(255, 255, 255, 0.08f * ht), 8.f);
    ImVec2 c0(p.x + s.x * 0.5f, p.y + s.y * 0.5f);
    ImU32 col = Lerp(RGBA(160, 166, 178), RGBA(255, 255, 255), ht);
    if (close) Cross(dl, c0, 5.f, col, 1.6f);
    else dl->AddLine(ImVec2(c0.x - 6, c0.y), ImVec2(c0.x + 6, c0.y), col, 1.6f);
    return c;
}

// The new version takes over: it waits for this process to end and deletes the old files.
void StartNewLauncher() {
    std::wstring exe = g_dir + L"ZenClient.exe", cmd = L"\"" + exe + L"\" --updated " + std::to_wstring(GetCurrentProcessId()) + g_extraArgs;
    STARTUPINFOW si{sizeof si}, own{sizeof own};
    GetStartupInfoW(&own);
    if (own.dwFlags & STARTF_USESHOWWINDOW) { si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = own.wShowWindow; }
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, g_dir.c_str(), &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    else MessageBoxW(g_hwnd, L"Обновление установлено. Запустите ZenClient.exe ещё раз.", L"ZenClient", MB_ICONINFORMATION);
}
std::string UpdateProgress(const upd::Info& u) {
    if (u.state != upd::State::Downloading) return "Устанавливаю, не закрывайте лаунчер…";
    char b[64];
    snprintf(b, sizeof b, "Загружено %.1f МБ…", u.bytes / 1048576.0);
    return b;
}

// ------------------------------------------------------------------ main UI
float g_intro = 0.f, g_statusAnim = 0.f, g_hideTimer = -1.f, g_checkFrom = 0.f;
bool g_exeOk = false, g_dllOk = false, g_fontsOk = false, g_wine = false, g_openList = false;
std::string g_notes;            // what is new in the installed version (update.json next to the launcher)

void LoadNotes() {
    std::string text, v, m;
    if (FILE* f = _wfopen((g_dir + L"update.json").c_str(), L"rb")) {
        char b[4096];
        size_t n;
        while (text.size() < 65536 && (n = fread(b, 1, sizeof b, f)) > 0) text.append(b, n);
        fclose(f);
    }
    if (!upd::ParseManifest(text, v, m, g_notes, nullptr) || upd::VersionCompare(v, upd::Get().current) != 0) g_notes.clear();
}
void StartGame() { g_state = St::Starting; std::thread([] { Launch(true); }).detach(); }
void PickChannel(int ch) { if (upd::SetChannel(ch)) g_checkFrom = g_time; }
void OpenFolder(const std::wstring& path) { ShellExecuteW(g_hwnd, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }

const char* const kChannelName[] = {"Стабильный", "Бета-тест"};
const char* const kChannelText[] = {"Проверенные версии", "Ранний доступ, обновления обязательны"};
ImU32 ChannelColor(int ch) { return ch == upd::Beta ? RGBA(255, 176, 66) : RGBA(52, 211, 120); }

// One line of the list. dot: colour of the channel, 0 = an action.
bool ListItem(const char* id, const char* title, const char* text, ImU32 dot, bool selected, bool enabled) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(), size(ImGui::GetContentRegionAvail().x, text ? 46.f : 31.f);
    bool pressed = ImGui::InvisibleButton(id, size) && enabled;
    float ht = Anim(ImGui::GetID(id), ImGui::IsItemHovered() && enabled ? 1.f : 0.f, 18.f), al = g_alpha * (enabled ? 1.f : 0.4f);
    ImVec2 b(p.x + size.x, p.y + size.y);
    if (selected) dl->AddRectFilled(p, b, Fade(Accent(0.14f), al), 9);
    if (ht > 0.01f) dl->AddRectFilled(p, b, Fade(RGBA(255, 255, 255, 0.07f * ht), al), 9);
    float cy = text ? p.y + 16 : p.y + size.y * 0.5f;
    if (dot) dl->AddCircleFilled(ImVec2(p.x + 16, cy), 4.f, Fade(dot, al), 16);
    else dl->AddCircle(ImVec2(p.x + 16, cy), 3.f, Fade(Lerp(RGBA(120, 126, 138), Accent(), ht), al), 12, 1.4f);
    dl->AddText(F_Item, F_Item->FontSize, ImVec2(p.x + 32, cy - F_Item->FontSize * 0.5f), Fade(RGBA(236, 238, 242), al), title);
    if (text) dl->AddText(F_Small, F_Small->FontSize, ImVec2(p.x + 32, p.y + 26), Fade(RGBA(150, 156, 168), al), text);
    if (selected) Check(dl, ImVec2(b.x - 18, p.y + size.y * 0.5f), 6, Fade(Accent(), al));
    return pressed;
}

// The list above the start button: channel of the updates and actions, in groups. Opens upwards.
void OptionsList(ImVec2 p, ImVec2 size, const upd::Info& u, bool locked) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    bool was = ImGui::IsPopupOpen("##list");
    if (ImGui::InvisibleButton("##listbtn", size)) g_openList = true;
    float ht = Anim(ImGui::GetID("##listbtn"), ImGui::IsItemHovered() || was ? 1.f : 0.f), open = Anim(ImGui::GetID("##listopen"), was ? 1.f : 0.f, 18.f);
    ImVec2 b(p.x + size.x, p.y + size.y);
    GlassPanel(dl, p, b, 13, 0.55f);
    if (ht > 0.01f) { dl->AddRectFilled(p, b, Fade(RGBA(255, 255, 255, 0.05f * ht), g_alpha), 13); dl->AddRect(p, b, Fade(Accent(0.55f * ht), g_alpha), 13, 0, 1.2f); }
    dl->AddCircleFilled(ImVec2(p.x + 20, p.y + size.y * 0.5f), 4.5f, Fade(ChannelColor(u.channel), g_alpha), 16);
    Tx(dl, F_Small, ImVec2(p.x + 36, p.y + 8), RGBA(130, 136, 148), "Канал обновлений");
    Tx(dl, F_Item, ImVec2(p.x + 36, p.y + 24), RGBA(236, 238, 242), kChannelName[u.channel]);
    float d = 1.f - 2.f * open;                   // the arrow turns over
    ImVec2 c(b.x - 22, p.y + size.y * 0.5f);
    dl->PathLineTo(ImVec2(c.x - 5, c.y + 2.5f * d)); dl->PathLineTo(ImVec2(c.x, c.y - 2.5f * d)); dl->PathLineTo(ImVec2(c.x + 5, c.y + 2.5f * d));
    dl->PathStroke(Fade(RGBA(200, 205, 214), g_alpha), 0, 1.8f);

    if (g_openList) { g_openList = false; ImGui::OpenPopup("##list"); }
    static float shown = 0.f;
    if (!ImGui::IsPopupOpen("##list")) { shown = 0.f; return; }
    shown = Approach(shown, 1.f, 16.f);
    float e = EaseOut(shown), keep = g_alpha;
    ImGui::SetNextWindowPos(ImVec2(p.x, p.y - 8 + (1 - e) * 10), ImGuiCond_Always, ImVec2(0, 1));
    ImGui::SetNextWindowSize(ImVec2(size.x, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0, 0, 0, 0));
    if (ImGui::BeginPopup("##list", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar)) {
        g_alpha = keep * e;
        ImDrawList* pl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos(), ws = ImGui::GetWindowSize();
        BlurCapture(pl);
        GlassPanel(pl, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), 15, 0.66f);
        auto group = [&](const char* name, bool first) {
            ImVec2 g = ImGui::GetCursorScreenPos();
            float top = first ? 4.f : 10.f;
            if (!first) pl->AddLine(ImVec2(g.x + 8, g.y + 4), ImVec2(wp.x + ws.x - 16, g.y + 4), Fade(RGBA(255, 255, 255, 0.07f), g_alpha));
            pl->AddText(F_Small, F_Small->FontSize, ImVec2(g.x + 10, g.y + top), Fade(RGBA(130, 136, 148), g_alpha), name);
            ImGui::Dummy(ImVec2(1, top + 18));
        };
        group("КАНАЛ ОБНОВЛЕНИЙ", true);
        for (int i = 0; i < 2; ++i) {
            ImGui::PushID(i);
            if (ListItem("##ch", kChannelName[i], kChannelText[i], ChannelColor(i), u.channel == i, !locked) && u.channel != i) { PickChannel(i); ImGui::CloseCurrentPopup(); }
            ImGui::PopID();
        }
        group("ОБНОВЛЕНИЯ", false);
        if (ListItem("##chk", u.state == upd::State::Checking ? "Проверяю…" : "Проверить сейчас", nullptr, 0, false, !locked && u.state != upd::State::Checking)) { PickChannel(u.channel); ImGui::CloseCurrentPopup(); }
        group("ПАПКИ", false);
        if (ListItem("##f1", "Папка игры", nullptr, 0, false, true)) { OpenFolder(g_dir); ImGui::CloseCurrentPopup(); }
        if (ListItem("##f2", "Конфиги и темы ZenClient", nullptr, 0, false, Exists(g_dir + L"ZenClient"))) { OpenFolder(g_dir + L"ZenClient"); ImGui::CloseCurrentPopup(); }
        g_alpha = keep;
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void DrawUi() {
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    ImVec2 disp = ImGui::GetIO().DisplaySize;
    g_intro = Approach(g_intro, 1.f, 5.f);
    float e = EaseOut(g_intro);
    const upd::Info u = upd::Get();
    // ---- background: soft lights that slowly move, seen through the glass panels
    bg->AddRectFilled(ImVec2(0, 0), disp, RGBA(8, 9, 12));
    const ImVec4 ac(g_accent[0], g_accent[1], g_accent[2], 1);
    auto light = [&](ImVec2 c, float r, ImVec4 col, float k) {
        for (int i = 30; i >= 1; --i) { col.w = k * e; bg->AddCircleFilled(c, r * i / 30.f, ImGui::ColorConvertFloat4ToU32(col), 96); }
    };
    light(ImVec2(disp.x * (0.78f + 0.07f * std::sin(g_time * 0.21f)), disp.y * (0.30f + 0.12f * std::cos(g_time * 0.27f))), 300, ac, 0.013f);
    light(ImVec2(disp.x * (0.22f + 0.08f * std::cos(g_time * 0.17f)), disp.y * (0.86f + 0.08f * std::sin(g_time * 0.23f))), 280, ImVec4(ac.x * 0.45f + 0.10f, ac.y * 0.35f + 0.10f, ac.z * 0.5f + 0.45f, 1), 0.012f);
    for (int i = 0; i < 9; ++i) {                 // small sparks
        float t = std::fmod(g_time * (0.018f + 0.004f * (i % 4)) + i * 0.37f, 1.f), x = disp.x * std::fmod(0.13f + i * 0.271f, 1.f) + 18 * std::sin(g_time * 0.4f + i);
        bg->AddCircleFilled(ImVec2(x, disp.y * (1.05f - 1.1f * t)), 1.4f + (i % 3) * 0.7f, Accent(0.35f * e * std::sin(t * IM_PI)), 12);
    }
    bg->AddRect(ImVec2(0, 0), disp, RGBA(255, 255, 255, 0.08f));

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(disp);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    ImGui::Begin("##launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    g_alpha = e;
    const float M = 36, colW = 312, rx = disp.x - M - colW + (1 - e) * 24, lx = M - (1 - e) * 24;

    // ---- title bar
    const std::string head = u.state == upd::State::Checking ? "Проверяю обновления…" : u.back ? "Доступна стабильная версия" : u.found ? "Есть обновление " + u.version : u.state == upd::State::Latest ? "Последняя версия" : u.error;
    dl->AddCircleFilled(ImVec2(M + 5, 27), 4.f + 3.f * (0.5f + 0.5f * std::sin(g_time * 3.f)), Fade(ChannelColor(u.channel), e * 0.2f), 20);
    dl->AddCircleFilled(ImVec2(M + 5, 27), 4.f, Fade(ChannelColor(u.channel), e), 20);
    Tx(dl, F_Small, ImVec2(M + 20, 19), RGBA(150, 156, 168), head.c_str());
    if (TitleButton("##min", ImVec2(disp.x - 96, 12), ImVec2(38, 30), false)) ShowWindow(g_hwnd, SW_MINIMIZE);
    if (TitleButton("##close", ImVec2(disp.x - 52, 12), ImVec2(38, 30), true)) PostMessageW(g_hwnd, WM_CLOSE, 0, 0);

    // ---- name, version, channel
    Tx(dl, F_Small, ImVec2(lx, 84), Accent(), "G R A N N Y   L E G A C Y");
    Tx(dl, F_Huge, ImVec2(lx - 2, 102), RGBA(240, 242, 246), "Zen");
    Tx(dl, F_Huge, ImVec2(lx - 2 + TS(F_Huge, "Zen").x, 102), Accent(), "Client");
    float px = lx;
    auto pill = [&](const std::string& s, ImU32 c) {
        ImVec2 ts = TS(F_Small, s.c_str());
        dl->AddRectFilled(ImVec2(px, 172), ImVec2(px + ts.x + 22, 196), Fade(Fade(c, 0.13f), e), 12);
        dl->AddRect(ImVec2(px, 172), ImVec2(px + ts.x + 22, 196), Fade(Fade(c, 0.32f), e), 12);
        Tx(dl, F_Small, ImVec2(px + 11, 184 - ts.y * 0.5f), c, s.c_str());
        px += ts.x + 30;
    };
    pill("Версия " + u.current, RGBA(200, 205, 214));
    pill(kChannelName[u.channel], ChannelColor(u.channel));
    pill(g_wine ? "Proton / Wine" : "Windows", RGBA(140, 146, 158));

    // ---- what may be pressed
    St st = g_state.load();
    bool busy = st == St::Starting || st == St::Injecting || st == St::Running;
    bool updating = u.state == upd::State::Downloading || u.state == upd::State::Installing || u.state == upd::State::Restart;
    bool wait = u.state == upd::State::Checking && g_time - g_checkFrom < 6.f;     // a required update must be known before the start

    BlurCapture(dl);
    // ---- left: news
    const ImVec2 ca(lx, 222), cb(lx + disp.x - 3 * M - colW, disp.y - M);
    GlassPanel(dl, ca, cb, 18, 0.50f);
    const float tw = cb.x - ca.x - 44;
    std::string title = u.back ? "СТАБИЛЬНАЯ ВЕРСИЯ " + u.version : u.found ? (u.required ? "ОБЯЗАТЕЛЬНОЕ ОБНОВЛЕНИЕ " : "ДОСТУПНО ОБНОВЛЕНИЕ ") + u.version : "ЧТО НОВОГО В " + u.current;
    std::string text = u.back ? "Сейчас установлена версия из бета-канала. Можно вернуться на стабильную: настройки, конфиги и темы сохранятся." : u.found ? u.notes : g_notes;
    if (text.empty()) text = u.found ? "Новая версия ZenClient." : "Мод-меню открывается в игре на правый Shift.\nКаждый раздел, цвет и кнопка настраиваются во вкладке «Тема».";
    Tx(dl, F_Small, ImVec2(ca.x + 22, ca.y + 20), u.found ? Accent() : RGBA(130, 136, 148), title.c_str());
    const bool offer = u.found && !u.required;
    const float bottom = cb.y - (offer ? 112.f : 58.f);
    dl->PushClipRect(ImVec2(ca.x + 22, ca.y + 46), ImVec2(cb.x - 22, bottom), true);
    ImVec2 need = F_Body->CalcTextSizeA(F_Body->FontSize, FLT_MAX, tw, text.c_str());
    ImFont* nf = need.y > bottom - ca.y - 46 ? F_Small : F_Body;
    dl->AddText(nf, nf->FontSize, ImVec2(ca.x + 22, ca.y + 46), Fade(RGBA(214, 218, 226), e), text.c_str(), nullptr, tw);
    dl->PopClipRect();
    if (offer && SmallButton("##upd", (u.back ? "Вернуться на " + u.version : "Обновить до " + u.version).c_str(), ImVec2(ca.x + 22, cb.y - 100), ImVec2(tw, 40), !busy && !updating)) upd::Install();
    // files the start needs
    dl->AddLine(ImVec2(ca.x + 22, cb.y - 46), ImVec2(cb.x - 22, cb.y - 46), Fade(RGBA(255, 255, 255, 0.07f), e));
    float fx = ca.x + 22;
    auto file = [&](const char* label, bool ok) {
        ImVec2 c(fx + 6, cb.y - 23);
        if (ok) Check(dl, c, 5.5f, Fade(Accent(), e)); else Cross(dl, c, 4, Fade(RGBA(255, 104, 116), e), 1.6f);
        Tx(dl, F_Small, ImVec2(fx + 20, cb.y - 30), ok ? RGBA(150, 156, 168) : RGBA(255, 140, 150), label);
        fx += TS(F_Small, label).x + 44;
    };
    file("Granny Legacy.exe", g_exeOk);
    file("ZenClient.dll", g_dllOk);

    // ---- right, at the bottom: the list and the start button
    const float playH = 76, playY = disp.y - M - playH, listH = 50, listY = playY - 12 - listH;
    OptionsList(ImVec2(rx, listY), ImVec2(colW, listH), u, busy || updating);
    if (u.required) {
        // takes the place of the start button until the update is installed
        if (BigButton("upd", ("Обновить до " + u.version).c_str(), u.channel == upd::Beta ? "Обновления бета-канала обязательны" : "Без него игра не запустится", ImVec2(rx, playY), ImVec2(colW, playH), true, !busy && !updating)) upd::Install();
    } else if (BigButton("zen", "Играть", !g_exeOk ? "Нет Granny Legacy.exe" : !g_dllOk ? "Нет ZenClient.dll" : wait ? "Проверяю обновления…" : "Правый Shift — меню в игре", ImVec2(rx, playY), ImVec2(colW, playH), false, !busy && !updating && !wait && g_exeOk && g_dllOk)) StartGame();

    // ---- status above the list
    bool updFailed = u.found && u.state == upd::State::Failed && !busy;
    g_statusAnim = Approach(g_statusAnim, st != St::Idle || updFailed || updating ? 1.f : 0.f, 10.f);
    if (g_statusAnim > 0.01f) {
        std::string msg = updFailed ? u.error : updating ? UpdateProgress(u) : GetMsg();
        if (updFailed) st = St::Error;
        if (updating) st = St::Starting;
        g_alpha = e * g_statusAnim;
        ImU32 col = st == St::Error ? RGBA(255, 104, 116) : st == St::Running ? Accent() : RGBA(214, 218, 226);
        ImVec2 ts = F_Small->CalcTextSizeA(F_Small->FontSize, FLT_MAX, colW - 60, msg.c_str());
        float h = std::max(44.f, ts.y + 24), y = listY - 12 - h + (1 - g_statusAnim) * 8;
        GlassPanel(dl, ImVec2(rx, y), ImVec2(rx + colW, y + h), 13, 0.55f);
        ImVec2 c(rx + 24, y + h * 0.5f);
        if (st == St::Starting || st == St::Injecting) {
            for (int i = 0; i < 10; ++i) {
                float a = g_time * 6.f + i * IM_PI * 2 / 10;
                dl->AddCircleFilled(ImVec2(c.x + std::cos(a) * 7, c.y + std::sin(a) * 7), 1.7f, Fade(Accent(i / 10.f), g_alpha), 8);
            }
        } else {
            dl->AddCircleFilled(c, 9, Fade(Fade(col, 0.18f), g_alpha), 20);
            if (st == St::Running) Check(dl, c, 6, Fade(col, g_alpha)); else Cross(dl, c, 3.5f, Fade(col, g_alpha), 1.8f);
        }
        dl->AddText(F_Small, F_Small->FontSize, ImVec2(rx + 46, y + (h - ts.y) * 0.5f), Fade(col, g_alpha), msg.c_str(), nullptr, colW - 60);
        g_alpha = e;
    }
    ImGui::End();
    ImGui::PopStyleColor();
}

void BuildFonts() {
    ImGuiIO& io = ImGui::GetIO();
    static const ImWchar ranges[] = {0x0020, 0x00FF, 0x0400, 0x052F, 0x2000, 0x206F, 0x2190, 0x21FF, 0};
    ImFontConfig cfg; cfg.OversampleH = 2; cfg.OversampleV = 2;
    std::string fd = Utf8(g_dir) + "ZenClient\\fonts\\";
    auto load = [&](const char* name, float px) -> ImFont* {
        std::string p = fd + name;
        wchar_t wp[1024] = {};
        MultiByteToWideChar(CP_UTF8, 0, p.c_str(), -1, wp, 1023);
        if (GetFileAttributesW(wp) == INVALID_FILE_ATTRIBUTES) return nullptr;
        return io.Fonts->AddFontFromFileTTF(p.c_str(), px, &cfg, ranges);
    };
    F_Body = load("Inter-Medium.ttf", 15.5f);
    g_fontsOk = F_Body != nullptr;
    if (!F_Body) F_Body = io.Fonts->AddFontDefault();
    F_Small = load("Inter-Medium.ttf", 13.f); if (!F_Small) F_Small = F_Body;
    F_Semi = load("Inter-SemiBold.ttf", 16.f); if (!F_Semi) F_Semi = F_Body;
    F_Item = load("Inter-SemiBold.ttf", 14.f); if (!F_Item) F_Item = F_Body;
    F_Title = load("Inter-SemiBold.ttf", 22.f); if (!F_Title) F_Title = F_Semi;
    F_Huge = load("Inter-Bold.ttf", 50.f); if (!F_Huge) F_Huge = F_Title;
    io.FontDefault = F_Body;
}

// Dev-only automation (only when ZenClient\dev\ exists): dev\launcher.txt = "shot <sec>" / "zen <sec>" / "update <sec>" / "list <sec>" / "beta <sec>" / "stable <sec>".
float g_devShotAt = -1.f, g_devLaunchAt = -1.f, g_devUpdateAt = -1.f, g_devListAt = -1.f, g_devChannelAt[2] = {-1.f, -1.f}; bool g_devLoaded = false;
void SaveShot();
void DevTick() {
    if (!g_devLoaded) {
        g_devLoaded = true;
        FILE* f = _wfopen((g_dir + L"ZenClient\\dev\\launcher.txt").c_str(), L"r");
        if (f) {
            char line[64]; float t;
            while (fgets(line, sizeof line, f)) {
                if (sscanf(line, "shot %f", &t) == 1) g_devShotAt = t;
                if (sscanf(line, "update %f", &t) == 1) g_devUpdateAt = t;
                if (sscanf(line, "zen %f", &t) == 1) g_devLaunchAt = t;
                if (sscanf(line, "list %f", &t) == 1) g_devListAt = t;
                if (sscanf(line, "stable %f", &t) == 1) g_devChannelAt[0] = t;
                if (sscanf(line, "beta %f", &t) == 1) g_devChannelAt[1] = t;
            }
            fclose(f);
        }
    }
    if (g_devUpdateAt > 0 && g_time >= g_devUpdateAt) { g_devUpdateAt = -1; upd::Install(); }
    if (g_devListAt > 0 && g_time >= g_devListAt) { g_devListAt = -1; g_openList = true; }
    for (int i = 0; i < 2; ++i) if (g_devChannelAt[i] > 0 && g_time >= g_devChannelAt[i]) { g_devChannelAt[i] = -1; PickChannel(i); }
    if (g_devLaunchAt > 0 && g_time >= g_devLaunchAt) { g_devLaunchAt = -1; StartGame(); }
}
void SaveShot() {
    ID3D11Texture2D* bb = nullptr;
    g_sc->GetBuffer(0, IID_PPV_ARGS(&bb));
    if (!bb) return;
    D3D11_TEXTURE2D_DESC td; bb->GetDesc(&td);
    D3D11_TEXTURE2D_DESC sd = td; sd.Usage = D3D11_USAGE_STAGING; sd.BindFlags = 0; sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ; sd.MiscFlags = 0;
    ID3D11Texture2D* st = nullptr;
    if (SUCCEEDED(g_dev->CreateTexture2D(&sd, nullptr, &st))) {
        g_ctx->CopyResource(st, bb);
        D3D11_MAPPED_SUBRESOURCE ms;
        if (SUCCEEDED(g_ctx->Map(st, 0, D3D11_MAP_READ, 0, &ms))) {
            FILE* f = _wfopen((g_dir + L"ZenClient\\dev\\launcher.bmp").c_str(), L"wb");
            if (f) {
                int w = td.Width, h = td.Height, row = w * 3, pad = (4 - row % 4) % 4;
                BITMAPFILEHEADER fh{}; BITMAPINFOHEADER ih{};
                fh.bfType = 0x4D42; fh.bfOffBits = sizeof fh + sizeof ih; fh.bfSize = fh.bfOffBits + (row + pad) * h;
                ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = h; ih.biPlanes = 1; ih.biBitCount = 24;
                fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f);
                std::string buf(row + pad, '\0');
                for (int y = h - 1; y >= 0; --y) {
                    const unsigned char* src = (const unsigned char*)ms.pData + (size_t)y * ms.RowPitch;
                    for (int x = 0; x < w; ++x) { buf[x * 3] = src[x * 4 + 2]; buf[x * 3 + 1] = src[x * 4 + 1]; buf[x * 3 + 2] = src[x * 4]; }
                    fwrite(buf.data(), 1, buf.size(), f);
                }
                fclose(f);
            }
            g_ctx->Unmap(st, 0);
        }
        st->Release();
    }
    bb->Release();
}

int RunHeadless(bool zen) {
    if (!Launch(zen)) { MessageBoxW(nullptr, std::wstring(L"ZenClient: ошибка запуска").c_str(), L"ZenClient", MB_ICONERROR); return 1; }
    WaitForSingleObject(g_proc, INFINITE);
    DWORD code = 0; GetExitCodeProcess(g_proc, &code);
    return (int)code;
}

} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    g_dir = Dir();
    // command line: --zen / --vanilla skip the GUI; other arguments are passed to the game
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int mode = 0;
    DWORD waitPid = 0;
    for (int i = 1; argv && i < argc; ++i) {
        if (_wcsicmp(argv[i], L"--zen") == 0) mode = 1;
        else if (_wcsicmp(argv[i], L"--vanilla") == 0) mode = 2;
        else if (_wcsicmp(argv[i], L"--updated") == 0 && i + 1 < argc) waitPid = wcstoul(argv[++i], nullptr, 10);
        else { g_extraArgs += L" \""; g_extraArgs += argv[i]; g_extraArgs += L"\""; }
    }
    if (argv) LocalFree(argv);
    if (mode == 2) return RunHeadless(false);
    upd::Recover(g_dir);
    upd::Start(g_dir, waitPid);
    if (mode == 1) {
        // the window is only needed when there is a required update to install
        for (int i = 0; i < 100 && upd::Get().state == upd::State::Checking; ++i) Sleep(50);
        if (!upd::Get().required) return RunHeadless(true);
    }

    g_exeOk = Exists(g_dir + L"Granny Legacy.exe");
    g_dllOk = Exists(g_dir + L"ZenClient\\ZenClient.dll");
    g_wine = IsWine();
    LoadAccent();
    LoadNotes();

    WNDCLASSEXW wc{sizeof wc};
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = L"ZenClientLauncher";
    RegisterClassExW(&wc);
    int sx = (GetSystemMetrics(SM_CXSCREEN) - W) / 2, sy = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"ZenClient Launcher", WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU,
                             sx, sy, W, H, nullptr, nullptr, inst, nullptr);
    if (!CreateDevice(g_hwnd)) {
        // no D3D11 available: fall back to the plain behaviour (start with ZenClient)
        return RunHeadless(true);
    }
    ShowWindow(g_hwnd, SW_SHOWDEFAULT);
    UpdateWindow(g_hwnd);
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_dev, g_ctx);
    BuildFonts();

    LARGE_INTEGER f, last, now;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&last);
    bool done = false, hidden = false;
    while (!done) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;
        if (upd::Get().state == upd::State::Restart) { StartNewLauncher(); break; }
        // While the game runs the launcher stays hidden (Steam keeps tracking it) and exits with the game.
        if (g_state == St::Running) {
            if (g_hideTimer < 0) g_hideTimer = 1.6f;
            if (hidden) {
                if (WaitForSingleObject(g_proc, 100) == WAIT_OBJECT_0) break;
                continue;
            }
        }
        QueryPerformanceCounter(&now);
        g_dt = std::clamp((float)(now.QuadPart - last.QuadPart) / (float)f.QuadPart, 1e-4f, 0.1f);
        last = now;
        g_time += g_dt;
        if (g_hideTimer > 0 && (g_hideTimer -= g_dt) <= 0) { ShowWindow(g_hwnd, SW_HIDE); hidden = true; continue; }
        if (IsIconic(g_hwnd)) { Sleep(30); continue; }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        RECT rc{};
        GetClientRect(g_hwnd, &rc);
        BlurPrepare(g_dev, g_ctx, rc.right, rc.bottom, DXGI_FORMAT_R8G8B8A8_UNORM);
        BlurSettings(0.62f, 1.25f);
        DrawUi();
        DevTick();
        ImGui::Render();
        const float clear[4] = {0.035f, 0.04f, 0.05f, 1.f};
        g_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
        g_ctx->ClearRenderTargetView(g_rtv, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        if (g_devShotAt > 0 && g_time >= g_devShotAt) { g_devShotAt = -1; SaveShot(); }
        g_sc->Present(1, 0);
    }
    ShowWindow(g_hwnd, SW_HIDE);
    while (upd::Swapping()) Sleep(20);      // closed in the middle of the replacement: let it finish
    int code = 0;
    if (g_proc) { DWORD c = 0; GetExitCodeProcess(g_proc, &c); code = (int)c; }
    BlurShutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (g_rtv) g_rtv->Release();
    if (g_sc) g_sc->Release();
    if (g_ctx) g_ctx->Release();
    if (g_dev) g_dev->Release();
    DestroyWindow(g_hwnd);
    return code;
}
