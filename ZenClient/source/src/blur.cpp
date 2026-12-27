#include "blur.hpp"
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstring>

// "Dual Kawase": the picture is shrunk by halves and enlarged again, each step with a few wide samples. A strong blur
// costs hardly more than a weak one because the additional steps are tiny.
namespace {

const int kLevels = 5;
struct Target { ID3D11Texture2D* tex = nullptr; ID3D11ShaderResourceView* srv = nullptr; ID3D11RenderTargetView* rtv = nullptr; int w = 0, h = 0; };
struct Params { float half[2], sat, last; };

ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
ID3D11VertexShader* g_vs = nullptr;
ID3D11PixelShader *g_down = nullptr, *g_up = nullptr;
ID3D11Buffer* g_cb = nullptr;
ID3D11SamplerState* g_smp = nullptr;
ID3D11RasterizerState* g_rs = nullptr;
Target g_copy, g_lv[kLevels], g_out;
int g_w = 0, g_h = 0, g_fmt = 0;
bool g_ready = false, g_failed = false;
float g_power = 0.5f, g_sat = 1.f;

const char kShader[] = R"(
cbuffer P : register(b0) { float2 half_; float sat; float last; };
Texture2D t : register(t0); SamplerState s : register(s0);
struct V { float4 p : SV_POSITION; float2 uv : TEXCOORD0; };
V vs(uint i : SV_VertexID) { V o; o.uv = float2((i << 1) & 2, i & 2); o.p = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1); return o; }
float3 S(float2 uv) { return t.Sample(s, uv).rgb; }
float4 down(V i) : SV_TARGET {
    float2 h = half_;
    return float4((S(i.uv) * 4 + S(i.uv - h) + S(i.uv + h) + S(i.uv + float2(h.x, -h.y)) + S(i.uv - float2(h.x, -h.y))) / 8, 1);
}
float4 up(V i) : SV_TARGET {
    float2 h = half_;
    float3 c = S(i.uv + float2(-h.x * 2, 0)) + S(i.uv + float2(h.x * 2, 0)) + S(i.uv + float2(0, h.y * 2)) + S(i.uv + float2(0, -h.y * 2))
             + (S(i.uv + h) + S(i.uv - h) + S(i.uv + float2(-h.x, h.y)) + S(i.uv + float2(h.x, -h.y))) * 2;
    c /= 12;
    if (last > 0.5) { float l = dot(c, float3(0.299, 0.587, 0.114)); c = saturate(lerp(l.xxx, c, sat)); }
    return float4(c, 1);
}
)";

template <class T> void Drop(T*& p) { if (p) p->Release(); p = nullptr; }
void Drop(Target& t) { Drop(t.rtv); Drop(t.srv); Drop(t.tex); t.w = t.h = 0; }

bool Make(Target& t, int w, int h, int fmt, bool target) {
    D3D11_TEXTURE2D_DESC d{};
    d.Width = w; d.Height = h; d.MipLevels = d.ArraySize = 1; d.Format = (DXGI_FORMAT)fmt; d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (target ? D3D11_BIND_RENDER_TARGET : 0);
    t.w = w; t.h = h;
    if (FAILED(g_dev->CreateTexture2D(&d, nullptr, &t.tex))) return false;
    if (FAILED(g_dev->CreateShaderResourceView(t.tex, nullptr, &t.srv))) return false;
    return !target || SUCCEEDED(g_dev->CreateRenderTargetView(t.tex, nullptr, &t.rtv));
}

ID3DBlob* Compile(const char* entry, const char* model) {
    ID3DBlob *code = nullptr, *err = nullptr;
    if (FAILED(D3DCompile(kShader, sizeof kShader - 1, nullptr, nullptr, nullptr, entry, model, 0, 0, &code, &err))) Drop(code);
    Drop(err);
    return code;
}
bool MakePipeline() {
    if (ID3DBlob* b = Compile("vs", "vs_4_0")) { g_dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_vs); b->Release(); }
    if (ID3DBlob* b = Compile("down", "ps_4_0")) { g_dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_down); b->Release(); }
    if (ID3DBlob* b = Compile("up", "ps_4_0")) { g_dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &g_up); b->Release(); }
    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = sizeof(Params); bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    g_dev->CreateBuffer(&bd, nullptr, &g_cb);
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.ComparisonFunc = D3D11_COMPARISON_ALWAYS; sd.MaxLOD = D3D11_FLOAT32_MAX;
    g_dev->CreateSamplerState(&sd, &g_smp);
    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    g_dev->CreateRasterizerState(&rd, &g_rs);
    return g_vs && g_down && g_up && g_cb && g_smp && g_rs;
}

