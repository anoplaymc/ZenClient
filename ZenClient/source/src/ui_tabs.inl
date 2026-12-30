// ZenClient - information panel, radar and the Themes / Configs / Notifications sections.
// Included from ui.cpp inside its anonymous namespace.

void Card(ImDrawList* dl, ImVec2 p, ImVec2 b, float hv = 0.f, bool active = false, float r = 12.f) {
    dl->AddRectFilled(p, b, A(CardCol(hv)), CardR(r - 11));
    dl->AddRect(p, b, A(active ? Accent(0.6f) : Edge()), CardR(r - 11));
}
void Note(const char* t, bool accent) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = WrappedHeight(F_Small, t, w - 28 * S) + 18 * S;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(accent ? Accent(0.08f) : RGBA(255, 255, 255, 0.03f)), CardR());
    TextWrapped(dl, F_Small, ImVec2(p.x + 14 * S, p.y + 9 * S), C_DIM, t, w - 28 * S);
    ImGui::Dummy(ImVec2(w, h + 4 * S));
}
// Text cut with "…" so that it never leaves its column.
void TextFit(ImDrawList* dl, ImFont* f, ImVec2 p, ImU32 c, const std::string& t, float w) {
    if (TextSize(f, t.c_str()).x <= w) { Text(dl, f, p, c, t.c_str()); return; }
    float dots = TextSize(f, "…").x;
    const char* end = nullptr;
    f->CalcTextSizeA(f->FontSize, std::max(1.f, w - dots), 0.f, t.c_str(), nullptr, &end);
    std::string cut(t.c_str(), end ? end - t.c_str() : 0);
    Text(dl, f, p, c, (cut + "…").c_str());
}

// ================================================================== information panel & radar
struct GameInfo {
    bool inGame = false, inMenu = false;
    float coins = 0, nearDist = -1, pos[3] = {};
    int day = 0, dayMax = 0, items = 0;
    std::string nearName;
};
GameInfo ReadGameInfo() {
    GameInfo g;
    std::lock_guard<std::mutex> lk(g_snap.mtx);
    g.inGame = g_snap.inGame && !g_snap.inPause; g.inMenu = g_snap.inMainMenu; g.coins = g_snap.coins; g.day = g_snap.day; g.dayMax = g_snap.dayMax;
    g.items = g_snap.itemCount; g.nearDist = g_snap.nearDist; g.nearName = g_snap.nearName;
    memcpy(g.pos, g_snap.pos, sizeof g.pos);
    return g;
}

// 0 top left, 1 top right, 2 bottom left, 3 bottom right -> index of g_edge
int CornerEdge(int corner) { static const int m[4] = {1, 2, 3, 5}; return m[std::clamp(corner, 0, 3)]; }
// Reserves h pixels in a corner (below / above what is already there) and returns the top y.
float TakeEdge(int edge, float h, float dispH, float extra = 0.f) {
    bool top = edge <= 2;
    float at = g_edge[edge] > 0.f ? g_edge[edge] + 10 * S : 12 * S;
    at += extra;
    g_edge[edge] = at + h;
    return top ? at : dispH - at - h;
}

// The full-screen looks of the menu have buttons where the panel and the radar are.
bool MenuCovers() { return g_open && g_cfg.menuStyle == 3 && !g_hudEdit; }
void DrawHud(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg;
    static float anim = 0.f;
    GameInfo g = ReadGameInfo();
    anim = Approach(anim, c.hudOn && !c.cleanScreen && !MenuCovers() && (g.inGame || g_open) ? 1.f : 0.f, 10.f);
    if (anim <= 0.002f) return;
    struct Row { std::string k, v; ImU32 col; };
    std::vector<Row> rows;
    char b[96];
    if (c.hudDay) {
        if (g.day > 0 && g.dayMax > 0) snprintf(b, sizeof b, "%d / %d", g.day, g.dayMax); else if (g.day > 0) snprintf(b, sizeof b, "%d", g.day); else snprintf(b, sizeof b, "—");
        rows.push_back({"День", b, C_TEXT});
    }
    if (c.hudEnemy) {
        ImU32 col = C_TEXT;
        if (g.nearDist >= 0) { snprintf(b, sizeof b, "%s · %.0f м", g.nearName.c_str(), g.nearDist); col = g.nearDist < 8 ? RGBA(255, 104, 116) : g.nearDist < 16 ? RGBA(255, 190, 90) : C_TEXT; }
        else snprintf(b, sizeof b, "—");
        rows.push_back({"Ближайший враг", b, col});
    }
    if (c.hudItems) { snprintf(b, sizeof b, "%d", g.items); rows.push_back({"Предметов рядом", b, C_TEXT}); }
    if (c.hudCoins) { snprintf(b, sizeof b, "%.0f", g.coins); rows.push_back({"Монеты", b, RGBA(255, 214, 120)}); }
    if (c.hudCoords) { snprintf(b, sizeof b, "%.1f  %.1f  %.1f", g.pos[0], g.pos[1], g.pos[2]); rows.push_back({"Координаты", b, C_TEXT}); }
    if (c.hudMods) {
        auto mod = [&](bool on, const std::string& n) { if (on) rows.push_back({n, "", Accent()}); };
        mod(c.god, "God Mode"); mod(c.invisible, "Невидимость"); mod(c.freezeEnemies, "Заморозка врагов");
        mod(c.fly, "Полёт"); mod(c.noclip, "Noclip"); mod(c.fullBright, "Full Bright");
        snprintf(b, sizeof b, "Ускорение x%.1f", c.speedMul); mod(c.speed, b);
        snprintf(b, sizeof b, "Время x%.2f", c.timeScale); mod(c.timeOn, b);
    }
    if (rows.empty()) return;
    float k = c.hudScale, fs = F_Small->FontSize * k, rowH = 21 * S * k, pad = 12 * S * k, w = 176 * S * k;
    auto size = [&](const std::string& t) { return F_Small->CalcTextSizeA(fs, FLT_MAX, 0.f, t.c_str()).x; };
    for (auto& r : rows) w = std::max(w, pad * 2 + size(r.k) + (r.v.empty() ? 0.f : size(r.v) + 18 * S * k));
    static float shownW = 0.f, shownH = 0.f;
    float h = pad * 1.4f + rowH * rows.size();
    shownW = shownW <= 0 ? w : Approach(shownW, w, 14.f);
    shownH = shownH <= 0 ? h : Approach(shownH, h, 14.f);
    int edge = CornerEdge(c.hudPos);
    float x, y, e = EaseOut(anim);
    bool left = c.hudPos == 0 || c.hudPos == 2;
    if (Placed(PL_Hud, ImVec2(shownW, shownH), disp, x, y)) left = c.place[PL_Hud][0] < 0.5f;
    else { y = TakeEdge(edge, shownH, disp.y, c.hudOffY * S); x = left ? 12 * S - (1 - e) * 30 * S : disp.x - 12 * S - shownW + (1 - e) * 30 * S; }
    Boxed(WG_Count + PL_Hud, ImVec2(x, y), ImVec2(x + shownW, y + shownH));
    float sa = g_alpha;
    g_alpha = e;
    ImVec2 a(x, y), bb(x + shownW, y + shownH);
    if (c.hudAlpha > 0.02f) {
        bool glass = OverGlass(dl, c.blurHud);
        Shadow(dl, a, bb, 10 * S * k, 9 * S, 0.45f * c.hudAlpha);
        Panel(dl, a, bb, Col3(c.wmBgCol, c.hudAlpha), 10 * S * k, glass);
        dl->AddRect(a, bb, A(RGBA(255, 255, 255, 0.07f * c.hudAlpha)), 10 * S * k);
        dl->AddRectFilled(ImVec2(left ? a.x : bb.x - 3 * S, a.y + pad), ImVec2(left ? a.x + 3 * S : bb.x, bb.y - pad), A(Accent()), 2 * S);
    }
    dl->PushClipRect(a, bb, true);
    float ry = a.y + pad * 0.7f;
    for (auto& r : rows) {
        float ty = ry + (rowH - fs) * 0.5f;
        auto put = [&](float px, ImU32 col, const std::string& t) {
            if (c.hudAlpha < 0.35f) dl->AddText(F_Small, fs, ImVec2(px + 1, ty + 1), A(RGBA(0, 0, 0, 0.8f)), t.c_str());
            dl->AddText(F_Small, fs, ImVec2(px, ty), A(col), t.c_str());
        };
        put(a.x + pad, r.v.empty() ? r.col : RGBA(168, 174, 186), r.k);
        if (!r.v.empty()) put(bb.x - pad - size(r.v), r.col, r.v);
        ry += rowH;
    }
    dl->PopClipRect();
    g_alpha = sa;
}

