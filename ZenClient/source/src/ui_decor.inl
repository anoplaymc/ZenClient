// ZenClient - decorations of the menu (New Year, Halloween, sakura, matrix, space) and the "list" menu.
// Included from ui.cpp inside its anonymous namespace. Particles are functions of time: nothing is stored.

inline float Rnd(int i, int k) { float v = std::sin(i * 127.1f + k * 311.7f) * 43758.547f; return v - std::floor(v); }
inline float DecorTime() { return g_cfg.animations ? g_time : 12.f; }
inline int DecorCount(int n) { return std::max(1, (int)(n * g_cfg.menuDecorK)); }

// Turns the vertices added since v0 around c.
void RotateVerts(ImDrawList* dl, int v0, ImVec2 c, float ang) {
    float s = std::sin(ang), k = std::cos(ang);
    for (int i = v0; i < dl->VtxBuffer.Size; ++i) {
        ImVec2& p = dl->VtxBuffer[i].pos;
        float x = p.x - c.x, y = p.y - c.y;
        p = ImVec2(c.x + x * k - y * s, c.y + x * s + y * k);
    }
}

// ------------------------------------------------------------------ what falls, flies and shines
void Snow(ImDrawList* dl, ImVec2 a, ImVec2 b, int n, float alpha, int seed) {
    float t = DecorTime(), w = b.x - a.x, h = b.y - a.y;
    for (int i = 0; i < n; ++i) {
        float z = 0.35f + 0.65f * Rnd(i, seed), v = (26 + 46 * z) * S;
        float y = std::fmod(Rnd(i, seed + 1) * h + t * v, h + 20 * S) - 10 * S;
        float x = std::fmod(Rnd(i, seed + 2) * w + std::sin(t * (0.3f + z * 0.5f) + i) * 22 * S + w, w);
        dl->AddCircleFilled(ImVec2(a.x + x, a.y + y), (0.9f + 2.1f * z) * S, A(RGBA(255, 255, 255, alpha * (0.35f + 0.65f * z))), 8);
    }
}
void Petals(ImDrawList* dl, ImVec2 a, ImVec2 b, int n, float alpha, int seed) {
    float t = DecorTime(), w = b.x - a.x, h = b.y - a.y;
    for (int i = 0; i < n; ++i) {
        float z = 0.45f + 0.55f * Rnd(i, seed), y = std::fmod(Rnd(i, seed + 1) * h + t * (22 + 26 * z) * S, h + 30 * S) - 15 * S;
        float x = std::fmod(Rnd(i, seed + 2) * w + t * 14 * z * S + std::sin(t * 0.8f + i * 2.f) * 26 * S + w, w), r = (3.5f + 4 * z) * S;
        ImVec2 c(a.x + x, a.y + y);
        int v0 = dl->VtxBuffer.Size;
        dl->AddEllipseFilled(c, ImVec2(r * (0.45f + 0.55f * std::fabs(std::sin(t * 1.3f + i))), r * 0.55f), A(LerpCol(RGBA(255, 178, 203, alpha * z), RGBA(255, 226, 236, alpha * z), Rnd(i, seed + 3))), 0.f, 12);
        RotateVerts(dl, v0, c, t * (0.5f + z) + i);
    }
}
void Glyphs(ImDrawList* dl, ImVec2 a, ImVec2 b, float alpha, int seed) {
    float t = DecorTime(), h = b.y - a.y, fs = F_Small->FontSize, step = fs * 1.5f / std::clamp(g_cfg.menuDecorK, 0.4f, 2.f), row = fs * 1.15f;
    static const char* sym = "01ZEN7CLI3NT95+*<>=/";
    int cols = (int)((b.x - a.x) / step), len = 13;
    for (int i = 0; i < cols; ++i) {
        float v = (70 + 110 * Rnd(i, seed)) * S, head = std::fmod(Rnd(i, seed + 1) * h * 2 + t * v, h + len * row);
        int base = (int)(head / row);
        for (int k = 0; k < len; ++k) {
            float y = (base - k) * row;
            if (y < 0 || y > h - row) continue;
            float f = 1.f - k / (float)len;
            char c[2] = {sym[(int)(Rnd(i * 31 + base - k, (int)(t * 1.5f) + seed) * 20) % 20], 0};
            dl->AddText(F_Small, fs, ImVec2(a.x + i * step, a.y + y), A(k == 0 ? RGBA(200, 255, 210, alpha) : RGBA(50, 235, 90, alpha * f * 0.7f)), c);
        }
    }
}
void Stars(ImDrawList* dl, ImVec2 a, ImVec2 b, int n, float alpha, int seed) {
    float t = DecorTime(), w = b.x - a.x, h = b.y - a.y;
    for (int i = 0; i < n; ++i) {
        float z = Rnd(i, seed), k = 0.45f + 0.55f * std::sin(t * (0.6f + z * 2.f) + i * 1.7f);
        ImVec2 c(a.x + Rnd(i, seed + 1) * w, a.y + Rnd(i, seed + 2) * h);
        float r = (0.7f + 1.5f * z * z) * S;
        dl->AddCircleFilled(c, r, A(LerpCol(RGBA(255, 255, 255, alpha * std::max(0.1f, k)), RGBA(170, 185, 255, alpha * std::max(0.1f, k)), Rnd(i, seed + 3))), 8);
        if (z > 0.93f) {
            float l = r * 4 * std::max(0.f, k);
            dl->AddLine(ImVec2(c.x - l, c.y), ImVec2(c.x + l, c.y), A(RGBA(255, 255, 255, alpha * 0.5f)), S);
            dl->AddLine(ImVec2(c.x, c.y - l), ImVec2(c.x, c.y + l), A(RGBA(255, 255, 255, alpha * 0.5f)), S);
        }
    }
    float per = 6.f, u = std::fmod(t, per);
    if (u < 0.9f) {
        int id = (int)(t / per);
        ImVec2 p(a.x + (0.1f + 0.6f * Rnd(id, seed + 5)) * w + u * 420 * S, a.y + (0.05f + 0.3f * Rnd(id, seed + 6)) * h + u * 170 * S);
        for (int k = 0; k < 10; ++k) dl->AddCircleFilled(ImVec2(p.x - k * 7 * S, p.y - k * 2.8f * S), (2.f - k * 0.17f) * S, A(RGBA(255, 255, 255, alpha * (1 - k / 10.f) * std::sin(u / 0.9f * IM_PI))), 8);
    }
}
void Bat(ImDrawList* dl, ImVec2 c, float r, float flap, ImU32 col) {
    dl->AddEllipseFilled(c, ImVec2(r * 0.16f, r * 0.26f), col, 0.f, 10);
    dl->AddTriangleFilled(ImVec2(c.x - r * 0.14f, c.y - r * 0.14f), ImVec2(c.x - r * 0.10f, c.y - r * 0.42f), ImVec2(c.x, c.y - r * 0.20f), col);
    dl->AddTriangleFilled(ImVec2(c.x + r * 0.14f, c.y - r * 0.14f), ImVec2(c.x + r * 0.10f, c.y - r * 0.42f), ImVec2(c.x, c.y - r * 0.20f), col);
    for (float d : {-1.f, 1.f}) {
        ImVec2 tip(c.x + d * r, c.y - flap * r * 0.55f), mid(c.x + d * r * 0.55f, c.y - r * 0.28f - flap * r * 0.25f);
        dl->AddTriangleFilled(ImVec2(c.x, c.y - r * 0.12f), mid, ImVec2(c.x + d * r * 0.45f, c.y + r * 0.14f), col);
        dl->AddTriangleFilled(mid, tip, ImVec2(c.x + d * r * 0.72f, c.y + r * 0.10f - flap * r * 0.2f), col);
        dl->AddTriangleFilled(mid, ImVec2(c.x + d * r * 0.72f, c.y + r * 0.10f - flap * r * 0.2f), ImVec2(c.x + d * r * 0.45f, c.y + r * 0.14f), col);
    }
}

