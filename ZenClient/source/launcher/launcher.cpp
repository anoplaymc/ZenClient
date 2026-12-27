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
#include <commdlg.h>
#include <wincodec.h>
#include <vector>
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
int W = 900, H = 540;              // changed by the look
const int TITLE_H = 54;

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
        if (p.y >= 0 && p.y < TITLE_H && p.x < W - 150) return HTCAPTION;  // drag by the title bar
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
ImU32 Ink(ImU32 c);                // the greys of the texts in the colour the user has chosen (look.inl)
void Tx(ImDrawList* dl, ImFont* f, ImVec2 p, ImU32 c, const char* t) { dl->AddText(f, f->FontSize, p, Fade(Ink(c), g_alpha), t); }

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

#include "look.inl"

ImU32 Ink(ImU32 c) {
    if (!g_look.ownText) return c;
    const int r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255, hi = std::max({r, g, b}), lo = std::min({r, g, b});
    if (hi - lo > 22 || lo < 60 || lo > 249) return c;           // accents, warnings and texts on the accent stay
    return Col(g_look.text, std::min(1.f, 0.25f + 0.75f * hi / 240.f) * (c >> 24) / 255.f);
}
void Bolt(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    dl->AddTriangleFilled(ImVec2(c.x + r * 0.35f, c.y - r * 1.2f), ImVec2(c.x - r * 0.75f, c.y + r * 0.2f), ImVec2(c.x + r * 0.15f, c.y + r * 0.2f), col);
    dl->AddTriangleFilled(ImVec2(c.x - r * 0.35f, c.y + r * 1.2f), ImVec2(c.x + r * 0.75f, c.y - r * 0.2f), ImVec2(c.x - r * 0.15f, c.y - r * 0.2f), col);
}
void Door(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    dl->AddRect(ImVec2(c.x - r * 0.7f, c.y - r * 1.1f), ImVec2(c.x + r * 0.7f, c.y + r * 1.1f), col, 2, 0, 2.f);
    dl->AddCircleFilled(ImVec2(c.x + r * 0.3f, c.y + r * 0.1f), 1.8f, col, 10);
}
void Arrows(ImDrawList* dl, ImVec2 c, float r, ImU32 col) {
    for (float d : {-0.55f, 0.35f}) {
        dl->PathLineTo(ImVec2(c.x + (d - 0.25f) * r, c.y - r * 0.8f)); dl->PathLineTo(ImVec2(c.x + (d + 0.5f) * r, c.y)); dl->PathLineTo(ImVec2(c.x + (d - 0.25f) * r, c.y + r * 0.8f));
        dl->PathStroke(col, 0, 2.4f);
    }
}