ImU32 ItemColor(int cat) {
    const Config& c = g_cfg;
    if (c.espCatOn) return Col3(c.espCatCol[std::clamp(cat, 0, (int)IT_Count - 1)]);
    return c.espItemAccent ? Accent() : Col3(c.espItemCol);
}

void DrawRadar(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg;
    static float anim = 0.f;
    bool inGame;
    static std::vector<RadarDot> dots;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame && !g_snap.inPause; dots = g_snap.radar; }
    anim = Approach(anim, c.radarOn && !c.cleanScreen && !MenuCovers() && (inGame || g_open) ? 1.f : 0.f, 10.f);
    if (anim <= 0.002f) return;
    float e = EaseOut(anim), R = c.radarSize * S * 0.5f, x0, y;
    bool left = c.radarPos == 0 || c.radarPos == 2;
    if (!Placed(PL_Radar, ImVec2(R * 2, R * 2), disp, x0, y)) { y = TakeEdge(CornerEdge(c.radarPos), R * 2, disp.y); x0 = left ? 12 * S : disp.x - 12 * S - R * 2; }
    ImVec2 o(x0 + R, y + R);
    Boxed(WG_Count + PL_Radar, ImVec2(x0, y), ImVec2(x0 + R * 2, y + R * 2));
    float sa = g_alpha;
    g_alpha = e;
    if (OverGlass(dl, c.blurHud)) BlurRect(dl, ImVec2(o.x - R, o.y - R), ImVec2(o.x + R, o.y + R), R, g_alpha);
    dl->AddCircleFilled(o, R, A(Col3(c.wmBgCol, 0.80f * (g_overGlass ? c.blurTint : 1.f))), 64);
    dl->AddCircle(o, R, A(Accent(0.55f)), 64, 1.5f * S);
    dl->AddCircle(o, R * 0.5f, A(RGBA(255, 255, 255, 0.08f)), 48);
    dl->AddLine(ImVec2(o.x - R, o.y), ImVec2(o.x + R, o.y), A(RGBA(255, 255, 255, 0.06f)));
    dl->AddLine(ImVec2(o.x, o.y - R), ImVec2(o.x, o.y + R), A(RGBA(255, 255, 255, 0.06f)));
    for (auto& d : dots) {
        if (!d.npc && !c.radarItems) continue;
        float x = d.x / c.radarRange, z = d.z / c.radarRange, len = std::sqrt(x * x + z * z);
        bool outside = len > 1.f;
        if (outside && !d.npc) continue;            // distant enemies stay on the rim
        if (outside) { x /= len; z /= len; }
        ImVec2 p(o.x + x * (R - 6 * S), o.y - z * (R - 6 * S));
        ImU32 col = d.npc ? Col3(c.espNpcCol) : ItemColor(d.type);
        if (d.npc) {
            dl->AddCircleFilled(p, 7 * S, A(WithAlpha(col, 0.20f)), 16);
            dl->AddCircleFilled(p, (outside ? 3.f : 4.2f) * S, A(WithAlpha(col, outside ? 0.7f : 1.f)), 16);
        } else dl->AddRectFilled(ImVec2(p.x - 2 * S, p.y - 2 * S), ImVec2(p.x + 2 * S, p.y + 2 * S), A(WithAlpha(col, 0.9f)), 1 * S);
    }
    dl->AddTriangleFilled(ImVec2(o.x, o.y - 6 * S), ImVec2(o.x + 4.5f * S, o.y + 5 * S), ImVec2(o.x - 4.5f * S, o.y + 5 * S), A(IM_COL32_WHITE));
    char b[24];
    snprintf(b, sizeof b, "%.0f м", c.radarRange);
    ImVec2 ts = TextSize(F_Small, b);
    Text(dl, F_Small, ImVec2(o.x - ts.x * 0.5f, o.y + R - ts.y - 6 * S), C_DIM, b);
    g_alpha = sa;
}

// ================================================================== thumbnails
struct Look {
    float accent[3], bg[3], panel[3], panel2[3], title2[3];
    int bgMode = 0, layout = 0, btn = 0, primary = 0;
    float radius = 12, opacity = 1, angle = 0, mid = 0.5f;
};
Look LookOf(const Config& c) {
    Look l;
    memcpy(l.accent, c.accent, 12); memcpy(l.bg, c.menuBg, 12); memcpy(l.panel, c.cuiPanelCol, 12); memcpy(l.panel2, c.cuiPanelCol2, 12);
    memcpy(l.title2, c.cuiColOn[CC_Title2] ? c.cuiCol[CC_Title2] : c.accent, 12);
    l.bgMode = c.cuiBg; l.layout = c.cuiLayout; l.btn = c.cuiBtnStyle; l.primary = c.cuiPrimaryStyle;
    l.radius = c.cuiRadius; l.opacity = c.opacity; l.angle = c.cuiGradAngle; l.mid = c.cuiGradMid;
    return l;
}
Look LookOf(const ProfileInfo& p) {
    Look l;
    memcpy(l.accent, p.accent, 12); memcpy(l.bg, p.bg, 12); memcpy(l.panel, p.panel, 12); memcpy(l.panel2, p.panel, 12); memcpy(l.title2, p.accent, 12);
    l.layout = p.layout; l.btn = p.btnStyle; l.radius = p.radius; l.opacity = p.opacity;
    return l;
}
// Miniature of the main menu and of the ZenClient window drawn with a look that is not applied.
void DrawThumb(ImDrawList* dl, ImVec2 a, ImVec2 b, const Look& l) {
    float w = b.x - a.x, h = b.y - a.y, r = 7 * S;
    AccentSwap acc(true, l.accent);
    dl->AddRectFilled(a, b, A(RGBA(38, 42, 50)), r);
    float pw = w * 0.42f, px = l.layout == 1 ? b.x - pw : l.layout == 2 ? (a.x + b.x - pw) * 0.5f : a.x;
    ImVec2 pa(px, a.y), pb(px + pw, b.y);
    ImDrawFlags fl = l.layout == 1 ? ImDrawFlags_RoundCornersRight : l.layout == 0 ? ImDrawFlags_RoundCornersLeft : ImDrawFlags_RoundCornersNone;
    if (l.layout == 3) { pa = ImVec2(a.x + w * 0.05f, a.y + h * 0.08f); pb = ImVec2(pa.x + pw, b.y - h * 0.08f); fl = ImDrawFlags_RoundCornersAll; }
    if (l.bgMode == 4) AngleGradient(dl, pa, pb, A(Col3(l.panel)), A(Col3(l.panel2)), l.angle, l.mid, r, fl);
    else if (l.bgMode != 3) dl->AddRectFilled(pa, pb, A(Col3(l.panel, l.bgMode == 2 ? 0.6f : 1.f)), r, fl);
    if (l.bgMode == 5) {
        SoftSpot(dl, ImVec2((pa.x + pb.x) * 0.5f, pa.y + h * 0.3f), pw * 0.45f, h * 0.26f, A(Accent(0.35f)));
        SoftSpot(dl, ImVec2((pa.x + pb.x) * 0.5f, pa.y + h * 0.7f), pw * 0.45f, h * 0.24f, A(Col3(l.panel2, 0.6f)));
    }
    float x0 = pa.x + pw * 0.14f, x1 = pb.x - pw * 0.14f, bw = x1 - x0, y = pa.y + (pb.y - pa.y) * 0.14f, u = (pb.y - pa.y) * 0.105f;
    dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + bw * 0.42f, y + u * 0.8f), A(C_TEXT), 1 * S);
    dl->AddRectFilled(ImVec2(x0 + bw * 0.48f, y), ImVec2(x0 + bw * 0.86f, y + u * 0.8f), A(Col3(l.title2)), 1 * S);
    y += u * 1.9f;
    float br = l.btn == 3 ? u * 0.5f : std::min(l.radius / 46.f * u * 1.1f, u * 0.5f);
    for (int i = 0; i < 3; ++i, y += u * 1.35f) {
        ImVec2 q(x0, y), z(x1, y + u);
        if (l.btn == 2 || l.btn == 7) dl->AddRect(q, z, A(l.btn == 7 ? Accent(0.8f) : RGBA(255, 255, 255, 0.35f)), br);
        else if (l.btn == 8) dl->AddRectFilled(ImVec2(x0, z.y - 1), z, A(i ? RGBA(255, 255, 255, 0.3f) : Accent()));
        else if (l.btn == 4) dl->AddRectFilled(ImVec2(x0, y + u * 0.35f), ImVec2(x0 + bw * 0.6f, y + u * 0.65f), A(RGBA(255, 255, 255, 0.4f)));
        else dl->AddRectFilled(q, z, A(RGBA(255, 255, 255, 0.14f)), br);
    }
    y += u * 0.4f;
    if (l.primary >= 2) dl->AddRect(ImVec2(x0, y), ImVec2(x1, y + u * 1.2f), A(Accent()), br, 0, 1.2f * S);
    else if (l.primary == 1) GradientRect(dl, ImVec2(x0, y), ImVec2(x1, y + u * 1.2f), A(AccentMix(0.2f)), A(AccentMix(-0.3f)), br);
    else dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + u * 1.2f), A(Accent()), br);
    // ZenClient window
    if (w > 60 * S && l.layout != 2) {
        float wx = l.layout == 1 ? a.x + w * 0.07f : b.x - w * 0.47f;
        ImVec2 wa(wx, a.y + h * 0.22f), wb(wx + w * 0.40f, b.y - h * 0.22f);
        dl->AddRectFilled(wa, wb, A(Col3(l.bg, l.opacity)), 4 * S);
        dl->AddRect(wa, wb, A(RGBA(255, 255, 255, 0.12f)), 4 * S);
        float sw = (wb.x - wa.x) * 0.26f, lh = (wb.y - wa.y) / 6.f;
        dl->AddLine(ImVec2(wa.x + sw, wa.y + 2 * S), ImVec2(wa.x + sw, wb.y - 2 * S), A(RGBA(255, 255, 255, 0.10f)));
        dl->AddRectFilled(ImVec2(wa.x + 3 * S, wa.y + lh), ImVec2(wa.x + sw - 3 * S, wa.y + lh * 1.8f), A(Accent(0.9f)), 1 * S);
        for (int i = 0; i < 3; ++i)
            dl->AddRectFilled(ImVec2(wa.x + sw + 4 * S, wa.y + lh * (1 + i * 1.5f)), ImVec2(wb.x - 4 * S, wa.y + lh * (2 + i * 1.5f)), A(RGBA(255, 255, 255, 0.12f)), 1 * S);
    }
    dl->AddRect(a, b, A(RGBA(255, 255, 255, 0.08f)), r);
}

