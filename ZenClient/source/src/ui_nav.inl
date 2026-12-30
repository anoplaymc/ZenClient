// ZenClient - tabs: the navigator, the escapes, the ghost; and what they draw in the world of the game.
// Included from ui.cpp inside its anonymous namespace. The logic is in nav.hpp, the game side in features_nav.inl.

using world::P3;
struct NavView {                             // a copy for this frame, so that nothing is drawn under the lock
    bool live = false, building = false, mesh = false, hiding = false, ghostOn = false, ghostHas = false, ghostOver = false, aheadOk = false, run = false;
    int nodes = 0, floorRev = -1, state = 0, from = 0, held = -1;
    float metres = 0, ahead = 0, recorded = 0, yaw = 0;
    P3 me; nav::Camera cam; nav::Turn turn; nav::Pose ghost; nav::Facts facts; nav::Advice advice;
    std::string goal, ghostName;
    std::vector<P3> path, hides, trail, floor;
    std::vector<nav::FoeView> foes; std::vector<guide::Thing> things; std::vector<int> uses; std::vector<nav::GhostInfo> ghosts; std::vector<world::Mark> marks;
} g_nv;
int g_navSub = 0, g_escSee = -1;
std::string g_ghostSel;
char g_ghostName[81] = "";

void NavRead() {
    NavView& v = g_nv;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); v.run = g_snap.inGame && !g_snap.inPause; }
    { std::lock_guard<std::mutex> lk(world::g_world.m); v.me = world::g_world.me; v.yaw = world::g_world.yaw; v.marks = world::g_world.marks; }
    std::lock_guard<std::mutex> lk(nav::g_nav.m);
    const auto& s = nav::g_nav;
    v.live = s.live; v.building = s.building; v.mesh = s.mesh; v.nodes = s.nodes; v.hiding = s.hiding; v.state = s.state; v.from = s.from; v.held = s.held; v.metres = s.metres; v.turn = s.turn;
    v.ghostOn = s.ghostOn; v.ghostHas = s.ghostHas; v.ghostOver = s.ghostOver; v.aheadOk = s.aheadOk; v.ahead = s.ahead; v.recorded = s.recorded; v.ghost = s.ghost; v.cam = s.cam;
    v.goal = s.goal; v.ghostName = s.ghostName; v.path = s.path; v.hides = s.hides; v.trail = s.trail; v.foes = s.foes; v.things = s.things; v.uses = s.uses; v.ghosts = s.ghosts;
    v.facts = s.facts; v.advice = s.advice;
    if (v.floorRev != s.floorRev) { v.floorRev = s.floorRev; v.floor = s.floor; }
}

ImU32 StateCol(int s) {
    switch (s) {
    case nav::FS_Chase: return RGBA(255, 78, 92);
    case nav::FS_Search: case nav::FS_Sound: return RGBA(255, 184, 72);
    case nav::FS_Blind: case nav::FS_Down: return RGBA(120, 200, 255);
    case nav::FS_Patrol: case nav::FS_Idle: return RGBA(126, 214, 150);
    }
    return RGBA(200, 205, 214);
}
ImU32 FoeCol(const nav::FoeView& f) { return g_cfg.foeStateCol && f.state != nav::FS_None ? StateCol(f.state) : Col3(g_cfg.espNpcCol); }
bool MainFoe(int type) { return type <= 3 || type == 6; }

// ================================================================== in the world
ImVec2 g_eye;                                // size of the screen
P3 Up(P3 p, float h) { p.y += h; return p; }
P3 Side(P3 p, float yaw, float along, float across) { float s = std::sin(yaw), c = std::cos(yaw); return {p.x + s * along + c * across, p.y, p.z + c * along - s * across}; }
void WPoly(ImDrawList* dl, const P3* v, int n, ImU32 col) {
    float o[34][2]; ImVec2 q[34];
    if (n > 32) return;
    const int k = g_nv.cam.Poly(v, n, o);
    if (k < 3) return;
    float area = 0;
    for (int i = 0; i < k; ++i) { q[i] = ImVec2(std::clamp(o[i][0], -8.f, 9.f) * g_eye.x, std::clamp(o[i][1], -8.f, 9.f) * g_eye.y); }
    for (int i = 0; i < k; ++i) { ImVec2 a = q[i], b = q[(i + 1) % k]; area += a.x * b.y - b.x * a.y; }
    if (std::fabs(area) < 1.f) return;
    if (area < 0) std::reverse(q, q + k);                    // ImGui smooths the outer side only when it goes clockwise
    dl->AddConvexPolyFilled(q, k, col);
}
void WLine(ImDrawList* dl, P3 a, P3 b, ImU32 col, float th) {
    P3 u = g_nv.cam.View(a), v = g_nv.cam.View(b);
    const float cut = 0.12f;
    if (!g_nv.cam.ok || (u.z < cut && v.z < cut)) return;
    auto mix = [&](P3 p, P3 q) { float k = (cut - p.z) / (q.z - p.z); return P3{p.x + (q.x - p.x) * k, p.y + (q.y - p.y) * k, cut}; };
    if (u.z < cut) u = mix(u, v); else if (v.z < cut) v = mix(v, u);
    auto at = [&](P3 p) { return ImVec2(std::clamp(0.5f + p.x / p.z / g_nv.cam.tx * 0.5f, -8.f, 9.f) * g_eye.x, std::clamp(0.5f - p.y / p.z / g_nv.cam.ty * 0.5f, -8.f, 9.f) * g_eye.y); };
    dl->AddLine(at(u), at(v), col, th);
}
bool WPoint(P3 p, ImVec2& out) { float x, y; if (!g_nv.cam.Point(p, x, y) || x < -0.3f || x > 1.3f || y < -0.5f || y > 1.5f) return false; out = ImVec2(x * g_eye.x, y * g_eye.y); return true; }
void WRing(ImDrawList* dl, P3 c, float r, ImU32 col, float th, int n = 28) { for (int i = 0; i < n; ++i) { float a = i * 2 * IM_PI / n, b = (i + 1) * 2 * IM_PI / n; WLine(dl, {c.x + r * std::cos(a), c.y, c.z + r * std::sin(a)}, {c.x + r * std::cos(b), c.y, c.z + r * std::sin(b)}, col, th); } }
void WDisc(ImDrawList* dl, P3 c, float r, ImU32 col, int n = 14) { P3 v[32]; for (int i = 0; i < n; ++i) { float a = i * 2 * IM_PI / n; v[i] = {c.x + r * std::cos(a), c.y, c.z + r * std::sin(a)}; } WPoly(dl, v, n, col); }
void WBeam(ImDrawList* dl, P3 p, float h, ImU32 col, float th) { for (int i = 0; i < 8; ++i) WLine(dl, Up(p, h * i / 8), Up(p, h * (i + 1) / 8), WithAlpha(col, 1 - i / 8.f), th); }