// Frosted panel over whatever has been drawn so far (BlurCapture must have been called on this list).
void GlassPanel(ImDrawList* dl, ImVec2 a, ImVec2 b, float R, float density) {
    R *= g_look.radius / 18.f;
    density = std::clamp(density * g_look.density * 2.f, 0.f, 1.f);
    if (g_look.glass) BlurRect(dl, a, b, R, g_alpha);
    dl->AddRectFilled(a, b, Fade(Col(g_look.panel, !g_look.glass ? density : BlurReady() ? density : 0.94f), g_alpha), R);
    if (g_look.border > 0.05f) dl->AddRect(a, b, Fade(g_look.borderAccent ? Accent(g_look.borderA) : RGBA(255, 255, 255, g_look.borderA), g_alpha), R, 0, g_look.border);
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
    const Look& l = g_look;
    const int kind = l.button;
    const float beat = l.btnPulse && enabled ? 0.5f + 0.5f * std::sin(g_time * 2.6f) : 0.f;
    float sh = pr * 2.f, R = std::min(l.btnOwnRadius ? l.btnRadius : 16.f * l.radius / 18.f, size.y * 0.5f), al = g_alpha * (0.45f + 0.55f * en);
    ImVec2 a(p.x + sh, p.y + sh), b(p.x + size.x - sh, p.y + size.y - sh);
    if (kind != 5 && l.btnGlow > 0.01f) for (int i = 5; i >= 1; --i) {
        float g = i * (2.f + 2.5f * ht + 1.6f * beat + (kind == 4 ? 1.2f : 0.f));
        dl->AddRectFilled(ImVec2(a.x - g, a.y - g + 4), ImVec2(b.x + g, b.y + g + 4), Fade(Accent((0.035f + 0.03f * ht + 0.025f * beat) * l.btnGlow), al * en), R + g);
    }
    ImU32 tc = OnAccent();
    if (kind == 2 || kind == 4) {
        dl->AddRectFilled(a, b, Fade(RGBA(12, 14, 18, 0.55f), al), R);
        dl->AddRectFilled(a, b, Fade(Accent(0.10f + 0.12f * ht + 0.06f * beat), al), R);
        if (kind == 4) for (int i = 3; i >= 1; --i) dl->AddRect(ImVec2(a.x - i, a.y - i), ImVec2(b.x + i, b.y + i), Fade(Accent(0.22f), al), R + i, 0, 1.5f);
        dl->AddRect(a, b, Fade(kind == 4 ? AccentMix(0.45f) : Accent(), al), R, 0, 2.f);
        tc = AccentMix(0.55f);
    } else if (kind == 3) {
        if (l.glass) BlurRect(dl, a, b, R, al);
        dl->AddRectFilled(a, b, Fade(RGBA(255, 255, 255, 0.09f + 0.06f * ht), al), R);
        dl->AddRectFilled(a, b, Fade(Accent(0.16f + 0.10f * ht), al), R);
        dl->AddRect(a, b, Fade(RGBA(255, 255, 255, 0.28f), al), R, 0, 1.2f);
        tc = RGBA(255, 255, 255);
    } else {
        int v0 = dl->VtxBuffer.Size;
        dl->AddRectFilled(a, b, Fade(AccentMix(0.10f * ht), al), R);
        if (kind == 1) {
            ImU32 to = l.ownBtn2 ? Col(l.btn2) : Lerp(Accent(), ImGui::ColorConvertFloat4ToU32(ImVec4(g_accent[2], g_accent[0], g_accent[1], 1)), 0.45f);
            ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, a, b, AccentMix(0.10f * ht), to);
        } else if (kind == 0) dl->AddRectFilled(ImVec2(a.x + 2, a.y + 1), ImVec2(b.x - 2, (a.y + b.y) * 0.5f), Fade(RGBA(255, 255, 255, 0.09f + 0.05f * ht), al), R, ImDrawFlags_RoundCornersTop);
    }
    if (l.btnShine && enabled) {                 // a light runs over it now and then
        const float k = std::fmod(g_time * 0.45f, 1.8f), x = a.x - 60 + (b.x - a.x + 120) * k;
        if (k < 1) {
            dl->PushClipRect(ImVec2(a.x + R * 0.3f, a.y + 1), ImVec2(b.x - R * 0.3f, b.y - 1), true);
            for (int i = 0; i < 8; ++i) { const float d = (i - 3.5f) * 5; dl->AddQuadFilled(ImVec2(x + d + 14, a.y), ImVec2(x + d + 19, a.y), ImVec2(x + d - 9, b.y), ImVec2(x + d - 14, b.y), Fade(RGBA(255, 255, 255, 0.20f * (1 - std::fabs(i - 3.5f) / 4.f)), al)); }
            dl->PopClipRect();
        }
    }
    const bool subOn = l.btnSub || update || !enabled, icon = update || l.icon != 4;      // why it cannot be pressed is always told
    const float room = size.x - (icon ? 74.f : 26.f) - 16;
    auto fit = [&](ImFont* f, const char* s) { return std::min(1.f, room / std::max(1.f, TS(f, s).x)); };
    const float k1 = fit(F_Title, title), k2 = fit(F_Small, sub);
    float x = a.x + (icon ? 74.f : 26.f);
    if (l.btnCenter) x += std::max(0.f, (room - std::max(TS(F_Title, title).x * k1, subOn ? TS(F_Small, sub).x * k2 : 0.f)) * 0.5f - (icon ? 16.f : 5.f));
    const float mid = (a.y + b.y) * 0.5f, y = subOn ? mid - 23 : mid - F_Title->FontSize * 0.5f - 1;
    if (icon) {
        ImVec2 ic(l.btnCenter ? x - 34 : a.x + 40, mid);
        dl->AddCircleFilled(ic, 20, Fade(RGBA(0, 0, 0, 0.14f), al), 32);
        const ImU32 c = Fade(tc, al);
        const ImVec2 q(ic.x + ht * 2, ic.y);
        if (update) Download(dl, ic, 8, c); else if (l.icon == 1) Bolt(dl, q, 9, c); else if (l.icon == 2) Door(dl, q, 9, c); else if (l.icon == 3) Arrows(dl, q, 9, c); else Play(dl, ImVec2(q.x + 1, q.y), 8, c);
    }
    dl->AddText(F_Title, F_Title->FontSize * k1, ImVec2(x, y), Fade(tc, al), title);
    if (subOn) dl->AddText(F_Small, F_Small->FontSize * k2, ImVec2(x, y + 29), Fade(tc, al * 0.75f), sub);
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
    dl->AddText(F_Item, F_Item->FontSize, ImVec2(x + 22, p.y + (size.y - ts.y) * 0.5f), Fade(Ink(RGBA(240, 242, 246)), al), title);
    return pressed;
}

