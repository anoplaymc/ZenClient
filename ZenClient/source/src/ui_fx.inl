// ZenClient - drawing primitives of the custom menu look: own colours, gradients, patterns, shadows, transforms.
// Included from ui.cpp inside its anonymous namespace.

// Colour of an element: the user's own one when it is switched on (the default's alpha is kept).
ImU32 Cc(int slot, ImU32 def) {
    if (!g_cfg.cuiColOn[slot]) return def;
    const float* c = g_cfg.cuiCol[slot];
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], ImGui::ColorConvertU32ToFloat4(def).w));
}
ImU32 Col3(const float* c, float a = 1.f) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], a)); }

// Draws the enclosed code with another accent colour.
struct AccentSwap {
    float saved[3];
    bool on;
    AccentSwap(bool use, const float* c) : on(use) {
        if (on) { memcpy(saved, g_accent, sizeof saved); memcpy(g_accent, c, sizeof saved); }
    }
    ~AccentSwap() { if (on) memcpy(g_accent, saved, sizeof saved); }
    AccentSwap(const AccentSwap&) = delete;
    AccentSwap& operator=(const AccentSwap&) = delete;
};

void CuiShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, float size, float alpha) {
    if (g_cfg.cuiShadowA > 0.01f) Shadow(dl, a, b, r, size * g_cfg.cuiShadowSize, std::min(alpha * g_cfg.cuiShadowA, 1.6f), Cc(CC_Shadow, IM_COL32_BLACK));
}

// Outline of an element: width, strength and colour are settings. t = 0 idle .. 1 hovered.
void CuiBorder(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 idle, ImU32 hot, float t, float r, float w, ImDrawFlags fl = 0) {
    w *= g_cfg.cuiBorderW;
    if (w < 0.05f || g_cfg.cuiBorderA < 0.01f) return;
    if (g_cfg.cuiColOn[CC_Border]) {
        ImVec4 v = ImGui::ColorConvertU32ToFloat4(idle);
        idle = Col3(g_cfg.cuiCol[CC_Border], std::max(v.w, 0.35f));
    }
    dl->AddRect(a, b, A(WithAlpha(LerpCol(idle, hot, t), g_cfg.cuiBorderA)), r, fl, w);
}

// Two-colour gradient at any angle inside a rounded rectangle; mid = where the colours are mixed evenly.
void AngleGradient(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c1, ImU32 c2, float deg, float mid, float r, ImDrawFlags fl = 0) {
    float w = b.x - a.x, h = b.y - a.y;
    if (w < 1.f || h < 1.f) return;
    std::vector<ImVec2> poly;
    dl->PathRect(a, b, r, fl);
    poly.assign(dl->_Path.begin(), dl->_Path.end());
    dl->PathClear();
    float an = deg * IM_PI / 180.f;
    ImVec2 d(std::sin(an), std::cos(an)), c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);   // 0 degrees = top to bottom
    float half = std::fabs(d.x) * w * 0.5f + std::fabs(d.y) * h * 0.5f;
    mid = std::clamp(mid, 0.05f, 0.95f);
    auto T = [&](ImVec2 p) { return std::clamp(((p.x - c.x) * d.x + (p.y - c.y) * d.y) / half * 0.5f + 0.5f, 0.f, 1.f); };
    ImU32 cm = LerpCol(c1, c2, 0.5f);
    auto At = [&](ImVec2 p) { float t = T(p); return t < mid ? LerpCol(c1, cm, t / mid) : LerpCol(cm, c2, (t - mid) / (1.f - mid)); };
    // the colour is linear on each side of "mid", so the shape is cut there and both parts are exact
    ImVec2 uv = dl->_Data->TexUvWhitePixel;
    std::vector<ImVec2> part;
    for (int side = 0; side < 2; ++side) {
        part.clear();
        for (size_t i = 0; i < poly.size(); ++i) {
            ImVec2 p = poly[i], q = poly[(i + 1) % poly.size()];
            float tp = T(p) - mid, tq = T(q) - mid;
            if (side) { tp = -tp; tq = -tq; }
            if (tp <= 0.f) part.push_back(p);
            if ((tp < 0.f && tq > 0.f) || (tp > 0.f && tq < 0.f)) { float k = tp / (tp - tq); part.push_back(ImVec2(p.x + (q.x - p.x) * k, p.y + (q.y - p.y) * k)); }
        }
        int n = (int)part.size();
        if (n < 3) continue;
        dl->PrimReserve((n - 2) * 3, n);
        unsigned base = dl->_VtxCurrentIdx;
        for (int i = 2; i < n; ++i) { dl->PrimWriteIdx((ImDrawIdx)base); dl->PrimWriteIdx((ImDrawIdx)(base + i - 1)); dl->PrimWriteIdx((ImDrawIdx)(base + i)); }
        for (auto& p : part) dl->PrimWriteVtx(p, uv, At(p));
    }
    if (r > 1.f) {   // smooth edge
        int v0 = dl->VtxBuffer.Size;
        dl->AddPolyline(poly.data(), (int)poly.size(), IM_COL32_WHITE, ImDrawFlags_Closed, 1.f);
        for (int i = v0; i < dl->VtxBuffer.Size; ++i) {
            ImDrawVert& v = dl->VtxBuffer[i];
            v.col = WithAlpha(At(v.pos), ImGui::ColorConvertU32ToFloat4(v.col).w * 0.5f);
        }
    }
}