// ================================================================== file dialogs
// Windows file dialogs run on their own thread so the game keeps rendering.
enum DlgKind { DK_ImportConfig = 1, DK_ExportConfig, DK_ImportTheme, DK_ExportTheme, DK_ExportProfile };
struct FileDialogState { std::mutex m; bool busy = false, ready = false; int kind = 0; std::string path, exportName; };
FileDialogState& g_dlg = *new FileDialogState;   // never destroyed: a dialog may still be open when the game exits
bool DialogBusy() { std::lock_guard<std::mutex> lk(g_dlg.m); return g_dlg.busy; }
void StartFileDialog(int kind, const std::string& defName) {
    {
        std::lock_guard<std::mutex> lk(g_dlg.m);
        if (g_dlg.busy) return;
        g_dlg.busy = true; g_dlg.ready = false; g_dlg.kind = kind; g_dlg.exportName = defName;
    }
    std::string dir = kind == DK_ImportTheme || kind == DK_ExportTheme ? ThemesFolder() : ProfilesFolder();
    CreateDirectoryW(WidePath(dir).c_str(), nullptr);
    std::thread([kind, defName, dir] {
        bool open = kind == DK_ImportConfig || kind == DK_ImportTheme;
        wchar_t file[1024] = {};
        if (!open) wcsncpy(file, WidePath(ProfileSafeName(defName.empty() ? "ZenClient" : defName) + ".json").c_str(), 1023);
        std::wstring wdir = WidePath(dir);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof ofn;
        ofn.lpstrFilter = L"Файл ZenClient (*.json)\0*.json\0Все файлы\0*.*\0";
        ofn.lpstrFile = file;
        ofn.nMaxFile = 1024;
        ofn.lpstrInitialDir = wdir.c_str();
        ofn.lpstrDefExt = L"json";
        static const wchar_t* titles[] = {L"", L"Импорт конфига ZenClient", L"Экспорт конфига ZenClient", L"Импорт темы ZenClient", L"Экспорт темы ZenClient", L"Экспорт конфига ZenClient"};
        ofn.lpstrTitle = titles[kind];
        ofn.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | (open ? (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST) : OFN_OVERWRITEPROMPT);
        BOOL ok = open ? GetOpenFileNameW(&ofn) : GetSaveFileNameW(&ofn);
        std::lock_guard<std::mutex> lk(g_dlg.m);
        g_dlg.path = ok ? Utf8Path(file) : std::string();
        g_dlg.ready = true;
        g_dlg.busy = false;
    }).detach();
}

std::vector<ProfileInfo> g_profiles;
float g_profilesTimer = 0.f;
void RefreshProfiles() { g_profiles = ProfileList(); g_profilesTimer = 1.5f; }

struct UserTheme { std::string name, error; Look look; };
std::vector<UserTheme> g_themes;
float g_themesTimer = 0.f;
void RefreshThemes() {
    g_themes.clear();
    for (auto& n : ThemeList()) {
        UserTheme t;
        t.name = n;
        Config c;
        if (ThemeRead(n, c, &t.error)) t.look = LookOf(c);
        g_themes.push_back(t);
    }
    g_themesTimer = 6.f;
}

std::string g_beforeLoad;   // settings before the last config was loaded (for "undo")
void RememberSettings() { g_beforeLoad = ConfigToJson(""); }

void OpenFolder(const std::string& dir) {
    std::wstring d = WidePath(dir);
    CreateDirectoryW(d.c_str(), nullptr);
    ShellExecuteW(nullptr, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void ProcessFileDialog() {
    int kind; std::string path, name;
    {
        std::lock_guard<std::mutex> lk(g_dlg.m);
        if (!g_dlg.ready) return;
        g_dlg.ready = false;
        kind = g_dlg.kind; path = g_dlg.path; name = g_dlg.exportName;
    }
    if (path.empty()) return;  // cancelled
    std::string err, text, outName;
    size_t sl = path.find_last_of("\\/");
    std::string stem = path.substr(sl == std::string::npos ? 0 : sl + 1);
    if (stem.size() > 5 && stem.compare(stem.size() - 5, 5, ".json") == 0) stem.resize(stem.size() - 5);
    switch (kind) {
    case DK_ImportConfig: {
        std::string before = ConfigToJson("");
        if (!ReadFileU8(path, text)) Toast("Не удалось прочитать файл", TK_Error, TC_Configs);
        else if (!ProfileImport(text, stem, &outName, &err)) Toast(err, TK_Error, TC_Configs);
        else { g_beforeLoad = before; Toast("Конфиг импортирован и применён: " + outName, TK_Success, TC_Configs); }
        RefreshProfiles();
        break;
    }
    case DK_ExportConfig:
        if (WriteFileUtf8(path, ConfigToJson(name.empty() ? "ZenClient" : name))) Toast("Конфиг экспортирован", TK_Success, TC_Configs);
        else Toast("Не удалось сохранить файл", TK_Error, TC_Configs);
        RefreshProfiles();
        break;
    case DK_ExportProfile:
        if (ReadFileU8(ProfilesFolder() + name + ".json", text) && WriteFileUtf8(path, text)) Toast("Конфиг экспортирован: " + name, TK_Success, TC_Configs);
        else Toast("Не удалось сохранить файл", TK_Error, TC_Configs);
        RefreshProfiles();
        break;
    case DK_ImportTheme:
        if (!ReadFileU8(path, text)) { Toast("Не удалось прочитать файл", TK_Error, TC_Themes); break; }
        ThemePreviewBegin();
        if (ThemeFromJson(text, &outName, &err)) { if (outName.empty()) g_cfg.theme = stem; Toast("Тема открыта для просмотра: примените её или верните прежний вид", TK_Info, TC_Themes); }
        else { ThemePreviewEnd(false); Toast(err, TK_Error, TC_Themes); }
        break;
    case DK_ExportTheme: {
        bool saved = false;
        if (!name.empty() && ReadFileU8(ThemesFolder() + name + ".json", text)) saved = WriteFileUtf8(path, text);
        else saved = WriteFileUtf8(path, ThemeToJson(name.empty() ? "ZenClient" : name));
        if (saved) Toast("Тема экспортирована", TK_Success, TC_Themes); else Toast("Не удалось сохранить файл", TK_Error, TC_Themes);
        g_themesTimer = 0.f;
        break;
    }
    }
}

// ================================================================== themes
std::string g_confirmId;
float g_confirmT = -10.f;
// Two clicks within 3 s confirm a destructive action.
bool Confirming(const std::string& id) { return g_confirmId == id && g_time - g_confirmT < 3.f; }
bool ConfirmClick(const std::string& id) {
    if (Confirming(id)) { g_confirmId.clear(); return true; }
    g_confirmId = id; g_confirmT = g_time;
    return false;
}

bool InputField(const char* id, const char* hint, char* buf, size_t size, float width, float height) {
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.07f, 0.08f, 0.10f, g_alpha));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.09f, 0.10f, 0.13f, g_alpha));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0.10f, 0.11f, 0.14f, g_alpha));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 0.08f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10 * S, std::max(2.f, (height - F_Body->FontSize) * 0.5f)));
    ImGui::SetNextItemWidth(width);
    bool enter = ImGui::InputTextWithHint(id, hint, buf, size, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(4);
    return enter;
}