bool TitleButton(const char* id, ImVec2 p, ImVec2 s, bool close) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    bool c = ImGui::InvisibleButton(id, s);
    float ht = Anim(ImGui::GetID(id), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
    if (ht > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + s.x, p.y + s.y), close ? RGBA(232, 72, 85, ht) : Soft(0.08f * ht), 8.f);
    ImVec2 c0(p.x + s.x * 0.5f, p.y + s.y * 0.5f);
    ImU32 col = close && ht > 0.5f ? RGBA(255, 255, 255) : Ink(Lerp(RGBA(160, 166, 178), RGBA(245, 245, 245), ht));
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

const char* const kChannelName[] = {"Стабильный", "Бета-тест", "Классика"};
const char* const kChannelText[] = {"Проверенные версии", "Ранний доступ, обновления обязательны", "Старый ZenClient 1.0"};
ImU32 ChannelColor(int ch) { return ch == upd::Classic ? RGBA(150, 156, 168) : ch == upd::Beta ? RGBA(255, 176, 66) : RGBA(52, 211, 120); }

// One channel in the list.
bool ListItem(const char* id, const char* title, const char* text, ImU32 dot, bool selected, bool enabled) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(), size(ImGui::GetContentRegionAvail().x, 46.f);
    bool pressed = ImGui::InvisibleButton(id, size) && enabled;
    float ht = Anim(ImGui::GetID(id), ImGui::IsItemHovered() && enabled ? 1.f : 0.f, 18.f), al = g_alpha * (enabled ? 1.f : 0.4f);
    ImVec2 b(p.x + size.x, p.y + size.y);
    if (selected) dl->AddRectFilled(p, b, Fade(Accent(0.14f), al), 9);
    if (ht > 0.01f) dl->AddRectFilled(p, b, Fade(Soft(0.07f * ht), al), 9);
    float cy = p.y + 16;
    dl->AddCircleFilled(ImVec2(p.x + 16, cy), 4.f, Fade(dot, al), 16);
    dl->AddText(F_Item, F_Item->FontSize, ImVec2(p.x + 32, cy - F_Item->FontSize * 0.5f), Fade(Ink(RGBA(236, 238, 242)), al), title);
    dl->AddText(F_Small, F_Small->FontSize, ImVec2(p.x + 32, p.y + 26), Fade(Ink(RGBA(150, 156, 168)), al), text);
    if (selected) Check(dl, ImVec2(b.x - 18, p.y + size.y * 0.5f), 6, Fade(Accent(), al));
    return pressed;
}