// A small plate with a text over a place.
void WTag(ImDrawList* dl, ImVec2 at, const std::string& t, ImU32 col, float k, bool dot) {
    const float fs = F_Small->FontSize * k, pad = 7 * S * k, d = dot ? 11 * S * k : 0; ImVec2 ts = F_Small->CalcTextSizeA(fs, FLT_MAX, 0, t.c_str());
    ImVec2 a(at.x - (ts.x + d) * 0.5f - pad, at.y - ts.y - pad * 0.8f), b(at.x + (ts.x + d) * 0.5f + pad, at.y);
    dl->AddRectFilled(a, b, A(RGBA(12, 14, 18, 0.80f)), 6 * S * k);
    dl->AddRect(a, b, A(WithAlpha(col, 0.55f)), 6 * S * k);
    if (dot) dl->AddCircleFilled(ImVec2(a.x + pad + 3 * S * k, (a.y + b.y) * 0.5f), 3 * S * k, A(col), 12);
    dl->AddText(F_Small, fs, ImVec2(a.x + pad + d, a.y + pad * 0.4f), A(C_TEXT), t.c_str());
}

ImU32 NavCol() { return g_cfg.navAccent ? Accent() : Col3(g_cfg.navCol); }
// The way: the marks run towards the goal, fade in under the feet and out in the distance.
void DrawWay(ImDrawList* dl, const std::vector<P3>& path) {
    const Config& c = g_cfg;
    const ImU32 col = NavCol();
    const float w = c.navWidth, gap = c.navStyle == 0 ? 0.95f : c.navStyle == 2 ? 0.55f : 0.45f, all = std::min(nav::Length(path), c.navFar), run = std::fmod(g_time * c.navSpeed * 1.6f, gap);
    static float phase = 0; phase = run;
    auto fade = [&](float d) { return std::clamp((d - 0.5f) / 1.2f, 0.f, 1.f) * std::clamp((all - d) / std::max(3.f, all * 0.35f), all >= c.navFar - 0.01f ? 0.f : 0.45f, 1.f); };
    if (c.navStyle == 0 || c.navStyle == 2) {
        // points every `gap` metres, moved by the phase
        float left = phase, done = 0;
        for (size_t i = 1; i < path.size() && done < all; ++i) {
            const P3 a = path[i - 1], b = path[i]; const float d = world::Dist(a, b), yaw = std::atan2(b.x - a.x, b.z - a.z);
            if (d < 0.001f) continue;
            for (; left <= d; left += gap) {
                const float k = left / d, f = fade(done + left);
                if (f <= 0.01f) continue;
                P3 p{a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k + 0.06f, a.z + (b.z - a.z) * k};
                if (c.navStyle == 2) { WDisc(dl, p, 0.09f * w, A(WithAlpha(col, f))); continue; }
                const float s = 0.24f * w;
                P3 l[4] = {Side(p, yaw, s, 0), Side(p, yaw, -s * 0.35f, s), Side(p, yaw, -s * 0.95f, s), Side(p, yaw, s * 0.4f, 0)}, r[4] = {Side(p, yaw, s, 0), Side(p, yaw, -s * 0.35f, -s), Side(p, yaw, -s * 0.95f, -s), Side(p, yaw, s * 0.4f, 0)};
                WPoly(dl, l, 4, A(WithAlpha(col, f))); WPoly(dl, r, 4, A(WithAlpha(col, f)));
            }
            left -= d; done += d;
        }
        return;
    }
    const auto v = nav::Resample(path, 0.45f, all);
    for (size_t i = 1; i < v.size(); ++i) {
        const P3 a = Up(v[i - 1], 0.05f), b = Up(v[i], 0.05f); const float d = i * 0.45f, f = fade(d), yaw = std::atan2(b.x - a.x, b.z - a.z), h = 0.13f * w;
        if (f <= 0.01f) continue;
        const float wave = c.navSpeed > 0.01f ? 0.55f + 0.45f * std::sin(d * 1.4f - g_time * c.navSpeed * 4) : 1.f;
        if (c.navStyle == 3) { WLine(dl, a, b, A(WithAlpha(col, f * (0.6f + 0.4f * wave))), 2.6f * S * w); continue; }
        P3 q[4] = {Side(a, yaw, 0, -h), Side(b, yaw, 0, -h), Side(b, yaw, 0, h), Side(a, yaw, 0, h)};
        WPoly(dl, q, 4, A(WithAlpha(col, f * (0.35f + 0.5f * wave))));
    }
}
void DrawFoePlans(ImDrawList* dl) {
    const Config& c = g_cfg;
    for (auto& f : g_nv.foes) {
        if (f.dist > c.foeFar || (c.foeMain && !MainFoe(f.type))) continue;
        const ImU32 col = FoeCol(f); const float dim = std::clamp((c.foeFar - f.dist) / 4.f, 0.f, 1.f), sa = g_alpha;
        g_alpha = sa * c.foeAlpha * dim;
        if (c.foeLook) {
            P3 fan[12]; fan[0] = Up(f.p, 0.06f);
            for (int i = 0; i < 11; ++i) { float a = f.yaw + (i - 5) * 0.115f; fan[i + 1] = {f.p.x + std::sin(a) * 4.5f, f.p.y + 0.06f, f.p.z + std::cos(a) * 4.5f}; }
            WPoly(dl, fan, 12, A(WithAlpha(col, 0.22f)));
            WLine(dl, fan[0], fan[1], A(WithAlpha(col, 0.7f)), 1.6f * S); WLine(dl, fan[0], fan[11], A(WithAlpha(col, 0.7f)), 1.6f * S);
        }
        if (c.foeWay && f.goes) {
            const auto v = f.path.size() > 1 ? nav::Resample(f.path, 0.4f, 60.f) : nav::Resample({f.p, f.to}, 0.4f, 60.f);
            const bool sure = f.path.size() > 1; const float run = std::fmod(g_time * 2.2f, 3.f);         // dashes that run the way the enemy goes; a straight guess is thinner
            for (size_t i = 1; i < v.size(); ++i) if (std::fmod((float)i - run + 300, 3.f) < 1.9f) WLine(dl, Up(v[i - 1], 0.08f), Up(v[i], 0.08f), A(WithAlpha(col, sure ? 0.95f : 0.45f)), (sure ? 3.f : 1.6f) * S);
        }
        if (c.foeWay && c.foeDest && f.goes) {
            const float pulse = std::fmod(g_time * 0.8f, 1.f);
            WRing(dl, Up(f.to, 0.05f), 0.35f, A(col), 2 * S, 20); WRing(dl, Up(f.to, 0.05f), 0.35f + 0.5f * pulse, A(WithAlpha(col, 1 - pulse)), 1.4f * S, 20);
            WLine(dl, f.to, Up(f.to, 1.3f), A(col), 2 * S);
            P3 flag[3] = {Up(f.to, 1.3f), Up(f.to, 0.9f), Up(f.to, 1.1f)};
            const P3 r = g_nv.cam.r; flag[2].x += r.x * 0.45f; flag[2].z += r.z * 0.45f;        // turned to the player
            WPoly(dl, flag, 3, A(col));
        }
        ImVec2 at;
        if (c.foeState && WPoint(Up(f.p, 2.15f), at)) {
            std::string t = f.label; if (f.state != nav::FS_None) t += std::string(" · ") + nav::kFoeStates[f.state];
            t += " · " + Metres(f.dist);
            g_alpha = sa * dim * std::max(0.6f, c.foeAlpha);
            WTag(dl, at, t, col, std::clamp(1.15f - f.dist / 60.f, 0.8f, 1.1f), true);
        }
        g_alpha = sa;
    }
}
void DrawHides(ImDrawList* dl) {
    const Config& c = g_cfg; const ImU32 col = Col3(c.hideCol);
    for (auto& p : g_nv.hides) {
        const float d = world::Dist(p, g_nv.me);
        if (d > c.hideFar) continue;
        ImVec2 at; const float sa = g_alpha; g_alpha *= std::clamp((c.hideFar - d) / 3.f, 0.f, 1.f);
        if (WPoint(Up(p, 0.6f), at)) {
            const float k = std::clamp(1.2f - d / 30.f, 0.75f, 1.1f), r = 13 * S * k;
            dl->AddCircleFilled(at, r, A(RGBA(12, 14, 18, 0.72f)), 24); dl->AddCircle(at, r, A(col), 24, 1.8f * S);
            DrawIcon(dl, IC_HIDE, at, 7 * S * k, A(col));
            std::string t = Metres(d); ImVec2 ts = TextSize(F_Small, t.c_str());
            Text(dl, F_Small, ImVec2(at.x - ts.x * 0.5f + 1, at.y + r + 4 * S), RGBA(0, 0, 0, 0.8f), t.c_str()); Text(dl, F_Small, ImVec2(at.x - ts.x * 0.5f, at.y + r + 3 * S), IM_COL32_WHITE, t.c_str());
        }
        g_alpha = sa;
    }
}
ImU32 GhostCol() { return g_cfg.ghostAccent ? Accent() : Col3(g_cfg.ghostCol); }
void DrawGhost(ImDrawList* dl) {
    const Config& c = g_cfg; const ImU32 col = GhostCol(); const nav::Pose g = g_nv.ghost;
    const float d = world::Dist(g.p, g_nv.me), sa = g_alpha;
    g_alpha = sa * c.ghostAlpha * std::clamp((d - 0.6f) / 1.2f, 0.12f, 1.f);                     // not in the face of the one who catches it up
    for (size_t i = 1; i < g_nv.trail.size(); ++i) WLine(dl, Up(g_nv.trail[i - 1], 0.07f), Up(g_nv.trail[i], 0.07f), A(WithAlpha(col, 1 - (float)i / g_nv.trail.size())), 3 * S);
    const float bob = std::sin(g_time * 3) * 0.03f;
    P3 foot = Up(g.p, 0.03f), top = Up(g.p, 1.72f + bob); ImVec2 a, b;
    WRing(dl, foot, 0.34f, A(col), 1.8f * S, 22);
    P3 dir[3] = {Side(foot, g.yaw, 0.72f, 0), Side(foot, g.yaw, 0.42f, 0.17f), Side(foot, g.yaw, 0.42f, -0.17f)}; WPoly(dl, dir, 3, A(col));
    const bool seen = WPoint(foot, a) && WPoint(top, b);
    if (seen && c.ghostLook == 0) {
        const float h = a.y - b.y, x = (a.x + b.x) * 0.5f, hr = h * 0.085f, w = h * 0.155f;
        if (h > 4 * S && h < g_eye.y * 3) {
            const float sy = b.y + hr * 2.5f;
            SoftSpot(dl, ImVec2(x, (a.y + b.y) * 0.5f), h * 0.42f, h * 0.62f, A(WithAlpha(col, 0.20f)));
            dl->AddCircleFilled(ImVec2(x, b.y + hr), hr, A(WithAlpha(col, 0.85f)), 24);
            dl->PathLineTo(ImVec2(x - w * 0.62f, a.y)); dl->PathLineTo(ImVec2(x - w, sy + hr * 1.6f));             // shoulders, then narrower to the feet
            dl->PathArcTo(ImVec2(x - w + hr * 1.3f, sy + hr * 1.3f), hr * 1.3f, IM_PI, IM_PI * 1.5f, 8); dl->PathArcTo(ImVec2(x + w - hr * 1.3f, sy + hr * 1.3f), hr * 1.3f, IM_PI * 1.5f, IM_PI * 2, 8);
            dl->PathLineTo(ImVec2(x + w * 0.62f, a.y));
            dl->PathFillConvex(A(WithAlpha(col, 0.55f)));
        }
    } else if (c.ghostLook == 1) WBeam(dl, foot, 2.6f, A(col), 5 * S);
    else if (seen && c.ghostLook == 2) {
        ImVec2 o(a.x + (b.x - a.x) * 0.65f, a.y + (b.y - a.y) * 0.65f); const float r = std::clamp((a.y - b.y) * 0.14f, 3 * S, 90 * S);
        SoftSpot(dl, o, r * 3, r * 3, A(WithAlpha(col, 0.45f))); dl->AddCircleFilled(o, r, A(col), 28); dl->AddCircleFilled(ImVec2(o.x - r * 0.25f, o.y - r * 0.3f), r * 0.35f, A(RGBA(255, 255, 255, 0.7f)), 16);
    }
    g_alpha = sa;
    if (c.ghostLabel && d > 1.5f && WPoint(Up(g.p, 2.0f), b)) WTag(dl, b, g_nv.ghostName + " · " + Metres(d), col, 0.95f, false);
}