// Shown at the bottom of the menu window on every tab while a theme is only being looked at.
void PreviewBar(ImVec2 p, float w, float h) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(RGBA(14, 16, 20, 0.98f)), 12 * S);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(Accent(0.6f)), 12 * S, 0, 1.5f * S);
    float bw = 104 * S, bh = 32 * S, by = p.y + (h - bh) * 0.5f;
    TextFit(dl, F_Semi, ImVec2(p.x + 16 * S, p.y + (h - F_Semi->FontSize) * 0.5f), C_TEXT, "Просмотр: " + (g_cfg.theme.empty() ? std::string("тема") : g_cfg.theme), w - bw * 2 - 48 * S);
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - bw * 2 - 16 * S, by));
    if (Button("pvno", "Вернуть", ImVec2(bw, bh), false, F_Body)) ThemePreviewEnd(false);
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - bw - 8 * S, by));
    if (Button("pvyes", "Применить", ImVec2(bw, bh), true, F_Body)) {
        ThemePreviewEnd(true);
        Toast("Тема применена: " + g_cfg.theme, TK_Success, TC_Themes);
    }
}

void ThemeSection() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    std::string err;
    SectionLabel("ГОТОВЫЕ ТЕМЫ  ·  НАЖМИТЕ ДЛЯ ПРОСМОТРА");
    static std::vector<Look> looks;
    if (looks.empty()) for (int i = 0; i < ThemeBuiltinCount(); ++i) { Config c; ThemeBuiltinConfig(i, c); looks.push_back(LookOf(c)); }
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    int cols = w > 620 * S ? 4 : 3;
    float gap = 8 * S, cw = (w - gap * (cols - 1)) / cols, th = cw * 0.52f, ch = th + 34 * S;
    int n = ThemeBuiltinCount();
    for (int i = 0; i < n; ++i) {
        ImVec2 p(p0.x + (i % cols) * (cw + gap), p0.y + (i / cols) * (ch + gap));
        ImGui::SetCursorScreenPos(p);
        ImGui::PushID(1000 + i);
        bool click = ImGui::InvisibleButton("##theme", ImVec2(cw, ch));
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        ImGui::PopID();
        bool act = g_cfg.theme == ThemeBuiltinName(i);
        Card(dl, p, ImVec2(p.x + cw, p.y + ch), hv, act);
        DrawThumb(dl, ImVec2(p.x + 5 * S, p.y + 5 * S), ImVec2(p.x + cw - 5 * S, p.y + 5 * S + th), looks[i]);
        ImVec2 ts = TextSize(F_Semi, ThemeBuiltinName(i));
        Text(dl, F_Semi, ImVec2(p.x + (cw - ts.x) * 0.5f, p.y + th + 5 * S + (29 * S - ts.y) * 0.5f), act ? Accent() : C_TEXT, ThemeBuiltinName(i));
        if (click) { ThemePreviewBegin(); ThemeApplyBuiltin(i); }
    }
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + ((n + cols - 1) / cols) * (ch + gap)));
    ImGui::Dummy(ImVec2(w, 2 * S));

    SectionLabel("МОИ ТЕМЫ");
    g_themesTimer -= g_dt;
    if (g_themesTimer <= 0.f) RefreshThemes();
    {
        static char nm[64] = "";
        float bw = 150 * S, h = 38 * S;
        bool enter = InputField("##newtheme", "Название новой темы", nm, sizeof nm, w - bw - 8 * S, h);
        ImGui::SameLine(0, 8 * S);
        std::string safe = ProfileSafeName(nm);
        bool exists = std::any_of(g_themes.begin(), g_themes.end(), [&](const UserTheme& t) { return t.name == safe; });
        if (Button("svtheme", exists ? (Confirming("th") ? "Точно?" : "Перезаписать") : "Сохранить вид", ImVec2(bw, h), true, F_Body) || enter) {
            if (!exists || ConfirmClick("th")) {
                if (ThemeSave(nm, &err)) { Toast("Тема сохранена: " + safe, TK_Success, TC_Themes); nm[0] = 0; if (ThemePreviewActive()) ThemePreviewEnd(true); }
                else Toast(err, TK_Error, TC_Themes);
                RefreshThemes();
            }
        }
        ImGui::Dummy(ImVec2(0, 4 * S));
    }
    std::string del;
    for (auto& t : g_themes) {
        ImGui::PushID(("ut" + t.name).c_str());
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = 58 * S, bh = 32 * S, by = p.y + (h - bh) * 0.5f, bw = 92 * S;
        Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, g_cfg.theme == t.name);
        if (t.error.empty()) DrawThumb(dl, ImVec2(p.x + 7 * S, p.y + 7 * S), ImVec2(p.x + 91 * S, p.y + h - 7 * S), t.look);
        else DrawIcon(dl, IC_WARN, ImVec2(p.x + 48 * S, p.y + h * 0.5f), 12 * S, A(RGBA(255, 186, 72)));
        float bx = p.x + w - 10 * S - bw * 3 - 12 * S;
        TextFit(dl, F_Semi, ImVec2(p.x + 104 * S, p.y + (t.error.empty() ? (h - F_Semi->FontSize) * 0.5f : 11 * S)), C_TEXT, t.name, bx - p.x - 112 * S);
        if (!t.error.empty()) TextFit(dl, F_Small, ImVec2(p.x + 104 * S, p.y + 32 * S), C_DIM, t.error, bx - p.x - 112 * S);
        ImGui::SetCursorScreenPos(ImVec2(bx, by));
        if (Button("see", "Просмотр", ImVec2(bw, bh), true, F_Small)) {
            ThemePreviewBegin();
            if (!ThemeLoad(t.name, &err)) { ThemePreviewEnd(false); Toast(err, TK_Error, TC_Themes); }
        }
        ImGui::SameLine(0, 6 * S);
        if (Button("exp", "Экспорт…", ImVec2(bw, bh), false, F_Small)) StartFileDialog(DK_ExportTheme, t.name);
        ImGui::SameLine(0, 6 * S);
        std::string cid = "thdel" + t.name;
        if (Button("del", Confirming(cid) ? "Точно?" : "Удалить", ImVec2(bw, bh), Confirming(cid), F_Small) && ConfirmClick(cid)) del = t.name;
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + 4 * S));
        ImGui::Dummy(ImVec2(w, 0));
        ImGui::PopID();
    }
    if (!del.empty()) { if (ThemeDelete(del)) Toast("Тема удалена: " + del, TK_Info, TC_Themes); else Toast("Не удалось удалить тему", TK_Error, TC_Themes); RefreshThemes(); }
    {
        float bw = (w - 16 * S) / 3, h = 36 * S;
        if (Button("thimp", "Импорт JSON…", ImVec2(bw, h), false, F_Body)) StartFileDialog(DK_ImportTheme, "");
        ImGui::SameLine(0, 8 * S);
        if (Button("thexp", "Экспорт вида…", ImVec2(bw, h), false, F_Body)) StartFileDialog(DK_ExportTheme, "");
        ImGui::SameLine(0, 8 * S);
        char ub[64];
        snprintf(ub, sizeof ub, ThemeUndoCount() ? "Прежний вид (%zu)" : "Прежний вид", ThemeUndoCount());
        if (Button("thundo", ub, ImVec2(bw, h), false, F_Body)) {
            if (ThemePreviewActive()) ThemePreviewEnd(false);
            else if (ThemeUndo()) Toast("Прежний вид возвращён", TK_Info, TC_Themes);
            else Toast("Возвращать пока нечего", TK_Info, TC_Themes);
        }
        ImGui::Dummy(ImVec2(0, 6 * S));
    }
}