// The list above the start button: the channels of updates. Opens upwards. The chosen one again = check again.
void ChannelList(ImVec2 p, ImVec2 size, const upd::Info& u, bool locked) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    bool was = ImGui::IsPopupOpen("##list");
    if (ImGui::InvisibleButton("##listbtn", size)) g_openList = true;
    float ht = Anim(ImGui::GetID("##listbtn"), ImGui::IsItemHovered() || was ? 1.f : 0.f), open = Anim(ImGui::GetID("##listopen"), was ? 1.f : 0.f, 18.f);
    ImVec2 b(p.x + size.x, p.y + size.y);
    GlassPanel(dl, p, b, 13, 0.55f);
    if (ht > 0.01f) { dl->AddRectFilled(p, b, Fade(Soft(0.05f * ht), g_alpha), 13); dl->AddRect(p, b, Fade(Accent(0.55f * ht), g_alpha), 13, 0, 1.2f); }
    dl->AddCircleFilled(ImVec2(p.x + 20, p.y + size.y * 0.5f), 4.5f, Fade(ChannelColor(u.channel), g_alpha), 16);
    Tx(dl, F_Small, ImVec2(p.x + 36, p.y + 8), RGBA(130, 136, 148), "Канал обновлений");
    Tx(dl, F_Item, ImVec2(p.x + 36, p.y + 24), RGBA(236, 238, 242), kChannelName[u.channel]);
    float d = 1.f - 2.f * open;                   // the arrow turns over
    ImVec2 c(b.x - 22, p.y + size.y * 0.5f);
    dl->PathLineTo(ImVec2(c.x - 5, c.y + 2.5f * d)); dl->PathLineTo(ImVec2(c.x, c.y - 2.5f * d)); dl->PathLineTo(ImVec2(c.x + 5, c.y + 2.5f * d));
    dl->PathStroke(Fade(Ink(RGBA(200, 205, 214)), g_alpha), 0, 1.8f);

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
        for (int i = 0; i < 3; ++i) {
            ImGui::PushID(i);
            if (ListItem("##ch", kChannelName[i], kChannelText[i], ChannelColor(i), u.channel == i, !locked)) { PickChannel(i); ImGui::CloseCurrentPopup(); }
            ImGui::PopID();
        }
        g_alpha = keep;
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