void DrawNav(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg;
    g_eye = disp;
    static float vis = 0.f, way = 0.f;
    static std::vector<P3> last;                             // the way stays while it fades out
    const bool on = g_nv.live && g_nv.run && g_nv.cam.ok && !g_open && !c.cleanScreen && !g_disclaimerOpen, path = on && c.navOn && g_nv.state == nav::PS_Found && g_nv.path.size() > 1;
    vis = Approach(vis, on ? 1.f : 0.f, 12.f); way = Approach(way, path ? 1.f : 0.f, 9.f);
    if (path) last = g_nv.path;
    if (vis <= 0.01f || !g_nv.cam.ok) return;
    const float sa = g_alpha;
    if (c.hideShow || g_nv.hiding) { g_alpha = vis; DrawHides(dl); }
    if (c.foeWay || c.foeLook || c.foeState) { g_alpha = vis; DrawFoePlans(dl); }
    if (way > 0.01f && last.size() > 1) {
        g_alpha = vis * way * c.navAlpha;
        DrawWay(dl, last);
        if (c.navEnd) {
            const P3 e = last.back(); const ImU32 col = NavCol(); const float p = std::fmod(g_time * 0.7f, 1.f);
            WDisc(dl, Up(e, 0.05f), 0.30f, A(WithAlpha(col, 0.35f)), 20); WRing(dl, Up(e, 0.05f), 0.30f, A(col), 2.2f * S); WRing(dl, Up(e, 0.05f), 0.30f + 0.7f * p, A(WithAlpha(col, 1 - p)), 1.6f * S);
            WBeam(dl, e, 2.4f, A(col), 3.5f * S);
        }
    }
    if (c.ghostOn && g_nv.ghostOn) { g_alpha = vis; DrawGhost(dl); }
    g_alpha = sa;
}