// ================================================================== configs tab
std::string g_cfgSel;                 // expanded config
int g_cfgOther = 0;                   // compared with: 0 = current settings, then the other configs
std::vector<SettingDiff> g_diff;
std::string g_diffKey, g_diffErr;
float g_diffTimer = 0.f;

void DiffList(const std::string& name) {
    std::vector<std::string> others;
    for (auto& pi : g_profiles) if (pi.name != name) others.push_back(pi.name);
    std::vector<const char*> names{"Текущие настройки"};
    for (auto& o : others) names.push_back(o.c_str());
    if (g_cfgOther >= (int)names.size()) g_cfgOther = 0;
    ChoiceRow("cmp", "Сравнить с", &g_cfgOther, names.data(), (int)names.size());
    std::string key = name + "|" + names[g_cfgOther];
    g_diffTimer -= g_dt;
    if (key != g_diffKey || g_diffTimer <= 0.f) {
        g_diffKey = key; g_diffTimer = 1.f; g_diffErr.clear(); g_diff.clear();
        ConfigData a, b;
        if (g_cfgOther == 0) ConfigCurrent(a);
        else if (!ProfileRead(names[g_cfgOther], a, &g_diffErr)) {}
        if (g_diffErr.empty() && ProfileRead(name, b, &g_diffErr)) g_diff = ConfigCompare(a, b);
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    char t[128];
    if (!g_diffErr.empty()) snprintf(t, sizeof t, "Не удалось сравнить: %s", g_diffErr.c_str());
    else if (g_diff.empty()) snprintf(t, sizeof t, "ОТЛИЧИЙ НЕТ");
    else snprintf(t, sizeof t, g_cfgOther ? "ОТЛИЧИЙ: %zu  ·  БЫЛО В ДРУГОМ → В ЭТОМ" : "ПРИ ЗАГРУЗКЕ ИЗМЕНИТСЯ: %zu  ·  СЕЙЧАС → БУДЕТ", g_diff.size());
    SectionLabel(t);
    size_t shown = std::min<size_t>(g_diff.size(), 40);
    for (size_t i = 0; i < shown; ++i) {
        const SettingDiff& d = g_diff[i];
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = 25 * S;
        if (!(i & 1)) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(RGBA(255, 255, 255, 0.025f)), 6 * S);
        TextFit(dl, F_Small, ImVec2(p.x + 10 * S, p.y + 5 * S), C_DIM, d.label, w * 0.52f);
        auto value = [&](float x, float vw, const std::string& v, ImU32 col) {
            if (v.size() == 7 && v[0] == '#') {
                unsigned rgb = strtoul(v.c_str() + 1, nullptr, 16);
                dl->AddRectFilled(ImVec2(x, p.y + 6 * S), ImVec2(x + 14 * S, p.y + 19 * S), A(IM_COL32(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255, 255)), 3 * S);
                dl->AddRect(ImVec2(x, p.y + 6 * S), ImVec2(x + 14 * S, p.y + 19 * S), A(RGBA(255, 255, 255, 0.25f)), 3 * S);
                x += 20 * S; vw -= 20 * S;
            }
            TextFit(dl, F_Small, ImVec2(x, p.y + 5 * S), col, v.empty() ? "пусто" : v, vw);
        };
        value(p.x + w * 0.56f, w * 0.18f, d.a, C_FAINT);
        Text(dl, F_Small, ImVec2(p.x + w * 0.755f, p.y + 5 * S), C_FAINT, "→");
        value(p.x + w * 0.80f, w * 0.19f, d.b, C_TEXT);
        ImGui::Dummy(ImVec2(w, h - 4 * S));
    }
    if (g_diff.size() > shown) { snprintf(t, sizeof t, "и ещё %zu", g_diff.size() - shown); SectionLabel(t); }
}