void Pass(const Target& from, const Target& to, ID3D11PixelShader* ps, float spread, bool last) {
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(g_ctx->Map(g_cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    // shrinking looks half a pixel of the target around, enlarging half a pixel of the source
    const Target& px = ps == g_down ? to : from;
    Params p{{0.5f * spread / px.w, 0.5f * spread / px.h}, g_sat, last ? 1.f : 0.f};
    memcpy(m.pData, &p, sizeof p);
    g_ctx->Unmap(g_cb, 0);
    ID3D11ShaderResourceView* none = nullptr;
    g_ctx->PSSetShaderResources(0, 1, &none);
    g_ctx->OMSetRenderTargets(1, &to.rtv, nullptr);
    D3D11_VIEWPORT vp{0, 0, (float)to.w, (float)to.h, 0, 1};
    g_ctx->RSSetViewports(1, &vp);
    g_ctx->PSSetShader(ps, nullptr, 0);
    g_ctx->PSSetShaderResources(0, 1, &from.srv);
    g_ctx->Draw(3, 0);
}

// Runs inside ImGui_ImplDX11_RenderDrawData, which saves and restores the game's own state around everything. The pixel
// constant buffer and the render target are the only things it does not take care of.
void Run(const ImDrawList*, const ImDrawCmd*) {
    if (!g_ready) return;
    ID3D11RenderTargetView* rtv = nullptr;
    ID3D11DepthStencilView* dsv = nullptr;
    g_ctx->OMGetRenderTargets(1, &rtv, &dsv);
    if (!rtv) { Drop(dsv); return; }
    ID3D11Resource* res = nullptr;
    ID3D11Texture2D* src = nullptr;
    rtv->GetResource(&res);
    if (res) res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&src));
    D3D11_TEXTURE2D_DESC d{};
    if (src) src->GetDesc(&d);
    if (src && (int)d.Width == g_w && (int)d.Height == g_h && (int)d.Format == g_fmt) {
        ID3D11ShaderResourceView* none = nullptr;
        g_ctx->PSSetShaderResources(0, 1, &none);
        if (d.SampleDesc.Count > 1) g_ctx->ResolveSubresource(g_copy.tex, 0, src, 0, d.Format);
        else g_ctx->CopySubresourceRegion(g_copy.tex, 0, 0, 0, 0, src, 0, nullptr);
        ID3D11Buffer* oldCb = nullptr;
        g_ctx->PSGetConstantBuffers(0, 1, &oldCb);
        g_ctx->IASetInputLayout(nullptr);
        g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        g_ctx->VSSetShader(g_vs, nullptr, 0);
        g_ctx->PSSetConstantBuffers(0, 1, &g_cb);
        g_ctx->PSSetSamplers(0, 1, &g_smp);
        g_ctx->RSSetState(g_rs);
        g_ctx->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
        float t = std::clamp(g_power, 0.f, 1.f) * (kLevels - 0.01f);
        int n = 1 + (int)t;                       // steps; between two of them the samples are spread wider
        float spread = 1.f + t - (int)t;
        Pass(g_copy, g_lv[0], g_down, spread, false);
        for (int i = 1; i < n; ++i) Pass(g_lv[i - 1], g_lv[i], g_down, spread, false);
        for (int i = n - 1; i > 0; --i) Pass(g_lv[i], g_lv[i - 1], g_up, spread, false);
        Pass(g_lv[0], g_out, g_up, 0.5f, true);
        g_ctx->PSSetShaderResources(0, 1, &none);
        g_ctx->PSSetConstantBuffers(0, 1, &oldCb);
        Drop(oldCb);
        g_ctx->OMSetRenderTargets(1, &rtv, dsv);
    }
    Drop(src); Drop(res); Drop(rtv); Drop(dsv);
}

void DropTargets() { Drop(g_copy); for (auto& l : g_lv) Drop(l); Drop(g_out); g_w = g_h = g_fmt = 0; }

} // namespace

bool BlurPrepare(ID3D11Device* dev, ID3D11DeviceContext* ctx, int w, int h, int format) {
    g_ready = false;
    if (dev != g_dev && g_vs) BlurShutdown();        // everything belongs to the old device
    if (g_failed || !dev || !ctx || w < 8 || h < 8) return false;
    g_dev = dev; g_ctx = ctx;
    if (!g_vs && !MakePipeline()) { BlurShutdown(); g_failed = true; return false; }
    if (w != g_w || h != g_h || format != g_fmt) {
        DropTargets();
        bool ok = Make(g_copy, w, h, format, false);
        for (int i = 0; ok && i < kLevels; ++i) ok = Make(g_lv[i], std::max(1, w >> (i + 1)), std::max(1, h >> (i + 1)), format, true);
        ok = ok && Make(g_out, std::max(1, w / 2), std::max(1, h / 2), format, true);
        if (!ok) { BlurShutdown(); g_failed = true; return false; }
        g_w = w; g_h = h; g_fmt = format;
    }
    return g_ready = true;
}
void BlurOff() { g_ready = false; }
bool BlurReady() { return g_ready; }
void BlurSettings(float power, float saturation) { g_power = power; g_sat = saturation; }
void BlurCapture(ImDrawList* dl) {
    if (!g_ready) return;
    dl->AddCallback(Run, nullptr);
    dl->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
}
void BlurRect(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float alpha, ImDrawFlags flags) {
    int al = (int)(std::clamp(alpha, 0.f, 1.f) * 255.f);
    if (!g_ready || !al || b.x <= a.x || b.y <= a.y) return;
    ImVec2 k(1.f / g_w, 1.f / g_h);
    dl->AddImageRounded((ImTextureID)(intptr_t)g_out.srv, a, b, ImVec2(a.x * k.x, a.y * k.y), ImVec2(b.x * k.x, b.y * k.y), IM_COL32(255, 255, 255, al), rounding, flags);
}
void BlurShutdown() {
    g_ready = false;
    DropTargets();
    Drop(g_vs); Drop(g_down); Drop(g_up); Drop(g_cb); Drop(g_smp); Drop(g_rs);
}