void DrawUi() {
    ImDrawList* bg = ImGui::GetBackgroundDrawList();
    ImVec2 disp = ImGui::GetIO().DisplaySize;
    g_intro = g_look.intro == 2 ? 1.f : Approach(g_intro, 1.f, 5.f);
    float e = EaseOut(g_intro);
    if (g_look.rainbow) ApplyAccent();
    const upd::Info u = upd::Get();
    DrawBackground(bg, disp, e);
    if (g_lookDirty > 0 && (g_lookDirty -= g_dt) <= 0) SaveLook();

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(disp);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    ImGui::Begin("##launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    g_alpha = e;
    const float M = 36, colW = std::min(g_look.colW, disp.x - 3 * M - 430), slide = g_look.intro == 0 ? (1 - e) * 24 : 0.f, lx = M - slide;
    const float rx = g_look.left ? lx : disp.x - M - colW + slide;                  // the column with the button
    const float nx = g_look.left ? M * 2 + colW + slide : lx;                         // the card

    // ---- title bar
    const std::string head = u.state == upd::State::Checking ? "Проверяю обновления…" : u.move ? "Можно установить версию " + u.version : u.back ? "Доступна стабильная версия" : u.found ? "Есть обновление " + u.version : u.state == upd::State::Latest ? "Последняя версия" : u.error;
    dl->AddCircleFilled(ImVec2(M + 5, 27), 4.f + 3.f * (0.5f + 0.5f * std::sin(g_time * 3.f)), Fade(ChannelColor(u.channel), e * 0.2f), 20);
    dl->AddCircleFilled(ImVec2(M + 5, 27), 4.f, Fade(ChannelColor(u.channel), e), 20);
    Tx(dl, F_Small, ImVec2(M + 20, 19), RGBA(150, 156, 168), head.c_str());
    {
        // the look of the launcher
        ImVec2 p(disp.x - 140, 12);
        ImGui::SetCursorScreenPos(p);
        if (ImGui::InvisibleButton("##lookbtn", ImVec2(38, 30))) g_lookOpen = !g_lookOpen;
        float ht = Anim(ImGui::GetID("##lookbtn"), ImGui::IsItemHovered() || g_lookOpen ? 1.f : 0.f, 16.f);
        if (ht > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + 38, p.y + 30), Soft(0.08f * ht), 8.f);
        ImU32 c = Lerp(Ink(RGBA(160, 166, 178)), Accent(), ht);
        for (int i = 0; i < 3; ++i) {
            float y = p.y + 9 + i * 6, k = p.x + (i == 1 ? 23.f : 15.f);
            dl->AddLine(ImVec2(p.x + 12, y), ImVec2(p.x + 27, y), c, 1.5f);
            dl->AddCircleFilled(ImVec2(k, y), 2.6f, c, 12);
        }
    }
    if (TitleButton("##min", ImVec2(disp.x - 96, 12), ImVec2(38, 30), false)) ShowWindow(g_hwnd, SW_MINIMIZE);
    if (TitleButton("##close", ImVec2(disp.x - 52, 12), ImVec2(38, 30), true)) PostMessageW(g_hwnd, WM_CLOSE, 0, 0);

    // ---- name, version, channel
    auto place = [&](float w) { return g_look.head == 0 ? lx : g_look.head == 1 ? (disp.x - w) * 0.5f : disp.x - M - w + slide; };
    if (g_look.tagShow) Tx(dl, F_Small, ImVec2(place(TS(F_Small, g_look.tag.c_str()).x), 84), Accent(), g_look.tag.c_str());
    {
        const char *t1 = g_look.title1.c_str(), *t2 = g_look.title2.c_str();
        const float w1 = TS(F_Huge, t1).x, all = w1 + TS(F_Huge, t2).x, k = std::min(g_look.titleSize, (disp.x - 2 * M) / std::max(1.f, all)), fs = F_Huge->FontSize * k, y = 102 + F_Huge->FontSize * (1 - k) * 0.6f, x = place(all * k) - 2;
        if (g_look.titleFx == 3) for (int i = 0; i < 12; ++i) {
            const float an = i * IM_PI / 6, d = i & 1 ? 2.f : 4.5f;
            const ImVec2 o(std::cos(an) * d, std::sin(an) * d);
            dl->AddText(F_Huge, fs, ImVec2(x + o.x, y + o.y), Fade(Accent(0.10f), e), t1);
            dl->AddText(F_Huge, fs, ImVec2(x + w1 * k + o.x, y + o.y), Fade(Accent(0.10f), e), t2);
        }
        const int v0 = dl->VtxBuffer.Size;
        dl->AddText(F_Huge, fs, ImVec2(x, y), Fade(Ink(RGBA(240, 242, 246)), e), t1);
        const int v1 = dl->VtxBuffer.Size;
        dl->AddText(F_Huge, fs, ImVec2(x + w1 * k, y), Fade(Accent(), e), t2);
        if (g_look.titleFx == 1) ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v1, dl->VtxBuffer.Size, ImVec2(x + w1 * k, y), ImVec2(x + all * k, y + fs), Accent(), g_look.ownBtn2 ? Col(g_look.btn2) : Lerp(AccentMix(0.35f), ImGui::ColorConvertFloat4ToU32(ImVec4(g_accent[2], g_accent[0], g_accent[1], 1)), 0.55f));
        if (g_look.titleFx == 2) for (int v = v0; v < dl->VtxBuffer.Size; ++v) {
            ImDrawVert& q = dl->VtxBuffer[v];
            float c[3];
            ImGui::ColorConvertHSVtoRGB(std::fmod((q.pos.x - x) / std::max(200.f, all * k) * 0.8f + g_time * 0.08f, 1.f), 0.55f, 1.f, c[0], c[1], c[2]);
            q.col = (Col(c) & ~IM_COL32_A_MASK) | (q.col & IM_COL32_A_MASK);
        }
    }
    if (g_look.pills) {
        std::vector<std::pair<std::string, ImU32>> list;
        if (g_look.pillVer) list.push_back({"Версия " + u.current, RGBA(200, 205, 214)});
        if (g_look.pillChan) list.push_back({kChannelName[u.channel], LightLook() ? Lerp(ChannelColor(u.channel), RGBA(0, 0, 0), 0.38f) : ChannelColor(u.channel)});
        if (g_look.pillSys) list.push_back({g_wine ? "Proton / Wine" : "Windows", RGBA(140, 146, 158)});
        if (g_look.pillTime) {
            SYSTEMTIME st;
            GetLocalTime(&st);
            char b[32];
            snprintf(b, sizeof b, "%02d:%02d · %02d.%02d", st.wHour, st.wMinute, st.wDay, st.wMonth);
            list.push_back({b, RGBA(200, 205, 214)});
        }
        float w = -8;
        for (auto& [s, c] : list) w += TS(F_Small, s.c_str()).x + 30;
        float px = place(w);
        for (auto& [s, c0] : list) {
            const ImU32 c = Ink(c0);
            ImVec2 ts = TS(F_Small, s.c_str());
            dl->AddRectFilled(ImVec2(px, 172), ImVec2(px + ts.x + 22, 196), Fade(Fade(c, 0.13f), e), 12);
            dl->AddRect(ImVec2(px, 172), ImVec2(px + ts.x + 22, 196), Fade(Fade(c, 0.32f), e), 12);
            Tx(dl, F_Small, ImVec2(px + 11, 184 - ts.y * 0.5f), c0, s.c_str());
            px += ts.x + 30;
        }
    }
    // ---- what may be pressed
    St st = g_state.load();
    bool busy = st == St::Starting || st == St::Injecting || st == St::Running;
    bool updating = u.state == upd::State::Downloading || u.state == upd::State::Installing || u.state == upd::State::Restart;
    bool wait = u.state == upd::State::Checking && g_time - g_checkFrom < 6.f;     // a required update must be known before the start

    BlurCapture(dl);
    // ---- the card: news or the settings of the look
    const ImVec2 ca(nx, 222), cb(nx + disp.x - 3 * M - colW, disp.y - M);
    if (g_look.news || g_lookOpen || u.found) GlassPanel(dl, ca, cb, 18, 0.50f);
    if (g_lookOpen) LookPanel(ca, cb);
    else if (g_look.news || u.found) {
    const float tw = cb.x - ca.x - 44;
    std::string title = u.move ? "ПЕРЕХОД НА ВЕРСИЮ " + u.version : u.back ? "СТАБИЛЬНАЯ ВЕРСИЯ " + u.version : u.found ? (u.required ? "ОБЯЗАТЕЛЬНОЕ ОБНОВЛЕНИЕ " : "ДОСТУПНО ОБНОВЛЕНИЕ ") + u.version : !g_look.note.empty() ? "ЗАМЕТКА" : "ЧТО НОВОГО В " + u.current;
    std::string text = u.move ? "Установится старый ZenClient со своим лаунчером и меню. Нынешние настройки останутся и вернутся, когда вы снова перейдёте на стабильный канал или бету. Конфиги и темы не удаляются.\n\nЧтобы остаться на этой версии, выберите другой канал в списке." : u.back ? "Сейчас установлена версия из бета-канала. Можно вернуться на стабильную: настройки, конфиги и темы сохранятся." : u.found ? u.notes : !g_look.note.empty() ? g_look.note : g_notes;
    if (text.empty()) text = u.found ? "Новая версия ZenClient." : "Мод-меню открывается в игре на правый Shift.\nКаждый раздел, цвет и кнопка настраиваются во вкладке «Тема».";
    Tx(dl, F_Small, ImVec2(ca.x + 22, ca.y + 20), u.found ? Accent() : RGBA(130, 136, 148), title.c_str());
    const bool offer = u.found && !u.required;
    const float bottom = cb.y - (offer ? 112.f : 58.f);
    dl->PushClipRect(ImVec2(ca.x + 22, ca.y + 46), ImVec2(cb.x - 22, bottom), true);
    ImVec2 need = F_Body->CalcTextSizeA(F_Body->FontSize, FLT_MAX, tw, text.c_str());
    ImFont* nf = need.y > bottom - ca.y - 46 ? F_Small : F_Body;
    dl->AddText(nf, nf->FontSize, ImVec2(ca.x + 22, ca.y + 46), Fade(Ink(RGBA(214, 218, 226)), e), text.c_str(), nullptr, tw);
    dl->PopClipRect();
    if (offer && SmallButton("##upd", (u.back ? "Вернуться на " + u.version : "Обновить до " + u.version).c_str(), ImVec2(ca.x + 22, cb.y - 100), ImVec2(tw, 40), !busy && !updating)) upd::Install();
    // files the start needs
    dl->AddLine(ImVec2(ca.x + 22, cb.y - 46), ImVec2(cb.x - 22, cb.y - 46), Fade(Soft(0.07f), e));
    float fx = ca.x + 22;
    auto file = [&](const char* label, bool ok) {
        ImVec2 c(fx + 6, cb.y - 23);
        if (ok) Check(dl, c, 5.5f, Fade(Accent(), e)); else Cross(dl, c, 4, Fade(RGBA(255, 104, 116), e), 1.6f);
        Tx(dl, F_Small, ImVec2(fx + 20, cb.y - 30), ok ? RGBA(150, 156, 168) : RGBA(255, 140, 150), label);
        fx += TS(F_Small, label).x + 44;
    };
    file("Granny Legacy.exe", g_exeOk);
    file("ZenClient.dll", g_dllOk);
    }

    // ---- at the bottom: the list and the start button
    const float playH = g_look.btnH, playY = disp.y - M - playH, listH = 50, listY = playY - 12 - listH;
    ChannelList(ImVec2(rx, listY), ImVec2(colW, listH), u, busy || updating);
    if (u.required) {
        // takes the place of the start button until the update is installed
        if (BigButton("upd", ((u.move ? "Перейти на " : "Обновить до ") + u.version).c_str(), u.move ? "Старый лаунчер и старое меню" : u.channel == upd::Beta ? "Обновления бета-канала обязательны" : "Без него игра не запустится", ImVec2(rx, playY), ImVec2(colW, playH), true, !busy && !updating)) upd::Install();
    } else if (BigButton("zen", g_look.play.empty() ? "Играть" : g_look.play.c_str(), !g_exeOk ? "Нет Granny Legacy.exe" : !g_dllOk ? "Нет ZenClient.dll" : wait ? "Проверяю обновления…" : g_look.sub.empty() ? "Правый Shift — меню в игре" : g_look.sub.c_str(), ImVec2(rx, playY), ImVec2(colW, playH), false, !busy && !updating && !wait && g_exeOk && g_dllOk)) StartGame();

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
        dl->AddText(F_Small, F_Small->FontSize, ImVec2(rx + 46, y + (h - ts.y) * 0.5f), Fade(Ink(col), g_alpha), msg.c_str(), nullptr, colW - 60);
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
    const FontDef& fd2 = kFonts[g_look.font];
    wchar_t win[MAX_PATH] = {};
    GetWindowsDirectoryW(win, MAX_PATH);
    auto pick = [&](const char* own, const char* sys, float px) -> ImFont* {     // a font of Windows, or ours when it is missing
        if (*sys) {
            const std::wstring p = std::wstring(win) + L"\\Fonts\\" + Wide(sys);
            if (Exists(p)) if (ImFont* f = io.Fonts->AddFontFromFileTTF(Utf8(p).c_str(), px, &cfg, ranges)) return f;
        }
        return load(own, px);
    };
    F_Body = pick("Inter-Medium.ttf", fd2.body, 15.5f);
    g_fontsOk = F_Body != nullptr;
    if (!F_Body) F_Body = io.Fonts->AddFontDefault();
    F_Small = pick("Inter-Medium.ttf", fd2.body, 13.f); if (!F_Small) F_Small = F_Body;
    F_Semi = pick("Inter-SemiBold.ttf", fd2.semi, 16.f); if (!F_Semi) F_Semi = F_Body;
    F_Item = pick("Inter-SemiBold.ttf", fd2.semi, 14.f); if (!F_Item) F_Item = F_Body;
    F_Title = pick("Inter-SemiBold.ttf", fd2.semi, 22.f); if (!F_Title) F_Title = F_Semi;
    F_Huge = pick("Inter-Bold.ttf", fd2.bold, 50.f); if (!F_Huge) F_Huge = F_Title;
    io.FontDefault = F_Body;
}