void TabConfigs() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    g_profilesTimer -= g_dt;
    if (g_profilesTimer <= 0.f) RefreshProfiles();
    std::string err;
    const std::string active = g_cfg.profile;
    auto known = [](const std::string& n) { return std::any_of(g_profiles.begin(), g_profiles.end(), [&](const ProfileInfo& p) { return p.name == n; }); };
    bool activeExists = !active.empty() && known(active);

    // ---- active config
    SectionLabel("АКТИВНЫЙ КОНФИГ");
    {
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = 64 * S;
        Card(dl, p, ImVec2(p.x + w, p.y + h));
        dl->AddRectFilledMultiColor(ImVec2(p.x + 4 * S, p.y + 1), ImVec2(p.x + w * 0.6f, p.y + h - 1), A(Accent(0.10f)), A(Accent(0.f)), A(Accent(0.f)), A(Accent(0.05f)));
        DrawIcon(dl, IC_FOLDER, ImVec2(p.x + 30 * S, p.y + h * 0.5f), 11 * S, A(activeExists ? Accent() : C_FAINT));
        float tw = w - 54 * S - (activeExists ? 150 : 14) * S;
        TextFit(dl, F_Title, ImVec2(p.x + 54 * S, p.y + 11 * S), activeExists ? C_TEXT : C_DIM, activeExists ? active : "Не выбран", tw);
        TextFit(dl, F_Small, ImVec2(p.x + 54 * S, p.y + 38 * S), C_DIM, activeExists ? "Изменения не попадут в файл, пока не нажмёте «Сохранить»" : "Настройки хранятся только в config.ini", tw);
        if (activeExists) {
            ImGui::SetCursorScreenPos(ImVec2(p.x + w - 136 * S, p.y + 14 * S));
            if (Button("save", "Сохранить", ImVec2(122 * S, 36 * S), true, F_Body)) {
                if (ProfileSave(active, &err)) Toast("Конфиг «" + active + "» сохранён", TK_Success, TC_Configs); else Toast(err, TK_Error, TC_Configs);
                RefreshProfiles();
            }
        }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + 6 * S));
        ImGui::Dummy(ImVec2(w, 0));
        if (!g_beforeLoad.empty() && Button("unload", "Вернуть настройки, которые были до загрузки конфига", ImVec2(w, 34 * S), false, F_Body)) {
            if (ConfigFromJson(g_beforeLoad, nullptr, &err)) { g_cfg.profile.clear(); Toast("Прежние настройки возвращены", TK_Success, TC_Configs); } else Toast(err, TK_Error, TC_Configs);
            g_beforeLoad.clear();
        }
        ImGui::Dummy(ImVec2(w, 2 * S));
    }

    // ---- new config
    SectionLabel("НОВЫЙ КОНФИГ ИЗ ТЕКУЩИХ НАСТРОЕК");
    {
        static char newName[64] = "";
        float bw = 150 * S, h = 38 * S;
        bool enter = InputField("##newcfg", "Название, например «Стелс»", newName, sizeof newName, w - bw - 8 * S, h);
        ImGui::SameLine(0, 8 * S);
        std::string nm = ProfileSafeName(newName);
        bool exists = !nm.empty() && known(nm);
        const char* lbl = exists ? (Confirming("over") ? "Точно?" : "Перезаписать") : "Сохранить";
        if (Button("create", lbl, ImVec2(bw, h), true, F_Body) || enter) {
            if (nm.empty()) Toast("Введите название конфига", TK_Warning, TC_Configs);
            else if (!(exists || ProfileExists(nm)) || ConfirmClick("over")) {
                if (ProfileSave(nm, &err)) { Toast("Конфиг «" + nm + "» сохранён", TK_Success, TC_Configs); newName[0] = 0; }
                else Toast(err, TK_Error, TC_Configs);
                RefreshProfiles();
            }
        }
        ImGui::Dummy(ImVec2(0, 6 * S));
    }

    // ---- list
    char sec[64];
    snprintf(sec, sizeof sec, "МОИ КОНФИГИ  ·  %zu", g_profiles.size());
    SectionLabel(sec);
    if (g_profiles.empty()) {
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = 54 * S;
        dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(RGBA(255, 255, 255, 0.08f)), 12 * S);
        const char* t = "Пока пусто — сохраните текущие настройки или импортируйте JSON";
        ImVec2 ts = TextSize(F_Body, t);
        if (ts.x < w - 16 * S) Text(dl, F_Body, ImVec2(p.x + (w - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), C_DIM, t);
        else TextWrapped(dl, F_Small, ImVec2(p.x + 14 * S, p.y + (h - WrappedHeight(F_Small, t, w - 28 * S)) * 0.5f), C_DIM, t, w - 28 * S);
        ImGui::Dummy(ImVec2(w, h + 6 * S));
    }
    static char renameBuf[64] = "", descBuf[256] = "";
    static std::vector<std::string> backups;
    std::string toLoad, toDelete, toCopy, renameFrom, toRestore;
    bool describe = false;
    for (auto& pi : g_profiles) {
        ImGui::PushID(pi.name.c_str());
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = 66 * S, bw = 100 * S, bh = 34 * S;
        bool isActive = pi.name == active, sel = g_cfgSel == pi.name;
        ImGui::SetCursorScreenPos(p);
        bool click = ImGui::InvisibleButton("##card", ImVec2(w - bw - 24 * S, h));
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        float op = Anim(ImGui::GetID("op"), sel ? 1.f : 0.f, 14.f);
        Card(dl, p, ImVec2(p.x + w, p.y + h), std::max(hv, op), isActive);
        if (pi.error.empty()) DrawThumb(dl, ImVec2(p.x + 8 * S, p.y + 8 * S), ImVec2(p.x + 100 * S, p.y + h - 8 * S), LookOf(pi));
        else DrawIcon(dl, IC_WARN, ImVec2(p.x + 54 * S, p.y + h * 0.5f), 13 * S, A(RGBA(255, 186, 72)));
        float tx = p.x + 112 * S, tw = w - 112 * S - bw - 48 * S;
        TextFit(dl, F_Semi, ImVec2(tx, p.y + 9 * S), C_TEXT, pi.name, tw);
        TextFit(dl, F_Small, ImVec2(tx, p.y + 28 * S), C_DIM, !pi.error.empty() ? pi.error : pi.description.empty() ? "Без описания" : pi.description, tw);
        TextFit(dl, F_Small, ImVec2(tx, p.y + 45 * S), isActive ? Accent() : C_FAINT, (isActive ? "Активный · изменён " : "Изменён ") + pi.modified, tw);
        {   // expand arrow
            ImVec2 c(p.x + w - bw - 28 * S, p.y + h * 0.5f);
            float s = 4 * S * (1.f - 2.f * op);
            dl->PathLineTo(ImVec2(c.x - 5 * S, c.y - s * 0.6f)); dl->PathLineTo(ImVec2(c.x, c.y + s * 0.6f)); dl->PathLineTo(ImVec2(c.x + 5 * S, c.y - s * 0.6f));
            dl->PathStroke(A(LerpCol(C_FAINT, Accent(), std::max(hv, op))), 0, 1.8f * S);
        }
        ImGui::SetCursorScreenPos(ImVec2(p.x + w - bw - 12 * S, p.y + (h - bh) * 0.5f));
        if (Button("load", "Загрузить", ImVec2(bw, bh), !isActive && pi.error.empty(), F_Small)) toLoad = pi.name;
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + 4 * S));
        ImGui::Dummy(ImVec2(w, 0));
        if (click) {
            g_cfgSel = sel ? std::string() : pi.name;
            g_diffKey.clear();
            snprintf(renameBuf, sizeof renameBuf, "%s", pi.name.c_str());
            snprintf(descBuf, sizeof descBuf, "%s", pi.description.c_str());
            backups = ProfileBackups(pi.name);
        }
        if (sel) {
            ImGui::Indent(14 * S);
            float iw = ImGui::GetContentRegionAvail().x, fb = 128 * S, fh = 34 * S;
            if (InputField("##ren", "Название", renameBuf, sizeof renameBuf, iw - fb - 8 * S, fh)) renameFrom = pi.name;
            ImGui::SameLine(0, 8 * S);
            if (Button("renb", "Переименовать", ImVec2(fb, fh), false, F_Small)) renameFrom = pi.name;
            if (InputField("##desc", "Описание: для чего этот конфиг", descBuf, sizeof descBuf, iw - fb - 8 * S, fh)) describe = true;
            ImGui::SameLine(0, 8 * S);
            if (Button("descb", "Сохранить опис.", ImVec2(fb, fh), false, F_Small)) describe = true;
            float bw3 = (iw - 16 * S) / 3;
            if (Button("copy", "Создать копию", ImVec2(bw3, fh), false, F_Small)) toCopy = pi.name;
            ImGui::SameLine(0, 8 * S);
            if (Button("exp1", "Экспорт…", ImVec2(bw3, fh), false, F_Small)) StartFileDialog(DK_ExportProfile, pi.name);
            ImGui::SameLine(0, 8 * S);
            std::string cid = "del:" + pi.name;
            if (Button("del", Confirming(cid) ? "Точно?" : "Удалить", ImVec2(bw3, fh), Confirming(cid), F_Small) && ConfirmClick(cid)) toDelete = pi.name;
            ImGui::Dummy(ImVec2(0, 4 * S));
            if (pi.error.empty()) DiffList(pi.name);
            if (!backups.empty()) {
                SectionLabel("АВТОМАТИЧЕСКИЕ КОПИИ ПРЕЖНИХ ВЕРСИЙ");
                for (auto& bk : backups) {
                    ImGui::PushID(bk.c_str());
                    ImVec2 q = ImGui::GetCursorScreenPos();
                    // 2026-12-26 18-05-33-123 -> 26.12.2026 18:05:33
                    std::string label = bk.size() >= 19 ? bk.substr(8, 2) + "." + bk.substr(5, 2) + "." + bk.substr(0, 4) + "  " + bk.substr(11, 2) + ":" + bk.substr(14, 2) + ":" + bk.substr(17, 2) : bk;
                    Text(dl, F_Body, ImVec2(q.x + 10 * S, q.y + 7 * S), C_DIM, label.c_str());
                    ImGui::SetCursorScreenPos(ImVec2(q.x + iw - 130 * S, q.y));
                    if (Button("rs", "Восстановить", ImVec2(130 * S, 30 * S), false, F_Small)) toRestore = bk;
                    ImGui::SetCursorScreenPos(ImVec2(q.x, q.y + 32 * S));
                    ImGui::Dummy(ImVec2(iw, 0));
                    ImGui::PopID();
                }
            }
            ImGui::Unindent(14 * S);
            ImGui::Dummy(ImVec2(0, 8 * S));
        }
        ImGui::PopID();
    }
    if (!toLoad.empty()) {
        std::string before = ConfigToJson("");
        if (ProfileLoad(toLoad, &err)) { g_beforeLoad = before; Toast("Конфиг «" + toLoad + "» загружен", TK_Success, TC_Configs); } else Toast(err, TK_Error, TC_Configs);
        RefreshProfiles();
    }
    if (!toDelete.empty()) {
        if (ProfileDelete(toDelete)) Toast("Конфиг «" + toDelete + "» удалён", TK_Info, TC_Configs); else Toast("Не удалось удалить конфиг", TK_Error, TC_Configs);
        g_cfgSel.clear();
        RefreshProfiles();
    }
    if (!toCopy.empty()) {
        std::string nn;
        if (ProfileDuplicate(toCopy, &nn, &err)) Toast("Создана копия: " + nn, TK_Success, TC_Configs); else Toast(err, TK_Error, TC_Configs);
        RefreshProfiles();
    }
    if (!toRestore.empty()) {
        if (ProfileRestore(g_cfgSel, toRestore, &err)) Toast("Версия восстановлена. Нажмите «Загрузить», чтобы применить её", TK_Success, TC_Configs); else Toast(err, TK_Error, TC_Configs);
        backups = ProfileBackups(g_cfgSel);
        g_diffKey.clear();
        RefreshProfiles();
    }
    if (describe) {
        if (ProfileDescribe(g_cfgSel, descBuf, &err)) Toast("Описание сохранено", TK_Success, TC_Configs); else Toast(err, TK_Error, TC_Configs);
        RefreshProfiles();
    }
    if (!renameFrom.empty()) {
        if (ProfileRename(renameFrom, renameBuf, &err)) { g_cfgSel = ProfileSafeName(renameBuf); Toast("Переименовано: " + g_cfgSel, TK_Success, TC_Configs); }
        else Toast(err, TK_Error, TC_Configs);
        RefreshProfiles();
    }

    // ---- import / export
    SectionLabel("ИМПОРТ И ЭКСПОРТ  ·  JSON");
    {
        float bw = (w - 8 * S) / 2, h = 38 * S;
        bool busy = DialogBusy();
        std::string exportName = activeExists ? active : std::string("ZenClient");
        if (Button("imp", "Импорт из файла…", ImVec2(bw, h), false, F_Body) && !busy) StartFileDialog(DK_ImportConfig, "");
        ImGui::SameLine(0, 8 * S);
        if (Button("exp", "Экспорт в файл…", ImVec2(bw, h), false, F_Body) && !busy) StartFileDialog(DK_ExportConfig, exportName);
        if (Button("copyj", "Копировать JSON", ImVec2(bw, h), false, F_Body)) {
            ImGui::SetClipboardText(ConfigToJson(exportName).c_str());
            Toast("JSON со всеми настройками скопирован в буфер обмена", TK_Success, TC_Configs);
        }
        ImGui::SameLine(0, 8 * S);
        if (Button("paste", "Вставить из буфера", ImVec2(bw, h), false, F_Body)) {
            const char* clip = ImGui::GetClipboardText();
            std::string outName, before = ConfigToJson("");
            if (!clip || !*clip) Toast("Буфер обмена пуст", TK_Warning, TC_Configs);
            else if (ProfileImport(clip, "Из буфера", &outName, &err)) { g_beforeLoad = before; Toast("Конфиг импортирован и применён: " + outName, TK_Success, TC_Configs); }
            else Toast(err, TK_Error, TC_Configs);
            RefreshProfiles();
        }
        if (Button("folder", "Открыть папку конфигов", ImVec2(w, h), false, F_Body)) OpenFolder(ProfilesFolder());
        if (busy) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            Text(dl, F_Small, ImVec2(p.x + 4 * S, p.y + 2 * S), Accent(), "Открыто окно выбора файла…");
            ImGui::Dummy(ImVec2(w, F_Small->FontSize + 8 * S));
        }
        ImGui::Dummy(ImVec2(0, 6 * S));
    }

    // ---- reset
    SectionLabel("СБРОС");
    {
        ImVec2 p = ImGui::GetCursorScreenPos();
        const char* t = "Все параметры ZenClient вернутся к стандартным (включая правила редактора меню). Кейбинды, сохранённые конфиги и темы остаются.";
        float th = WrappedHeight(F_Small, t, w - 8 * S);
        TextWrapped(dl, F_Small, ImVec2(p.x + 4 * S, p.y), C_DIM, t, w - 8 * S);
        ImGui::Dummy(ImVec2(w, th + 8 * S));
        if (Button("reset", Confirming("reset") ? "Нажмите ещё раз для сброса" : "Сбросить все настройки", ImVec2(w, 38 * S), Confirming("reset"), F_Body) &&
            ConfirmClick("reset")) {
            g_beforeLoad = ConfigToJson("");
            ConfigResetAll();
            g_menuPos = ImVec2(-1, -1);
            Toast("Все настройки сброшены к стандартным", TK_Info, TC_Configs);
        }
    }
}

