// ZenClient - see picture.hpp
#include "picture.hpp"
#include "net.hpp"
#include <d3d11.h>
#include <map>

namespace {
struct Tex { std::shared_ptr<const net::Picture> from; ID3D11ShaderResourceView* srv = nullptr; };
ID3D11Device* g_dev = nullptr;
std::map<uint64_t, Tex> g_tex;
int g_made = 0;                                  // in this frame: a few at most
}

void PictureDevice(ID3D11Device* dev) {
    if (dev != g_dev) { PictureShutdown(); g_dev = dev; }
    g_made = 0;
}
ImTextureID PictureOf(uint64_t who, const std::shared_ptr<const net::Picture>& p) {
    if (!g_dev || !p || p->w <= 0 || p->h <= 0 || p->rgba.size() != (size_t)p->w * p->h * 4) return 0;
    if (auto it = g_tex.find(who); it != g_tex.end()) return (ImTextureID)(intptr_t)it->second.srv;      // it stays for the whole game: a used one must not be freed
    if (g_made >= 4 || g_tex.size() >= 256) return 0;
    ++g_made;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = p->w; d.Height = p->h; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA in{p->rgba.data(), (UINT)p->w * 4, 0};
    ID3D11Texture2D* t = nullptr; Tex x; x.from = p;
    if (SUCCEEDED(g_dev->CreateTexture2D(&d, &in, &t))) { g_dev->CreateShaderResourceView(t, nullptr, &x.srv); t->Release(); }
    return (ImTextureID)(intptr_t)(g_tex[who] = x).srv;
}
void PictureShutdown() {
    for (auto& [k, t] : g_tex) if (t.srv) t.srv->Release();
    g_tex.clear(); g_dev = nullptr;
}