// ------------------------------------------------------------------ trimmings of the window
void Garland(ImDrawList* dl, float x0, float x1, float y) {
    static const ImU32 cols[] = {RGBA(255, 70, 76), RGBA(255, 206, 84), RGBA(84, 220, 130), RGBA(92, 170, 255), RGBA(236, 120, 255)};
    float t = DecorTime(), span = 104 * S;
    int n = std::max(1, (int)std::lround((x1 - x0) / span));
    span = (x1 - x0) / n;
    int id = 0;
    for (int i = 0; i < n; ++i) {
        auto at = [&](float u) { return ImVec2(x0 + (i + u) * span, y + 4 * u * (1 - u) * 11 * S); };
        for (int k = 0; k <= 12; ++k) dl->PathLineTo(at(k / 12.f));
        dl->PathStroke(A(RGBA(32, 74, 50)), 0, 1.8f * S);
        for (int k = 0; k < 4; ++k, ++id) {
            ImVec2 p = at((k + 0.5f) / 4.f);
            float on = 0.45f + 0.55f * std::sin(t * 2.4f + id * 1.9f);
            ImU32 c = cols[id % 5];
            p.y += 6 * S;
            dl->AddCircleFilled(p, 9 * S, A(WithAlpha(c, 0.20f * on)), 16);
            dl->AddRectFilled(ImVec2(p.x - 1.6f * S, p.y - 6 * S), ImVec2(p.x + 1.6f * S, p.y - 2 * S), A(RGBA(60, 66, 74)), S);
            dl->AddEllipseFilled(p, ImVec2(3.f * S, 4.2f * S), A(LerpCol(LerpCol(c, RGBA(20, 22, 28), 0.45f), LerpCol(c, RGBA(255, 255, 255), 0.25f), on)), 0.f, 14);
        }
    }
}
void SnowCap(ImDrawList* dl, float x0, float x1, float y, float h, int seed) {     // a drift lying on the line y
    float x = x0;
    for (int i = 0; x < x1; ++i) {
        float w = (26 + 40 * Rnd(i, seed)) * S, k = (0.55f + 0.45f * Rnd(i, seed + 1)) * std::min({1.f, (x - x0) / (30 * S) + 0.35f, (x1 - x) / (30 * S) + 0.2f});
        w = std::min(w, x1 - x);
        dl->PathLineTo(ImVec2(x + w + 5 * S, y));
        dl->PathEllipticalArcTo(ImVec2(x + w * 0.5f, y), ImVec2(w * 0.5f + 5 * S, h * k), 0.f, 0.f, -IM_PI, 14);
        dl->PathFillConvex(A(RGBA(236, 244, 255)));
        x += w;
    }
}
void SantaHat(ImDrawList* dl, ImVec2 p, float r) {       // p = middle of the brim
    dl->PathLineTo(ImVec2(p.x - r * 0.82f, p.y));
    dl->PathBezierCubicCurveTo(ImVec2(p.x - r * 0.55f, p.y - r * 1.2f), ImVec2(p.x + r * 0.4f, p.y - r * 1.5f), ImVec2(p.x + r * 1.2f, p.y - r * 0.55f), 14);
    dl->PathLineTo(ImVec2(p.x + r * 0.82f, p.y));
    dl->PathFillConvex(A(RGBA(214, 36, 48)));
    dl->AddRectFilled(ImVec2(p.x - r, p.y - r * 0.18f), ImVec2(p.x + r, p.y + r * 0.26f), A(RGBA(244, 248, 255)), r * 0.22f);
    dl->AddCircleFilled(ImVec2(p.x + r * 1.22f, p.y - r * 0.45f), r * 0.27f, A(RGBA(244, 248, 255)), 16);
}
void Web(ImDrawList* dl, ImVec2 c, float r) {            // the corner at the top right
    ImU32 col = A(RGBA(255, 255, 255, 0.16f));
    ImVec2 e[6];
    for (int i = 0; i < 6; ++i) { float g = IM_PI * 0.5f + i / 5.f * IM_PI * 0.5f; e[i] = ImVec2(std::cos(g), std::sin(g)); dl->AddLine(c, ImVec2(c.x + e[i].x * r, c.y + e[i].y * r), col, S); }
    for (int k = 1; k <= 4; ++k) for (int i = 0; i < 5; ++i) {
        float q = r * k / 4.4f;
        ImVec2 p0(c.x + e[i].x * q, c.y + e[i].y * q), p1(c.x + e[i + 1].x * q, c.y + e[i + 1].y * q), m((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
        dl->AddBezierQuadratic(p0, ImVec2(m.x + (c.x - m.x) * 0.16f, m.y + (c.y - m.y) * 0.16f), p1, col, S);
    }
}
void Pumpkin(ImDrawList* dl, ImVec2 c, float r) {
    float glow = 0.7f + 0.3f * std::sin(DecorTime() * 7.f) * std::sin(DecorTime() * 3.1f);
    dl->AddRectFilled(ImVec2(c.x - r * 0.12f, c.y - r * 1.05f), ImVec2(c.x + r * 0.12f, c.y - r * 0.6f), A(RGBA(74, 112, 44)), r * 0.08f);
    for (float x : {-0.5f, 0.5f, -0.25f, 0.25f, 0.f}) dl->AddEllipseFilled(ImVec2(c.x + x * r, c.y), ImVec2(r * 0.52f, r * 0.78f), A(LerpCol(RGBA(206, 92, 14), RGBA(244, 126, 28), 1.f - std::fabs(x) * 1.6f)), 0.f, 24);
    ImU32 f = A(LerpCol(RGBA(120, 50, 4), RGBA(255, 232, 110), glow));
    for (float d : {-1.f, 1.f}) dl->AddTriangleFilled(ImVec2(c.x + d * r * 0.52f, c.y - r * 0.08f), ImVec2(c.x + d * r * 0.16f, c.y - r * 0.08f), ImVec2(c.x + d * r * 0.32f, c.y - r * 0.38f), f);
    ImVec2 m[] = {{-0.55f, 0.14f}, {-0.30f, 0.26f}, {-0.18f, 0.16f}, {0.f, 0.28f}, {0.18f, 0.16f}, {0.30f, 0.26f}, {0.55f, 0.14f}, {0.30f, 0.46f}, {0.f, 0.52f}, {-0.30f, 0.46f}};
    for (auto& p : m) p = ImVec2(c.x + p.x * r, c.y + p.y * r);
    dl->AddConcavePolyFilled(m, 10, f);
}
void Blossom(ImDrawList* dl, ImVec2 c, float r, float ang) {
    for (int i = 0; i < 5; ++i) {
        float g = ang + i * IM_PI * 0.4f;
        dl->AddCircleFilled(ImVec2(c.x + std::cos(g) * r * 0.6f, c.y + std::sin(g) * r * 0.6f), r * 0.5f, A(RGBA(255, 190, 212)), 14);
    }
    dl->AddCircleFilled(c, r * 0.26f, A(RGBA(255, 226, 130)), 10);
}
void Branch(ImDrawList* dl, ImVec2 c, float k) {         // grows from the corner at the top right
    ImU32 wood = A(RGBA(92, 62, 58));
    float sway = std::sin(DecorTime() * 0.7f) * 2 * S;
    auto P = [&](float x, float y) { return ImVec2(c.x + x * k, c.y + y * k + sway * -x * 0.01f); };
    dl->AddBezierCubic(P(4, 6), P(-60, 10), P(-110, 4), P(-190, 26), wood, 4 * k);
    dl->AddBezierQuadratic(P(-70, 9), P(-100, 30), P(-112, 46), wood, 2.6f * k);
    dl->AddBezierQuadratic(P(-130, 10), P(-150, 0), P(-168, -4), wood, 2.2f * k);
    const float f[][3] = {{-190, 26, 9}, {-168, -4, 8}, {-150, 14, 7}, {-112, 46, 9}, {-96, 28, 7}, {-84, 4, 8}, {-48, 14, 9}, {-20, 6, 7}, {-128, 2, 6}};
    for (int i = 0; i < 9; ++i) Blossom(dl, P(f[i][0], f[i][1]), f[i][2] * k, i * 0.9f);
}

// ------------------------------------------------------------------ the three layers
void DecorScreen(ImDrawList* dl, ImVec2 disp) {          // over the game, under the menu
    ImVec2 o(0, 0);
    float t = DecorTime();
    switch (g_cfg.menuDecor) {
    case 1: Snow(dl, o, disp, DecorCount(150), 0.85f, 3); break;
    case 2:
        for (int i = 0; i < DecorCount(7); ++i) {
            float v = (60 + 70 * Rnd(i, 2)) * S, span = disp.x + 200 * S, x = std::fmod(Rnd(i, 3) * span + t * v, span) - 100 * S;
            float y = (0.05f + 0.6f * Rnd(i, 4)) * disp.y + std::sin(t * 1.2f + i * 2) * 30 * S;
            Bat(dl, ImVec2(i & 1 ? disp.x - x : x, y), (16 + 18 * Rnd(i, 5)) * S, std::sin(t * 9.f + i), A(RGBA(8, 6, 12, 0.9f)));
        }
        break;
    case 3: Petals(dl, o, disp, DecorCount(60), 0.9f, 4); break;
    case 4: Glyphs(dl, o, disp, 0.45f, 5); break;
    case 5: Stars(dl, o, disp, DecorCount(170), 0.9f, 6); break;
    }
}
void DecorInside(ImDrawList* dl, ImVec2 a, ImVec2 b) {   // over the background of the window, under its text
    if (g_cfg.menuDecor < 1) return;
    float area = (b.x - a.x) * (b.y - a.y) / (800 * 580 * S * S);
    dl->PushClipRect(a, b, true);
    switch (g_cfg.menuDecor) {
    case 1: Snow(dl, a, b, DecorCount((int)(46 * area)), 0.30f, 13); break;
    case 2: {
        float t = DecorTime();
        for (int i = 0; i < DecorCount((int)(26 * area)); ++i) {
            float h = b.y - a.y, u = std::fmod(Rnd(i, 21) + t * (0.05f + 0.06f * Rnd(i, 22)), 1.f);
            dl->AddCircleFilled(ImVec2(a.x + Rnd(i, 23) * (b.x - a.x) + std::sin(t + i) * 10 * S, b.y - u * h), (0.8f + 1.4f * Rnd(i, 24)) * S, A(RGBA(255, 140, 40, 0.55f * (1 - u))), 8);
        }
        break;
    }
    case 3: Petals(dl, a, b, DecorCount((int)(16 * area)), 0.30f, 14); break;
    case 4: Glyphs(dl, a, b, 0.13f, 15); break;
    case 5: Stars(dl, a, b, DecorCount((int)(70 * area)), 0.45f, 16); break;
    }
    dl->PopClipRect();
}
// Around the edges. full: the window covers the whole screen, nothing can stick out of it.
void DecorFrame(ImDrawList* dl, ImVec2 a, ImVec2 b, float R, ImVec2 logo, bool full) {
    dl->PushClipRectFullScreen();
    switch (g_cfg.menuDecor) {
    case 1:
        if (!full) SnowCap(dl, a.x + R * 0.8f, b.x - R * 0.8f, a.y + 1 * S, 11 * S, 31);
        SnowCap(dl, a.x + R * 0.8f, b.x - R * 0.8f, b.y, 9 * S, 33);
        Garland(dl, a.x + std::max(R, 4 * S), b.x - std::max(R, 4 * S), a.y + 1 * S);
        SantaHat(dl, ImVec2(logo.x + 6 * S, logo.y + 3 * S), 12 * S);
        break;
    case 2:
        Web(dl, ImVec2(b.x - R * 0.3f, a.y + R * 0.3f), 92 * S);
        if (!full) Pumpkin(dl, ImVec2(a.x + 74 * S, a.y - 12 * S), 19 * S);
        break;
    case 3: Branch(dl, ImVec2(b.x - R * 0.25f, a.y + (full ? 6 : 2) * S), 0.9f * S); break;
    case 5: {
        ImVec2 c(b.x - 58 * S, a.y + 40 * S);
        dl->AddCircleFilled(c, 15 * S, A(RGBA(122, 98, 214)), 32);
        dl->AddCircleFilled(ImVec2(c.x - 3 * S, c.y - 3 * S), 11 * S, A(RGBA(152, 130, 240, 0.6f)), 28);
        int v0 = dl->VtxBuffer.Size;
        dl->AddEllipse(c, ImVec2(26 * S, 7 * S), A(RGBA(214, 204, 255, 0.8f)), 0.f, 40, 1.8f * S);
        RotateVerts(dl, v0, c, -0.35f);
        break;
    }
    }
    dl->PopClipRect();
}

// ------------------------------------------------------------------ list: a column per section over the whole screen
void DrawMenuList(ImVec2 disp, float e, ImU32 bgCol) {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(disp);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, e);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (!g_open) fl |= ImGuiWindowFlags_NoInputs;
    ImGui::Begin("##zenmenu", nullptr, fl);
    static bool wasOpen = false;
    bool appear = g_open && (!wasOpen || ImGui::IsWindowAppearing());
    wasOpen = g_open;
    if (g_open && ImGui::IsWindowAppearing()) ImGui::SetWindowFocus();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float hang = g_cfg.menuDecor == 1 ? 16 * S : 0.f;       // room for the garland
    float headH = 58 * S + hang, gap = 10 * S, m = 14 * S;
    dl->AddRectFilled(ImVec2(0, 0), disp, A(WithAlpha(bgCol, g_cfg.opacity * 0.80f)));
    DecorInside(dl, ImVec2(0, 0), disp);

    // ---- header
    ImVec2 lp(m + 4 * S, 15 * S + hang);
    dl->AddRectFilled(lp, ImVec2(lp.x + 30 * S, lp.y + 30 * S), A(RGBA(6, 7, 9)), 9 * S);
    dl->AddRect(lp, ImVec2(lp.x + 30 * S, lp.y + 30 * S), A(Accent(0.35f)), 9 * S);
    dl->AddCircleFilled(ImVec2(lp.x + 15 * S, lp.y + 15 * S), 5 * S, A(RGBA(52, 211, 120)), 20);
    Text(dl, F_Title, ImVec2(lp.x + 42 * S, lp.y + 3 * S), C_TEXT, "ZenClient");
    float hx = lp.x + 42 * S + TextSize(F_Title, "ZenClient").x + 14 * S;
    float hw = disp.x * 0.5f - 170 * S - hx;        // the watermark stands in the middle
    if (hw > 60 * S) TextFit(dl, F_Small, ImVec2(hx, lp.y + 9 * S), C_DIM, "v" ZEN_VERSION "  ·  нажмите на заголовок, чтобы свернуть колонку  ·  Shift + колесо — вбок", hw);
    ImGui::SetCursorScreenPos(ImVec2(disp.x - m - 130 * S, 13 * S + hang));
    if (Button("lclose", "Закрыть", ImVec2(130 * S, 34 * S), false, F_Body)) UiSetMenuOpen(false);
    if (g_cfg.menuFold) {
        ImGui::SetCursorScreenPos(ImVec2(disp.x - m - 130 * S - 168 * S, 13 * S + hang));
        if (Button("lunfold", "Развернуть все", ImVec2(158 * S, 34 * S), false, F_Body)) { g_cfg.menuFold = 0; ConfigMarkDirty(); }
    }

    // ---- columns
    float barH = ThemePreviewActive() ? 58 * S : 0.f;
    float areaW = disp.x - 2 * m, areaH = disp.y - headH - m - barH, foldW = 46 * S, minW = std::max(g_cfg.menuColW, 280.f) * S;
    int openN = 0;
    for (int i = 0; i < kTabCount; ++i) openN += !(g_cfg.menuFold >> i & 1);
    float rest = areaW - (kTabCount - openN) * (foldW + gap) - (openN - 1) * gap;
    float colW = openN ? std::max(minW, rest / openN) : minW;
    colW = std::min(colW, 620 * S);
    float total = openN * colW + (kTabCount - openN) * foldW + (kTabCount - 1) * gap;
    bool scroll = total > areaW + 1.f;
    ImGui::SetCursorScreenPos(ImVec2(m, headH));
    ImGui::BeginChild("##cols", ImVec2(areaW, areaH), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_HorizontalScrollbar | (scroll ? 0 : ImGuiWindowFlags_NoScrollbar));
    ImVec2 o = ImGui::GetCursorScreenPos();
    float colH = areaH - (scroll ? 14 * S : 0.f);
    float x = o.x;
    static float dragX = 0.f, dragScroll = 0.f;
    for (int i = 0; i < kTabCount; ++i) {
        bool fold = g_cfg.menuFold >> i & 1;
        float t = Anim(ImHashStr("##fold") + i, fold ? 0.f : 1.f, 14.f);
        float w = foldW + (colW - foldW) * t;
        ImVec2 a(x, o.y + (1 - e) * (14 + 7 * i) * S), b(x + w, a.y + colH);
        if (appear && i == g_cfg.tab && scroll) ImGui::SetScrollX(std::clamp(a.x - o.x - (areaW - w) * 0.5f, 0.f, total - areaW));
        x += w + gap;
        bool visible = b.x > m - 40 * S && a.x < disp.x - m + 40 * S;
        if (visible) {
            dl = ImGui::GetWindowDrawList();
            float R = std::min(g_cfg.menuRadius, 18.f) * S;
            dl->AddRectFilled(a, b, A(WithAlpha(LerpCol(bgCol, IM_COL32_WHITE, 0.03f), g_cfg.opacity)), R);
            dl->AddRect(a, b, A(RGBA(255, 255, 255, 0.07f)), R);
            if (g_cfg.menuGlow) dl->AddRectFilledMultiColor(ImVec2(a.x + R, a.y), ImVec2(b.x - R, a.y + 2 * S), A(Accent(0.f)), A(Accent(0.8f)), A(Accent(0.8f)), A(Accent(0.f)));
            // header: a click folds the column, dragging moves the whole row
            char id[16]; snprintf(id, sizeof id, "##tab%d", i);
            ImGui::SetCursorScreenPos(a);
            bool click = ImGui::InvisibleButton(id, ImVec2(w, t < 0.5f ? colH : 48 * S));
            if (ImGui::IsItemActivated()) { dragX = ImGui::GetIO().MousePos.x; dragScroll = ImGui::GetScrollX(); }
            bool dragged = std::fabs(ImGui::GetIO().MousePos.x - dragX) > 6 * S && ImGui::GetActiveID() != 0;
            if (ImGui::IsItemActive() && ImGui::IsMouseDown(0) && dragged) ImGui::SetScrollX(dragScroll - (ImGui::GetIO().MousePos.x - dragX));
            if (click && !(std::fabs(ImGui::GetIO().MousePos.x - dragX) > 6 * S && ImGui::GetIO().MouseReleased[0])) { g_cfg.menuFold ^= 1 << i; g_cfg.tab = i; ConfigMarkDirty(); }
            float hv = Anim(ImHashStr(id), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
            ImU32 ic = LerpCol(Accent(), C_TEXT, hv * 0.3f);
            if (t < 0.5f) {
                DrawIcon(dl, kTabs[i].icon, ImVec2(a.x + w * 0.5f, a.y + 24 * S), 8 * S, A(ic));
                int v0 = dl->VtxBuffer.Size;
                ImVec2 ts = TextSize(F_Semi, kTabs[i].name), c(a.x + w * 0.5f, a.y + 50 * S + ts.x * 0.5f);
                Text(dl, F_Semi, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), LerpCol(C_DIM, C_TEXT, hv), kTabs[i].name);
                RotateVerts(dl, v0, c, -IM_PI * 0.5f);
            } else {
                float tx = a.x + (g_cfg.menuIcons ? 42 : 16) * S;
                if (g_cfg.menuIcons) DrawIcon(dl, kTabs[i].icon, ImVec2(a.x + 24 * S, a.y + 24 * S), 8 * S, A(ic));
                TextFit(dl, F_Title, ImVec2(tx, a.y + (48 * S - F_Title->FontSize) * 0.5f), C_TEXT, kTabs[i].name, w - 60 * S);
                dl->AddLine(ImVec2(a.x + 12 * S, a.y + 48 * S), ImVec2(b.x - 12 * S, a.y + 48 * S), A(RGBA(255, 255, 255, 0.05f)));
                ImGui::SetCursorScreenPos(ImVec2(a.x + 10 * S, a.y + 56 * S));
                char cid[16]; snprintf(cid, sizeof cid, "##col%d", i);
                ImGui::PushStyleVar(ImGuiStyleVar_Alpha, e * t);
                float sa = g_alpha;
                g_alpha = sa * std::clamp(t * 2 - 1, 0.f, 1.f);
                ImGui::BeginChild(cid, ImVec2(w - 16 * S, std::max(40 * S, colH - 64 * S)), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
                ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8 * S, 4 * S));
                DrawTab(i);
                ImGui::Dummy(ImVec2(0, 8 * S));
                ImGui::PopStyleVar();
                ImGuiWindow* cw = ImGui::GetCurrentWindow();       // a column never scrolls sideways, the row does
                for (ImVec2* q : {&cw->DC.CursorMaxPos, &cw->DC.IdealMaxPos}) q->x = std::min(q->x, cw->WorkRect.Max.x);
                ImGui::EndChild();
                g_alpha = sa;
                ImGui::PopStyleVar();
            }
        }
    }
    // the full width, also when the last columns were not drawn
    ImGui::SetCursorScreenPos(ImVec2(o.x + total - 1.f, o.y));
    ImGui::Dummy(ImVec2(1.f, 1.f));
    ImGui::EndChild();
    dl = ImGui::GetWindowDrawList();
    DecorFrame(dl, ImVec2(0, 0), disp, 0.f, lp, true);
    if (barH > 0) { float bw = std::min(700 * S, disp.x - 2 * m); PreviewBar(ImVec2((disp.x - bw) * 0.5f, disp.y - barH), bw, 48 * S); }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    g_alpha = 1.f;
}