// ================================================================== notifications tab
void TabNotify() {
    Config& c = g_cfg;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    SectionLabel("ОБЩЕЕ");
    ToggleRow("ton", "Уведомления", "Всплывающие сообщения о действиях клиента. История ведётся, даже если они выключены", &c.toastOn);
    if (c.toastOn) {
        SegRow("tpo", "Место на экране", &c.toastPos, {"Справа внизу", "Слева внизу", "Справа вверху", "Слева вверху", "Сверху", "Снизу"});
        SegRow("tst", "Стиль", &c.toastStyle, {"Карточка", "Компактный", "Заливка"});
        SegRow("tan", "Анимация", &c.toastAnim, {"Сдвиг", "Плавно", "Масштаб", "Падение"});
        SliderRow("tti", "Длительность", &c.toastTime, 1.f, 10.f, "%.1f с");
        PctRow("tsp", "Скорость анимации", &c.toastSpeed, 0.3f, 3.f);
        IntSliderRow("tmx", "Сколько показывать сразу", &c.toastMax, 1, 8);
        PctRow("tal", "Непрозрачность", &c.toastAlpha, 0.3f, 1.f);
        ToggleRow("tic", "Значок", nullptr, &c.toastIcon, true);
        ToggleRow("tbr", "Полоска оставшегося времени", nullptr, &c.toastBar, true);
        SectionLabel("ЦВЕТА");
        ToggleRow("tco", "Свои цвета", "Отдельный цвет для каждого вида сообщений", &c.toastColOn);
        if (c.toastColOn) {
            static const char* kn[TK_Count] = {"Информация", "Успех", "Предупреждение", "Ошибка"};
            for (int i = 0; i < TK_Count; ++i) { char id[8]; snprintf(id, sizeof id, "tk%d", i); ColorRow(id, kn[i], c.toastCol[i]); }
        }
        SectionLabel("ПРИМЕР");
        static const char* ex[TK_Count] = {"Инфо", "Успех", "Внимание", "Ошибка"};
        static const char* msg[TK_Count] = {"Пример уведомления ZenClient", "Настройки сохранены", "Проверьте введённое значение", "Не удалось выполнить действие"};
        float bw = (w - 24 * S) / 4;
        for (int i = 0; i < TK_Count; ++i) {
            char id[8]; snprintf(id, sizeof id, "te%d", i);
            if (i) ImGui::SameLine(0, 8 * S);
            if (Button(id, ex[i], ImVec2(bw, 34 * S), false, F_Body)) Toast(msg[i], i, TC_General);
        }
        ImGui::Dummy(ImVec2(0, 6 * S));
        SectionLabel("ПОКАЗЫВАТЬ УВЕДОМЛЕНИЯ");
        for (int i = 0; i < TC_Count; ++i) {
            char id[8]; snprintf(id, sizeof id, "tm%d", i);
            bool on = !(c.toastMute >> i & 1);
            if (ToggleRow(id, kToastCats[i], nullptr, &on, true)) c.toastMute = on ? c.toastMute & ~(1 << i) : c.toastMute | 1 << i;
        }
        ImGui::Dummy(ImVec2(0, 6 * S));
    }
    static std::vector<ToastLog> hist;
    { std::lock_guard<std::mutex> lk(g_toastMtx); if (g_toastLogSerial != g_toastLogSeen) { hist.assign(g_toastLog.begin(), g_toastLog.end()); g_toastLogSeen = g_toastLogSerial; } }
    char sec[64];
    snprintf(sec, sizeof sec, "ИСТОРИЯ  ·  %zu", hist.size());
    SectionLabel(sec);
    if (hist.empty()) Note("За этот запуск уведомлений не было.");
    for (size_t i = hist.size(); i-- > 0;) {
        const ToastLog& t = hist[i];
        ImVec2 p = ImGui::GetCursorScreenPos();
        float tw = w - 60 * S - 70 * S, h = std::max(44 * S, WrappedHeight(F_Body, t.text.c_str(), tw) + 32 * S);
        Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, false, 10.f);
        ImU32 kc = ToastColor(t.kind);
        ImVec2 ic(p.x + 24 * S, p.y + h * 0.5f);
        dl->AddCircleFilled(ic, 11 * S, A(WithAlpha(kc, 0.16f)), 24);
        DrawIcon(dl, ToastIcon(t.kind), ic, 8 * S, A(kc));
        TextWrapped(dl, F_Body, ImVec2(p.x + 46 * S, p.y + 7 * S), C_TEXT, t.text.c_str(), tw);
        Text(dl, F_Small, ImVec2(p.x + 46 * S, p.y + h - F_Small->FontSize - 7 * S), C_FAINT, kToastCats[std::clamp(t.cat, 0, (int)TC_Count - 1)]);
        ImVec2 ts = TextSize(F_Small, t.time.c_str());
        Text(dl, F_Small, ImVec2(p.x + w - 14 * S - ts.x, p.y + 9 * S), C_FAINT, t.time.c_str());
        ImGui::Dummy(ImVec2(w, h));
    }
    if (!hist.empty()) {
        ImGui::Dummy(ImVec2(0, 4 * S));
        if (Button("thclr", "Очистить историю", ImVec2(190 * S, 36 * S), false, F_Body)) { std::lock_guard<std::mutex> lk(g_toastMtx); g_toastLog.clear(); ++g_toastLogSerial; }
    }
}

// ================================================================== key binds tab
const int kTabKeys = 8, kTabPvp = 9, kTabItems = 10;
int g_bindCapture = -1;                 // the action that waits for a key
int g_bindSure = -1; float g_bindSureT = 0.f;