// ================================================================== the tabs
// A plate at the top of a tab: a title, a line under it, a number on the right.
void NavHead(const std::string& big, const std::string& small, const std::string& right, bool active) {
    ImDrawList* dl = ImGui::GetWindowDrawList(); const float w = ImGui::GetContentRegionAvail().x, pad = 16 * S; ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + 66 * S);
    Card(dl, p, b, 0.f, active, 11.f);
    const float rw = right.empty() ? 0 : TextSize(F_Title, right.c_str()).x + 14 * S;
    TextFit(dl, F_Semi, ImVec2(p.x + pad, p.y + 13 * S), C_TEXT, big, w - pad * 2 - rw); TextFit(dl, F_Small, ImVec2(p.x + pad, p.y + 38 * S), C_DIM, small, w - pad * 2 - rw);
    if (rw) Text(dl, F_Title, ImVec2(b.x - pad - rw + 14 * S, p.y + (66 * S - F_Title->FontSize) * 0.5f), Accent(), right.c_str());
    ImGui::Dummy(ImVec2(w, 66 * S)); ImGui::Dummy(ImVec2(w, RowGap()));
}
std::string FloorState() {
    if (!g_nv.live) return "Дом изучается сам, как только начнётся забег";
    if (!g_nv.mesh) return "Игра не отвечает о своём поле: путь строится только по местам, где вы уже ходили";
    char b[96]; snprintf(b, sizeof b, g_nv.building ? "Изучаю дом: найдено %d клеток пола" : "Дом изучен: %d клеток пола", g_nv.nodes); return b;
}