// Light spot that fades to nothing at its edge.
void SoftSpot(ImDrawList* dl, ImVec2 c, float rx, float ry, ImU32 col) {
    const int n = 40;
    if (rx < 2.f || ry < 2.f) return;
    ImVec2 uv = dl->_Data->TexUvWhitePixel;
    ImU32 in = col, midC = WithAlpha(col, 0.42f), out = WithAlpha(col, 0.f);
    dl->PrimReserve(n * 9, n * 2 + 1);
    unsigned base = dl->_VtxCurrentIdx;
    auto idx = [&](unsigned i) { dl->PrimWriteIdx((ImDrawIdx)(base + i)); };
    for (int i = 0; i < n; ++i) {
        unsigned m0 = 1 + i, m1 = 1 + (i + 1) % n, o0 = m0 + n, o1 = m1 + n;
        idx(0); idx(m0); idx(m1);
        idx(m0); idx(o0); idx(o1);
        idx(m0); idx(o1); idx(m1);
    }
    dl->PrimWriteVtx(c, uv, in);
    for (int ring = 0; ring < 2; ++ring)
        for (int i = 0; i < n; ++i) {
            float an = i * IM_PI * 2 / n, k = ring ? 1.f : 0.5f;
            dl->PrimWriteVtx(ImVec2(c.x + std::cos(an) * rx * k, c.y + std::sin(an) * ry * k), uv, ring ? out : midC);
        }
}

// Slowly moving accent / second-colour lights over a panel. The spots end inside [a, b].
void Aurora(ImDrawList* dl, ImVec2 a, ImVec2 b, float strength, bool inside) {
    float w = b.x - a.x, h = b.y - a.y, t = g_cfg.animations ? g_time * 0.25f : 0.f;
    dl->PushClipRect(a, b, true);
    for (int i = 0; i < 4; ++i) {
        ImVec2 c(a.x + w * (0.5f + 0.34f * std::sin(t * (0.7f + i * 0.23f) + i * 1.9f)), a.y + h * (0.14f + 0.24f * i + 0.07f * std::cos(t * (0.9f - i * 0.11f) + i)));
        float rx = w * 0.62f, ry = h * 0.26f;
        if (inside) { rx = std::min({rx, c.x - a.x, b.x - c.x}); ry = std::min({ry, c.y - a.y, b.y - c.y}); }
        SoftSpot(dl, c, rx, ry, A(WithAlpha(i & 1 ? Col3(g_cfg.cuiPanelCol2) : Accent(), 0.30f * strength * (i & 1 ? 1.6f : 1.f))));
    }
    dl->PopClipRect();
}

void Pattern(ImDrawList* dl, ImVec2 a, ImVec2 b, int kind, float strength, ImU32 col) {
    if (kind == 0 || strength < 0.004f || b.x - a.x < 8.f || b.y - a.y < 8.f) return;
    float step = 30 * S;
    dl->PushClipRect(a, b, true);
    if (kind == 1) {
        float d = std::max(1.f, 1.2f * S);
        for (float y = a.y + step * 0.5f; y < b.y; y += step)
            for (float x = a.x + step * 0.5f; x < b.x; x += step) dl->AddRectFilled(ImVec2(x - d, y - d), ImVec2(x + d, y + d), col);
    } else if (kind == 2) {
        for (float x = a.x + step; x < b.x; x += step) dl->AddLine(ImVec2(x, a.y), ImVec2(x, b.y), col);
        for (float y = a.y + step; y < b.y; y += step) dl->AddLine(ImVec2(a.x, y), ImVec2(b.x, y), col);
    } else {
        float h = b.y - a.y;
        for (float x = a.x - h; x < b.x; x += step) dl->AddLine(ImVec2(x, b.y), ImVec2(x + h, a.y), col);
    }
    dl->PopClipRect();
}

void PanelPattern(ImDrawList* dl, ImVec2 a, ImVec2 b) { Pattern(dl, a, b, g_cfg.cuiPattern, g_cfg.cuiPatternA, A(Cc(CC_Border, RGBA(255, 255, 255, g_cfg.cuiPatternA)))); }

// ------------------------------------------------------------------ frosted glass (blur.hpp)
bool Glass(bool part) { return part && g_cfg.blurOn && BlurReady(); }
// Filled panel: with glass the blurred picture lies under the colour, which gets thinner.
void Panel(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float r, bool glass, ImDrawFlags fl = 0) {
    if (glass) { BlurRect(dl, a, b, r, g_alpha, fl); col = WithAlpha(col, g_cfg.blurTint); }
    dl->AddRectFilled(a, b, A(col), r, fl);
}
// The overlay (watermark, panel, radar, notifications) shares one blurred picture, taken when the first of them needs it.
bool g_overGlass = false;
bool OverGlass(ImDrawList* dl, bool part) {
    if (!Glass(part)) return false;
    if (!g_overGlass) { g_overGlass = true; BlurCapture(dl); }
    return true;
}

void Vignette(ImDrawList* dl, ImVec2 disp, float k) {
    if (k < 0.01f) return;
    ImU32 c = A(RGBA(0, 0, 0, 0.75f * k)), z = A(RGBA(0, 0, 0, 0.f));
    float w = disp.x * 0.28f, h = disp.y * 0.32f;
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(disp.x, h), c, c, z, z);
    dl->AddRectFilledMultiColor(ImVec2(0, disp.y - h), disp, z, z, c, c);
    dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(w, disp.y), c, z, z, c);
    dl->AddRectFilledMultiColor(ImVec2(disp.x - w, 0), disp, z, c, c, z);
}

// Moves / scales everything drawn since vertex v0.
void TransformVerts(ImDrawList* dl, int v0, ImVec2 c, float scale, float dy) {
    if (std::fabs(scale - 1.f) < 1e-4f && std::fabs(dy) < 0.01f) return;
    for (int i = v0; i < dl->VtxBuffer.Size; ++i) {
        ImVec2& p = dl->VtxBuffer[i].pos;
        p = ImVec2(c.x + (p.x - c.x) * scale, c.y + (p.y - c.y) * scale + dy);
    }
}