int BindOwner(int vk) {
    for (int i = 0; vk && i < BA_Count; ++i) if (g_cfg.binds[i] == vk) return i;
    return -1;
}
// Keys the game itself always listens to: movement and the two keys named in its pause menu.
bool GameUsesKey(int vk) { return vk == 'W' || vk == 'A' || vk == 'S' || vk == 'D' || vk == 'B' || vk == 'V'; }

void BindRow(int act) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const BindInfo& bi = kBinds[act];
    const int vk = g_cfg.binds[act];
    const bool wait = g_bindCapture == act;
    std::string desc = wait ? "Нажмите клавишу или кнопку мыши. Esc — отмена" : GameUsesKey(vk) ? "Занята и в самой игре: сработают обе" : bi.desc ? bi.desc : "";
    float w = ImGui::GetContentRegionAvail().x, h = desc.empty() ? 46 * S : 56 * S, pad = 14 * S, bw = 150 * S, xw = 34 * S, bh = 32 * S;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float tw = w - pad * 2 - bw - xw - 14 * S, by = p.y + (h - bh) * 0.5f, ty = p.y + (h - F_Semi->FontSize) * 0.5f;
    if (w < 420 * S) {                      // narrow column: the button goes under the name
        by = p.y + h - 6 * S; ty = p.y + 13 * S;
        h += bh + 4 * S; tw = w - pad * 2; bw = w - 22 * S - xw;
    }
    Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, wait, 11.f);
    TextFit(dl, F_Semi, ImVec2(p.x + pad, desc.empty() ? ty : p.y + 10 * S), C_TEXT, bi.name, tw);
    if (!desc.empty()) TextFit(dl, F_Small, ImVec2(p.x + pad, p.y + 31 * S), wait ? Accent() : GameUsesKey(vk) ? RGBA(255, 190, 90) : C_DIM, desc, tw);
    char id[8];
    snprintf(id, sizeof id, "bk%d", act);
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - 8 * S - xw - 6 * S - bw, by));
    if (Button(id, wait ? "Нажмите…" : vk ? KeyName(vk).c_str() : "Назначить", ImVec2(bw, bh), wait || vk, F_Body)) g_bindCapture = wait ? -1 : act;
    if (vk) {
        snprintf(id, sizeof id, "bx%d", act);
        ImVec2 xp(p.x + w - 8 * S - xw, by);
        ImGui::SetCursorScreenPos(xp);
        if (Button(id, "", ImVec2(xw, bh), false)) { g_cfg.binds[act] = 0; g_bindCapture = -1; ConfigMarkDirty(); }
        DrawIcon(dl, IC_CROSS, ImVec2(xp.x + xw * 0.5f, xp.y + bh * 0.5f), 9 * S, A(C_DIM));
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
    ImGui::Dummy(ImVec2(w, 6 * S));
}

void TabKeys() {
    const int was = g_bindCapture;
    const bool click = ImGui::IsMouseClicked(0);
    static const std::pair<int, const char*> groups[] = {{BA_Restart, "ЗАБЕГ (ESC-МЕНЮ ИГРЫ)"}, {BA_God, "ИГРОК И МИР"}, {BA_FullBright, "ЭКРАН"}, {BA_Rewind, "ВРЕМЯ И МЕТКИ"}, {BA_StepNext, "МАРШРУТ И МОМЕНТЫ"}, {BA_Navi, "НАВИГАТОР, ПОБЕГ И ПРИЗРАК"}, {BA_Native, "ВИД МЕНЮ"}, {BA_NetChat, "ДРУЗЬЯ"}, {BA_Slot1, "БЫСТРЫЕ ПРЕДМЕТЫ"}, {BA_Count, ""}};
    for (int g = 0; g + 1 < (int)std::size(groups); ++g) {
        SectionLabel(groups[g].second);
        for (int i = groups[g].first; i < groups[g + 1].first; ++i) BindRow(i);
    }
    if (was >= 0 && click && g_bindCapture == was && !ImGui::IsAnyItemActive()) g_bindCapture = -1;     // a click elsewhere cancels
    SectionLabel("ПОВЕДЕНИЕ");
    ToggleRow("bcf", "Подтверждать перезапуск и выход", "Клавиша сработает со второго нажатия, чтобы не потерять забег случайно", &g_cfg.bindConfirm);
    ToggleRow("bto", "Сообщать о переключении", "Показывать уведомление, когда функция включена или выключена клавишей", &g_cfg.bindToast);
    std::string note = std::string("Клавиши работают, когда меню ZenClient закрыто. Само меню открывает ") + MenuKeyName() + ": эта клавиша меняется во вкладке «Клиент».";
    Note(note.c_str());
    bool any = std::any_of(std::begin(g_cfg.binds), std::end(g_cfg.binds), [](int k) { return k != 0; });
    if (any && Button("bclr", Confirming("bclr") ? "Нажмите ещё раз" : "Убрать все клавиши", ImVec2(210 * S, 36 * S), Confirming("bclr"), F_Body) && ConfirmClick("bclr")) {
        std::fill(std::begin(g_cfg.binds), std::end(g_cfg.binds), 0);
        g_bindCapture = -1;
        ConfigMarkDirty();
    }
}

void AssignKey(int vk) {
    const int act = g_bindCapture;
    if (vk == UiMenuKeyVk()) { Toast(std::string(MenuKeyName()) + " открывает меню ZenClient, выберите другую клавишу", TK_Warning); return; }
    g_bindCapture = -1;
    if (!KeyBindable(vk)) return;
    int other = BindOwner(vk);
    if (other >= 0 && other != act) {
        g_cfg.binds[other] = 0;
        Toast(KeyName(vk) + " теперь: " + kBinds[act].name + ". Раньше: " + kBinds[other].name, TK_Warning);
    }
    g_cfg.binds[act] = vk;
    ConfigMarkDirty();
}

void HudToggle();
void ChatToggle();
void RunBind(int act, int vk) {
    const BindInfo& bi = kBinds[act];
    if (act == BA_NetChat) { ChatToggle(); return; }
    if (act == BA_NetPing) { ActionNet(NT_Ping); return; }
    if (act == BA_Rewind) return;                       // held: the game side watches the key itself
    if (act == BA_StepNext || act == BA_StepBack) { ActionGuide(act == BA_StepNext ? GA_Next : GA_Prev); return; }
    if (act == BA_MomentSave || act == BA_MomentLoad) { ActionGuide(act == BA_MomentSave ? GA_MomentSave : GA_MomentLoad, g_cfg.momentSlot); return; }
    if (act == BA_HideWay || act == BA_GhostStart) { ActionNav(act == BA_HideWay ? NA_Hide : NA_GhostNear); return; }
    if (act == BA_Widgets) { HudToggle(); return; }
    if (act == BA_Native) { ActionUiNative(); return; }
    if (act == BA_Timer) { bool& on = g_cfg.wid[WG_Timer].on; on = !on; ConfigMarkDirty(); if (g_cfg.bindToast) Toast(std::string(bi.name) + (on ? ": включено" : ": выключено"), on ? TK_Success : TK_Info, TC_Game); return; }
    if (act >= BA_Slot1 && act < BA_Slot1 + kSlots) {
        int item = guide::ItemOfKey(g_cfg.slotItem[act - BA_Slot1]);
        if (item >= 0) ActionGiveItem(item); else Toast(std::string(bi.name) + ": выберите его во вкладке «Тренировка»", TK_Info, TC_Game);
        return;
    }
    if (act == BA_Mark || act == BA_Return) { ActionWorld(act == BA_Mark ? WA_Mark : WA_GoMark, -1); return; }
    if (!bi.flag) {
        if (g_cfg.bindConfirm && act != BA_Pause && !(g_bindSure == act && g_time - g_bindSureT < 2.5f)) {
            g_bindSure = act; g_bindSureT = g_time;
            Toast(std::string(bi.name) + ": нажмите " + (vk ? KeyName(vk) : std::string("кнопку")) + " ещё раз", TK_Warning, TC_Game);
            return;
        }
        g_bindSure = -1;
        ActionGame(act);
        return;
    }
    bool& v = g_cfg.*bi.flag;
    v = !v;
    if (v && act == BA_Fly) g_cfg.noclip = false;      // the same rule as in the "Игрок" tab
    if (v && act == BA_Noclip) g_cfg.fly = false;
    ConfigMarkDirty();
    if (g_cfg.bindToast) Toast(std::string(bi.name) + (v ? ": включено" : ": выключено"), v ? TK_Success : TK_Info, TC_Game);
}