void TabNavi() {
    Config& c = g_cfg;
    const bool have = g_nv.live && g_nv.from != nav::GF_None && !g_nv.goal.empty();
    static const char* const froms[] = {"", "цель из «Поиска»", "шаг маршрута", "помощник побега", "укрытие"};
    std::string big = !have ? (g_nv.live ? "Цель не выбрана" : "Забег не идёт") : g_nv.goal, small = have ? (g_nv.state == nav::PS_Found ? std::string("Путь найден · ") + froms[g_nv.from] : g_nv.state == nav::PS_NoWay ? "Пути по известному полу нет: сундук, люк или закрытая часть дома" : "Ищу путь…") : FloorState();
    NavHead(big, small, have && g_nv.state == nav::PS_Found ? Metres(g_nv.metres) : "", have && g_nv.state == nav::PS_Found);
    switch (ButtonLine("nvb", {g_nv.hiding ? "Отменить укрытие" : "В укрытие!", "Выбрать предмет", "Маршруты"}, 0)) {
    case 0: ActionNav(NA_Hide); break;
    case 1: c.tab = kTabFind; ConfigMarkDirty(); break;
    case 2: c.tab = kTabRoute; ConfigMarkDirty(); break;
    }
    SegRow("nvsub", nullptr, &g_navSub, {"Путь", "Враги", "Укрытия"});
    if (g_navSub == 0) {
        ToggleRow("nvon", "Путь к цели на полу", "Стрелки ведут по дому к предмету, шагу маршрута, выходу или укрытию: по лестницам и вокруг стен", &c.navOn);
        ToggleRow("nvav", "Обходить врагов", "Если есть другая дорога, путь пройдёт подальше от них", &c.navAvoid);
        if (c.navAvoid) SliderRow("nvar", "Обходить за", &c.navAvoidR, 3.f, 20.f, "%.0f м");
        SectionLabel("ВИД");
        SegRow("nvst", "Как рисовать", &c.navStyle, {"Стрелки", "Лента", "Точки", "Линия"});
        ToggleRow("nvac", "Цветом акцента", nullptr, &c.navAccent, true);
        if (!c.navAccent) ColorRow("nvcl", "Цвет", c.navCol);
        ToggleRow("nven", "Столб света у цели", nullptr, &c.navEnd, true);
        PctRow("nvwd", "Ширина", &c.navWidth, 0.5f, 2.5f);
        PctRow("nval", "Непрозрачность", &c.navAlpha, 0.2f, 1.f);
        PctRow("nvsp", "Скорость движения", &c.navSpeed, 0.f, 3.f);
        SliderRow("nvfr", "Сколько пути видно", &c.navFar, 8.f, 120.f, "%.0f м");
        BindRow(BA_Navi);
        Note(("" + FloorState() + ". Путь не знает о запертых дверях: игра считает дверной проём проходимым.").c_str());
        if (g_nv.live && Button("nvrb", "Изучить дом заново", ImVec2(210 * S, 36 * S), false, F_Body)) ActionNav(NA_Rebuild);
    } else if (g_navSub == 1) {
        ToggleRow("foew", "Куда идут враги", "Их путь по дому бегущей линией: видно, где они окажутся", &c.foeWay);
        ToggleRow("foed", "Флажок в конце пути", nullptr, &c.foeDest, true);
        ToggleRow("foel", "Куда смотрят", "Клин на полу перед врагом. Он показывает направление, а не точную дальность зрения", &c.foeLook);
        ToggleRow("foes", "Что делают", "Подпись над врагом: обходит, идёт на шум, ищет, гонится", &c.foeState);
        SectionLabel("НАСТРОЙКА");
        ToggleRow("foem", "Только главные враги", "Гренни, дед, Слендрина, паучиха и робот. Без крыс, ворон и пауков", &c.foeMain);
        ToggleRow("foec", "Цвет по состоянию", "Зелёный — спокоен, жёлтый — ищет, красный — гонится", &c.foeStateCol);
        SliderRow("foef", "Дальность", &c.foeFar, 8.f, 150.f, "%.0f м");
        PctRow("foea", "Непрозрачность", &c.foeAlpha, 0.2f, 1.f);
        BindRow(BA_FoeWays);
        if (!g_nv.foes.empty()) {
            SectionLabel("СЕЙЧАС");
            ImDrawList* dl = ImGui::GetWindowDrawList();
            auto v = g_nv.foes; std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.dist < b.dist; });
            for (size_t i = 0; i < v.size() && i < 8; ++i) {
                const float w = ImGui::GetContentRegionAvail().x, h = RowH(38); ImVec2 p = ImGui::GetCursorScreenPos(); std::string d = DistText(v[i].dist, v[i].p.y - g_nv.me.y); const float dw = TextSize(F_Small, d.c_str()).x;
                Card(dl, p, ImVec2(p.x + w, p.y + h)); dl->AddCircleFilled(ImVec2(p.x + 16 * S, p.y + h * 0.5f), 4 * S, A(StateCol(v[i].state)), 14);
                TextFit(dl, F_Body, ImVec2(p.x + 30 * S, p.y + (h - F_Body->FontSize) * 0.5f), C_TEXT, v[i].label + (v[i].state ? std::string(" — ") + nav::kFoeStates[v[i].state] : ""), w - dw - 56 * S);
                Text(dl, F_Small, ImVec2(p.x + w - 14 * S - dw, p.y + (h - F_Small->FontSize) * 0.5f), DangerCol(v[i].dist), d.c_str());
                ImGui::Dummy(ImVec2(w, h)); ImGui::Dummy(ImVec2(w, RowGap() * 0.5f));
            }
        }
    } else {
        ToggleRow("hdsh", "Показывать укрытия", "Шкафы и другие места, где можно спрятаться, видны сквозь стены", &c.hideShow);
        SliderRow("hdfr", "Дальность", &c.hideFar, 4.f, 60.f, "%.0f м");
        ColorRow("hdcl", "Цвет", c.hideCol);
        BindRow(BA_HideWay);
        char b[128]; snprintf(b, sizeof b, "Укрытий на уровне: %d. ", (int)g_nv.hides.size());
        Note((std::string(g_nv.live ? b : "") + "«В укрытие!» ведёт к ближайшему укрытию в обход врагов и само гаснет, когда вы дошли. Удобнее всего на клавише.").c_str());
    }
}