// Between two frames: the size of the window and the font follow the look.
void FollowLook() {
    static int font = g_look.font;
    if (font != g_look.font) {
        font = g_look.font;
        ImGui::GetIO().Fonts->Clear();
        BuildFonts();
        ImGui_ImplDX11_InvalidateDeviceObjects();          // the next frame makes the new texture
    }
    const int w = (int)std::lround(g_look.winW), h = (int)std::lround(g_look.winH);
    if ((w == W && h == H) || (GetKeyState(VK_LBUTTON) & 0x8000)) return;      // not while the slider is held
    RECT rc{};
    GetWindowRect(g_hwnd, &rc);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    int x = rc.left + (W - w) / 2, y = rc.top + (H - h) / 2;
    x = std::max<int>(mi.rcWork.left, std::min<int>(x, mi.rcWork.right - w)); y = std::max<int>(mi.rcWork.top, std::min<int>(y, mi.rcWork.bottom - h));
    W = w; H = h;
    SetWindowPos(g_hwnd, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

// Dev-only automation (only when ZenClient\dev\ exists): dev\launcher.txt = "shot <sec>" / "zen <sec>" / "update <sec>" / "list <sec>" / "beta <sec>" / "stable <sec>" /
// "click <x> <y> <sec>" / "type <sec> <text>" / "look <tab> <sec>".
float g_devShotAt = -1.f, g_devLaunchAt = -1.f, g_devUpdateAt = -1.f, g_devListAt = -1.f, g_devLookAt = -1.f, g_devChannelAt[3] = {-1.f, -1.f, -1.f}; bool g_devLoaded = false;
struct DevInput { float at; ImVec2 p; std::string text; int step; };
std::vector<DevInput> g_devInput;
void SaveShot();
void DevTick() {
    if (!g_devLoaded) {
        g_devLoaded = true;
        FILE* f = _wfopen((g_dir + L"ZenClient\\dev\\launcher.txt").c_str(), L"r");
        if (f) {
            char line[160]; float t, x, y; int n;
            while (fgets(line, sizeof line, f)) {
                if (sscanf(line, "shot %f", &t) == 1) g_devShotAt = t;
                if (sscanf(line, "update %f", &t) == 1) g_devUpdateAt = t;
                if (sscanf(line, "click %f %f %f", &x, &y, &t) == 3) g_devInput.push_back({t, ImVec2(x, y), "", 0});
                if (sscanf(line, "type %f %n", &t, &n) == 1) { std::string s = line + n; while (!s.empty() && (unsigned char)s.back() < 32) s.pop_back(); g_devInput.push_back({t, ImVec2(), s, 0}); }
                if (sscanf(line, "zen %f", &t) == 1) g_devLaunchAt = t;
                if (sscanf(line, "list %f", &t) == 1) g_devListAt = t;
                if (sscanf(line, "look %d %f", &n, &t) == 2) { g_devLookAt = t; g_lookTab = std::clamp(n, 0, 6); }
                if (sscanf(line, "stable %f", &t) == 1) g_devChannelAt[0] = t;
                if (sscanf(line, "beta %f", &t) == 1) g_devChannelAt[1] = t;
                if (sscanf(line, "classic %f", &t) == 1) g_devChannelAt[2] = t;
            }
            fclose(f);
        }
    }
    if (g_devUpdateAt > 0 && g_time >= g_devUpdateAt) { g_devUpdateAt = -1; upd::Install(); }
    for (auto& d : g_devInput) {
        if (g_time < d.at || d.step > 3) continue;
        ImGuiIO& io = ImGui::GetIO();
        if (!d.text.empty()) { io.AddInputCharactersUTF8(d.text.c_str()); d.step = 4; continue; }
        if (d.step == 0) io.AddMousePosEvent(d.p.x, d.p.y);
        if (d.step == 1) io.AddMouseButtonEvent(0, true);
        if (d.step == 3) io.AddMouseButtonEvent(0, false);
        ++d.step;
    }
    if (g_devLookAt > 0 && g_time >= g_devLookAt) { g_devLookAt = -1; g_lookOpen = true; }
    if (g_devListAt > 0 && g_time >= g_devListAt) { g_devListAt = -1; g_openList = true; }
    for (int i = 0; i < 3; ++i) if (g_devChannelAt[i] > 0 && g_time >= g_devChannelAt[i]) { g_devChannelAt[i] = -1; PickChannel(i); }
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
    LoadLook();
    W = (int)std::lround(g_look.winW); H = (int)std::lround(g_look.winH);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);       // pictures and the file dialog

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
        FollowLook();
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        RECT rc{};
        GetClientRect(g_hwnd, &rc);
        BlurPrepare(g_dev, g_ctx, rc.right, rc.bottom, DXGI_FORMAT_R8G8B8A8_UNORM);
        BlurSettings(g_look.blur, g_look.saturation);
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
    if (g_lookDirty > 0) SaveLook();
    ShowWindow(g_hwnd, SW_HIDE);
    while (upd::Swapping()) Sleep(20);      // closed in the middle of the replacement: let it finish
    int code = 0;
    if (g_proc) { DWORD c = 0; GetExitCodeProcess(g_proc, &c); code = (int)c; }
    BlurShutdown();
    Free(g_pic);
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