// ---------------------------------------------------------------- the escapes
void TabEscape() {
    Config& c = g_cfg; const nav::Facts& f = g_nv.facts;
    ImDrawList* dl = ImGui::GetWindowDrawList(); const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    NavHead(!f.live ? "Забег не идёт" : nav::AdviceText(g_nv.advice).empty() ? "Выберите выход" : nav::AdviceText(g_nv.advice), !f.live ? "Во время забега здесь видно, что уже сделано у каждого выхода и что делать дальше" : g_nv.advice.kind == nav::AD_Search ? "Этого предмета сейчас не видно на уровне: он в чьих-то руках, внутри чего-то или ещё не появился" : "Самое полезное, что можно сделать сейчас", "", f.live);
    ToggleRow("ehon", "Помощник побега", "Сам выбирает следующее дело и ведёт к нему: взять предмет, потом отнести куда нужно", &c.escHelp);
    // ---- cards of the exits
    SectionLabel("ВЫХОДЫ");
    const int cols = w > 560 * S ? 3 : 2, shown = f.live ? (g_nv.advice.exit >= 0 ? g_nv.advice.exit : nav::BestExit(f)) : -1;
    ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * (cols - 1)) / cols, 62 * S);
    for (int i = 0; i <= nav::EX_Count; ++i) {
        ImVec2 a(g.x + (i % cols) * (cell.x + gap), g.y + (i / cols) * (cell.y + gap)), b(a.x + cell.x, a.y + cell.y);
        ImGui::SetCursorScreenPos(a); ImGui::PushID(8000 + i);
        if (ImGui::InvisibleButton("##exit", cell)) { c.escExit = i; g_escSee = i ? i - 1 : -1; ConfigMarkDirty(); }
        const float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f), k = Anim(ImGui::GetID("on"), c.escExit == i ? 1.f : 0.f, 14.f);
        int d = 0, all = 0; if (i && f.live) nav::Count(f, i - 1, d, all);
        const float part = Anim(ImGui::GetID("bar"), all ? (float)d / all : 0.f, 6.f);
        ImGui::PopID();
        dl->AddRectFilled(a, b, A(LerpCol(CardCol(hv), AccentMix(0.f), k * 0.22f)), CardR(-1)); dl->AddRect(a, b, A(LerpCol(LerpCol(Edge(), Accent(0.4f), hv), Accent(0.85f), k)), CardR(-1));
        TextFit(dl, F_Semi, ImVec2(a.x + 14 * S, a.y + 11 * S), C_TEXT, i ? nav::kExitNames[i - 1] : "Лучший сейчас", cell.x - 28 * S);
        std::string t = !i ? (shown >= 0 ? std::string(nav::kExitNames[shown]) : "выберу во время забега") : f.live ? std::to_string(d) + " из " + std::to_string(all) : "нет забега";
        TextFit(dl, F_Small, ImVec2(a.x + 14 * S, a.y + 32 * S), d && d == all ? Accent() : C_DIM, t, cell.x - 28 * S);
        if (i) { dl->AddRectFilled(ImVec2(a.x + 14 * S, b.y - 8 * S), ImVec2(b.x - 14 * S, b.y - 5 * S), A(RGBA(255, 255, 255, 0.08f)), 2 * S); if (part > 0.01f) dl->AddRectFilled(ImVec2(a.x + 14 * S, b.y - 8 * S), ImVec2(a.x + 14 * S + (cell.x - 28 * S) * part, b.y - 5 * S), A(Accent()), 2 * S); }
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (nav::EX_Count + cols) / cols * (cell.y + gap))); ImGui::Dummy(ImVec2(w, 2 * S));
    // ---- the steps
    int ex = c.escExit ? c.escExit - 1 : shown >= 0 ? shown : 0;
    SectionLabel("ЧТО НУЖНО СДЕЛАТЬ");
    for (int i = 0; i < nav::kStepCount; ++i) {
        const nav::StepDef& s = nav::kSteps[i];
        if (s.exit != ex || (f.live && !s.extra && !nav::Needed(f, i))) continue;
        std::string what; int find = -1;
        for (auto k : s.item) if (k) { int it = guide::ItemOfKey(k); if (it < 0) continue; what += (what.empty() ? "" : " или ") + std::string(kGameItems[it].name); if (find < 0) find = it; }
        const bool done = f.live && f.known[i] && f.done[i], can = !f.live || nav::Ready(f, i), now = f.live && g_nv.advice.step == i;
        if (what.empty()) what = "руками"; if (s.extra) what += " · дополнительно"; if (f.live && !done && !can) what += " · сначала предыдущее"; if (f.live && !f.known[i]) what += " · состояние неизвестно";
        const float h = RowH(48), bw = 96 * S; ImVec2 p = ImGui::GetCursorScreenPos(); const bool lead = find >= 0 && !done;
        Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, now, 11.f);
        const ImVec2 o(p.x + 22 * S, p.y + h * 0.5f);
        if (done) { dl->AddCircleFilled(o, 9 * S, A(Accent()), 24); DrawIcon(dl, IC_CHECK, o, 7 * S, A(OnAccent())); } else dl->AddCircle(o, 8.5f * S, A(now ? Accent() : RGBA(255, 255, 255, can ? 0.35f : 0.15f)), 24, 1.6f * S);
        const float tw = w - 42 * S - (lead ? bw + 20 * S : 14 * S);
        TextFit(dl, F_Semi, ImVec2(p.x + 42 * S, p.y + 8 * S), done ? C_DIM : C_TEXT, s.name, tw); TextFit(dl, F_Small, ImVec2(p.x + 42 * S, p.y + 28 * S), done ? C_FAINT : C_DIM, what, tw);
        if (lead) { ImGui::PushID(8100 + i); ImGui::SetCursorScreenPos(ImVec2(p.x + w - bw - 8 * S, p.y + (h - 32 * S) * 0.5f)); if (Button("find", "Найти", ImVec2(bw, 32 * S), false, F_Body)) ActionGuide(GA_Find, find); ImGui::PopID(); }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h)); ImGui::Dummy(ImVec2(w, RowGap() * 0.7f));
    }
    if (g_nv.held >= 0) {
        std::string t = std::string("В руках: ") + kGameItems[g_nv.held].name + ". ";
        if (g_nv.uses.empty()) t += "Для побегов сейчас не нужен."; else { t += "Пригодится: "; for (size_t i = 0; i < g_nv.uses.size(); ++i) t += (i ? "; " : "") + std::string(nav::kSteps[g_nv.uses[i]].name); t += "."; }
        Note(t.c_str(), true);
    }
    SectionLabel("ПОВЕДЕНИЕ");
    ToggleRow("ehtl", "Сообщать о сделанном", "Уведомление «Главная дверь: 3 из 7» после каждого шага", &c.escTell);
    BindRow(BA_Helper);
    Note("Список зависит от сложности и настроек забега: клиент читает их у игры. Шаги «дополнительно» в счёт не идут: не всегда ясно, нужны ли они. Панель с прогрессом включается в «Студии HUD».");
}

// ---------------------------------------------------------------- the ghost
void TabGhost() {
    Config& c = g_cfg; ImDrawList* dl = ImGui::GetWindowDrawList(); const float w = ImGui::GetContentRegionAvail().x;
    static bool asked = false; if (!asked) { asked = true; ActionNav(NA_GhostList); }
    std::string small = !g_nv.live ? "Призрак пойдёт, как только вы сделаете первый шаг в забеге" : g_nv.recorded > 0.5f ? "Идёт запись: " + Clock(g_nv.recorded) : c.ghostRec ? "Запись начнётся с первого шага" : "Запись выключена";
    NavHead(g_nv.ghostHas ? g_nv.ghostName : "Запись не выбрана", small, g_nv.ghostOn && g_nv.aheadOk ? (g_nv.ahead >= 0 ? "+" : "–") + Metres(std::fabs(g_nv.ahead)) : "", g_nv.ghostOn);
    ToggleRow("ghon", "Призрак", "Повторяет выбранный забег рядом с вами: видно, где вы теряете темп", &c.ghostOn);
    ToggleRow("ghrc", "Записывать забеги", "Последний забег всегда остаётся в списке, лучшие можно сохранить", &c.ghostRec);
    ToggleRow("ghlp", "По кругу", "Дошёл до конца — начинает сначала", &c.ghostLoop, true);
    switch (ButtonLine("ghb", {"Сначала", "С ближайшего места", "Убрать сейчас"})) {
    case 0: ActionNav(NA_GhostStart); break;
    case 1: ActionNav(NA_GhostNear); break;
    case 2: ActionNav(NA_GhostStop); break;
    }
    SectionLabel("ЗАПИСИ");
    InputField("##ghname", "Название нового сохранения", g_ghostName, sizeof g_ghostName, w - 178 * S, 36 * S); ImGui::SameLine(0, 8 * S);
    if (Button("ghkeep", "Сохранить забег", ImVec2(170 * S, 36 * S), true, F_Body)) { ActionNav(NA_GhostKeep, "", g_ghostName); g_ghostName[0] = 0; }
    ImGui::Dummy(ImVec2(w, 2 * S));
    if (g_nv.ghosts.empty()) Note("Записей пока нет. Пройдите хотя бы 15 секунд забега — он появится здесь сам.");
    for (size_t i = 0; i < g_nv.ghosts.size(); ++i) {
        const auto& g = g_nv.ghosts[i]; const bool on = g.file == c.ghostFile, last = g.file == nav::kLastGhost, open = g_ghostSel == g.file;
        const float h = RowH(50); ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushID(9000 + (int)i);
        if (ImGui::InvisibleButton("##ghost", ImVec2(w, h))) g_ghostSel = open ? "" : g.file;
        const float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        Card(dl, p, ImVec2(p.x + w, p.y + h), hv, on, 11.f);
        DrawIcon(dl, IC_GHOST, ImVec2(p.x + 22 * S, p.y + h * 0.5f), 9 * S, A(on ? Accent() : C_DIM));
        std::string t = (last ? "Последний забег · " : "") + g.name, d = Clock(g.time) + " · " + Metres(g.metres); const float dw = TextSize(F_Small, d.c_str()).x;
        TextFit(dl, F_Semi, ImVec2(p.x + 42 * S, p.y + (h - F_Semi->FontSize) * 0.5f), C_TEXT, t, w - dw - 72 * S); Text(dl, F_Small, ImVec2(p.x + w - 14 * S - dw, p.y + (h - F_Small->FontSize) * 0.5f), C_DIM, d.c_str());
        ImGui::Dummy(ImVec2(w, RowGap() * 0.7f));
        if (open) {
            const std::string file = g.file;
            const bool sure = Confirming("ghdel" + file);
            switch (ButtonLine("ga", {on ? "Не показывать" : "Показывать этот", "Назвать как в поле", sure ? "Точно удалить?" : "Удалить"}, on ? -1 : 0)) {
            case 0: c.ghostFile = on ? "" : file; if (!on) c.ghostOn = true; ConfigMarkDirty(); break;
            case 1: if (g_ghostName[0]) { ActionNav(NA_GhostRename, file, g_ghostName); g_ghostName[0] = 0; } else Toast("Сначала впишите новое название в поле выше", TK_Info, TC_Game); break;
            case 2: if (ConfirmClick("ghdel" + file)) { ActionNav(NA_GhostDelete, file); if (on) { c.ghostFile.clear(); ConfigMarkDirty(); } g_ghostSel.clear(); } break;
            }
        }
        ImGui::PopID();
    }
    SectionLabel("ВИД");
    SegRow("ghlk", "Как рисовать", &c.ghostLook, {"Фигура", "Столб", "Огонёк"});
    ToggleRow("ghtr", "След на полу", nullptr, &c.ghostTrail, true);
    if (c.ghostTrail) SliderRow("ghts", "Длина следа", &c.ghostSec, 1.f, 15.f, "%.0f с");
    ToggleRow("ghlb", "Подпись с расстоянием", nullptr, &c.ghostLabel, true);
    ToggleRow("ghac", "Цветом акцента", nullptr, &c.ghostAccent, true);
    if (!c.ghostAccent) ColorRow("ghcl", "Цвет", c.ghostCol);
    PctRow("ghal", "Непрозрачность", &c.ghostAlpha, 0.15f, 1.f);
    BindRow(BA_Ghost); BindRow(BA_GhostStart);
    Note("Призрак — это только запись пути: он ничего не открывает и враги его не видят. Насколько вы впереди или позади в метрах, показывает виджет «Отрыв от призрака» в «Студии HUD».");
}
// The game side always plays the chosen file.
void NavSync() {
    static std::string sent = "\n"; if (sent == g_cfg.ghostFile) return;
    sent = g_cfg.ghostFile; ActionNav(NA_GhostPlay, sent);
}
