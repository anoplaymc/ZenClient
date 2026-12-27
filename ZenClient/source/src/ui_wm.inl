// ZenClient - the watermark and its tab. Included from ui.cpp inside its anonymous namespace.
// The same code paints the real one and the preview, so the preview cannot differ from the result.

// ================================================================== what it shows
enum WmEl { WE_Name, WE_Fps, WE_Frame, WE_Time, WE_Coins, WE_Day, WE_Status, WE_Graph, WE_Note, WE_Date, WE_Run, WE_Enemy, WE_Mods, WE_Version, WE_Count };
const struct { const char* name; bool Config::*on; } kWmEls[WE_Count] = {
    {"Название", &Config::wmName}, {"FPS", &Config::wmFps}, {"Время кадра", &Config::wmFrame}, {"Время", &Config::wmTime}, {"Монеты", &Config::wmCoins},
    {"Счётчик дней (в игре)", &Config::wmDay}, {"Где вы (меню / игра)", &Config::wmStatus}, {"График плавности", &Config::wmGraph}, {"Свой текст", &Config::wmNoteOn},
    {"Дата", &Config::wmDate}, {"Время забега (в игре)", &Config::wmRun}, {"Ближайший враг (в игре)", &Config::wmEnemy}, {"Сколько функций включено", &Config::wmMods}, {"Версия клиента", &Config::wmVersion}};

// Every element once, in the user's order.
const std::vector<int>& WmOrder() {
    static std::vector<int> v;
    static std::string src = "?";
    if (src == g_cfg.wmOrder) return v;
    src = g_cfg.wmOrder; v.clear();
    auto add = [&](long i) { if (i >= 0 && i < WE_Count && std::find(v.begin(), v.end(), (int)i) == v.end()) v.push_back((int)i); };
    for (const char* p = src.c_str(); *p;) { char* e; long i = strtol(p, &e, 10); if (e == p) { ++p; continue; } add(i); p = e; }
    for (int i = 0; i < WE_Count; ++i) add(i);
    return v;
}

struct WmData { bool inGame = false, inMenu = false; float coins = 0, run = -1, dist = -1; int day = 0, dayMax = 0, mods = 0; std::string enemy; };
WmData WmRead() {
    WmData d;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); d.inGame = g_snap.inGame; d.inMenu = g_snap.inMainMenu; d.coins = g_snap.coins; d.day = g_snap.day; d.dayMax = g_snap.dayMax; }
    if (g_cfg.wmRun || g_cfg.wmEnemy || g_cfg.wmNoteOn || g_cfg.wmText.find('{') != std::string::npos) {
        std::lock_guard<std::mutex> lk(world::g_world.m);
        auto& w = world::g_world;
        if (w.live && w.runOn) d.run = w.cur.time;
        if (w.live) for (auto& f : w.foes) { float x = world::Dist(f.p, w.me); if (d.dist < 0 || x < d.dist) { d.dist = x; d.enemy = f.label; } }
    }
    for (int a = BA_God; a <= BA_Hitboxes; ++a) if (kBinds[a].flag && g_cfg.*kBinds[a].flag) ++d.mods;
    return d;
}
std::string WmClock() {
    SYSTEMTIME st; GetLocalTime(&st);
    char b[32];
    if (g_cfg.wmTimeFmt == 1) snprintf(b, sizeof b, "%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
    else if (g_cfg.wmTimeFmt == 2) snprintf(b, sizeof b, "%d:%02d %s", st.wHour % 12 ? st.wHour % 12 : 12, st.wMinute, st.wHour < 12 ? "AM" : "PM");
    else snprintf(b, sizeof b, "%02d:%02d", st.wHour, st.wMinute);
    return b;
}
// The text of an element; empty: nothing to show now.
std::string WmValue(int el, const WmData& d) {
    char b[64] = "";
    switch (el) {
    case WE_Fps: snprintf(b, sizeof b, "%d FPS", (int)std::lround(g_fpsShown)); break;
    case WE_Frame: snprintf(b, sizeof b, "%.1f мс", 1000.f / std::max(1.f, g_fpsShown)); break;
    case WE_Time: return WmClock();
    case WE_Coins: snprintf(b, sizeof b, "%.0f монет", d.coins); break;
    case WE_Day:
        if (!d.inGame || d.inMenu || d.day <= 0) break;
        if (d.dayMax > 0) snprintf(b, sizeof b, "День %d / %d", d.day, d.dayMax); else snprintf(b, sizeof b, "День %d", d.day);
        break;
    case WE_Status: return d.inMenu ? "Главное меню" : "В игре";
    case WE_Date: { SYSTEMTIME st; GetLocalTime(&st); snprintf(b, sizeof b, "%02d.%02d.%04d", st.wDay, st.wMonth, st.wYear); break; }
    case WE_Run: return d.run >= 0 ? Clock(d.run) : "";
    case WE_Enemy: return d.dist >= 0 ? d.enemy + " " + Metres(d.dist) : "";
    case WE_Mods: snprintf(b, sizeof b, "Функций: %d", d.mods); break;
    case WE_Version: return "v" ZEN_VERSION;
    }
    return b;
}
// {fps}, {time} and so on inside the user's own texts. An unknown name stays as it was typed.
std::string WmExpand(const std::string& s, const WmData& d) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        size_t e = s[i] == '{' ? s.find('}', i) : std::string::npos;
        if (e == std::string::npos) { o += s[i++]; continue; }
        std::string k = s.substr(i + 1, e - i - 1);
        char b[32] = "";
        if (k == "fps") snprintf(b, sizeof b, "%d", (int)std::lround(g_fpsShown));
        else if (k == "ms") snprintf(b, sizeof b, "%.1f", 1000.f / std::max(1.f, g_fpsShown));
        else if (k == "coins") snprintf(b, sizeof b, "%.0f", d.coins);
        else if (k == "day") snprintf(b, sizeof b, "%d", d.day);
        else if (k == "mods") snprintf(b, sizeof b, "%d", d.mods);
        else if (k == "time") o += WmClock();
        else if (k == "date") o += WmValue(WE_Date, d);
        else if (k == "run") o += d.run >= 0 ? Clock(d.run) : "0:00";
        else if (k == "enemy") o += d.dist >= 0 ? d.enemy : "—";
        else if (k == "dist") o += Metres(d.dist);
        else if (k == "where") o += WmValue(WE_Status, d);
        else if (k == "version") o += ZEN_VERSION;
        else o += s.substr(i, e - i + 1);
        o += b;
        i = e + 1;
    }
    return o;
}
std::string WmUpper(const std::string& s) {
    std::string o;
    for (const char *p = s.c_str(), *e = p + s.size(); p < e;) {
        unsigned ch; int n = ImTextCharFromUtf8(&ch, p, e);
        if (n <= 0) break;
        p += n;
        if (ch < 0x10000) ch = (unsigned)(uintptr_t)CharUpperW((LPWSTR)(uintptr_t)ch);
        char b[5]; o += ImTextCharToUtf8(b, ch);
    }
    return o;
}

struct WmPart { int el; std::string t; ImFont** f; ImU32 col; };      // f: which of the fonts; the fonts themselves are made anew when the size changes
std::vector<WmPart> WmParts(const WmData& d) {
    const Config& c = g_cfg;
    std::vector<WmPart> v;
    ImU32 text = c.wmColOn ? Col3(c.wmTextCol) : RGBA(200, 205, 214);
    for (int el : WmOrder()) {
        if (!(c.*kWmEls[el].on)) continue;
        WmPart p{el, "", c.wmFont == 2 ? &F_Semi : c.wmFont == 3 ? &F_Big : &F_Body, text};
        if (el == WE_Name) {
            p.t = c.wmText.empty() ? "ZenClient" : WmExpand(c.wmText, d);
            if (c.wmFont == 0) p.f = &F_Semi;
            p.col = c.wmTextAccent ? Accent() : c.wmColOn ? Col3(c.wmNameCol) : C_TEXT;
        } else if (el == WE_Note) p.t = WmExpand(c.wmNote, d);
        else if (el != WE_Graph) p.t = WmValue(el, d);
        if (p.t.empty() && el != WE_Graph) continue;
        if (!c.wmColOn) {
            if (el == WE_Coins) p.col = RGBA(255, 214, 120);
            if (el == WE_Status) p.col = Accent();
        }
        if (el == WE_Day && d.dayMax > 0 && d.day >= d.dayMax) p.col = RGBA(255, 110, 120);           // warnings keep their colour
        if (el == WE_Enemy && d.dist >= 0 && d.dist < 9) p.col = DangerCol(d.dist);
        if (c.wmUpper) p.t = WmUpper(p.t);
        v.push_back(std::move(p));
    }
    return v;
}

// ================================================================== painting
float g_wmGraph[60]; int g_wmGraphI = 0;
float WmTime() { return g_cfg.animations ? g_time * g_cfg.wmFxSpeed : 0.f; }
ImU32 Hsv(float h, float s, float v) { ImVec4 c(0, 0, 0, 1); ImGui::ColorConvertHSVtoRGB(h - std::floor(h), s, v, c.x, c.y, c.z); return ImGui::ColorConvertFloat4ToU32(c); }

// Letter by letter when an effect or the spacing needs it. dl == nullptr: only measures.
float WmString(ImDrawList* dl, const WmPart& p, float px, ImVec2 at) {
    const Config& c = g_cfg;
    ImFont* const font = *p.f;
    const float space = c.wmSpace * px / 15.5f, full = font->CalcTextSizeA(px, FLT_MAX, 0.f, p.t.c_str()).x, len = (float)ImTextCountCharsFromUtf8(p.t.c_str(), nullptr);
    const float width = full + space * std::max(0.f, len - 1);
    if (!dl) return width;
    const int fx = c.wmFxAll || p.el == WE_Name ? c.wmFx : 0;
    const bool under = c.wmStyle == 2;
    auto glyphs = [&](ImVec2 off, ImU32 one, bool own) {
        float x = 0, t = WmTime();
        int shown = 1 << 20, i = 0;
        if (fx == 4 && g_cfg.animations) {                 // typed, held, erased
            float cyc = std::fmod(t, len * 0.16f + 3.6f), type = len * 0.11f;
            shown = cyc < type ? (int)(cyc / 0.11f) + 1 : cyc < type + 3 ? 1 << 20 : (int)(len - (cyc - type - 3) / 0.05f);
        }
        for (const char *s = p.t.c_str(), *e = s + p.t.size(); s < e && i < shown; ++i) {
            unsigned ch; int n = ImTextCharFromUtf8(&ch, s, e);
            if (n <= 0) break;
            s += n;
            const ImFontGlyph* g = font->FindGlyph((ImWchar)ch);
            ImU32 col = one; float dy = 0;
            if (fx == 5) dy = std::sin(t * 4 + i * 0.6f) * px * 0.10f;
            if (own) switch (fx) {
                case 1: col = Hsv(t * 0.22f - x / (px * 14), 0.62f, 1.f); break;
                case 2: { float d = (x - (std::fmod(t * px * 5, width + px * 9) - px * 3)) / (px * 1.4f); col = LerpCol(WithAlpha(p.col, 0.72f), IM_COL32_WHITE, std::exp(-d * d)); break; }
                case 3: col = WithAlpha(p.col, 0.60f + 0.40f * std::sin(t * 3)); break;
                case 6: col = LerpCol(p.col, Accent(), 0.5f + 0.5f * std::sin(t * 2 - x / (px * 2))); break;
            }
            if (g) { font->RenderChar(dl, px, ImVec2(at.x + off.x + x, at.y + off.y + dy), A(col), (ImWchar)ch); x += g->AdvanceX * px / font->FontSize + space; }
        }
    };
    const bool letters = fx > 0 || space > 0.01f;
    auto put = [&](ImVec2 off, ImU32 col, bool own) { if (letters) glyphs(off, col, own); else dl->AddText(font, px, ImVec2(at.x + off.x, at.y + off.y), A(col), p.t.c_str()); };
    if (c.wmOutline) { float o = std::max(1.f, px / 15.5f); for (int i = 0; i < 8; ++i) if (i != 4) put(ImVec2((i % 3 - 1) * o, (i / 3 - 1) * o), RGBA(0, 0, 0, 0.55f), false); put(ImVec2(o, o), RGBA(0, 0, 0, 0.55f), false); }
    else if (under) put(ImVec2(1, 1), RGBA(0, 0, 0, 0.7f), false);
    put(ImVec2(0, 0), p.col, true);
    return width;
}

const char* kWmIcons[] = {"Точка", "Кольцо", "Квадрат", "Ромб", "Молния", "Глаз", "Прицел", "Дом", "Человек", "График", "Часы"};
void WmIcon(ImDrawList* dl, ImVec2 o, float r) {
    const Config& c = g_cfg;
    ImU32 col = c.wmColOn ? Col3(c.wmDotCol) : c.wmIcon ? Accent() : RGBA(52, 211, 120);
    if (c.wmPulse) {
        float pulse = 0.5f + 0.5f * std::sin(g_time * 3.0f);
        dl->AddCircleFilled(o, r + 4 * S * c.wmScale * pulse, A(WithAlpha(col, 0.18f * (1 - pulse * 0.6f))), 24);
    }
    static const Icon ic[] = {IC_BOLT, IC_EYE, IC_TARGET, IC_HOME, IC_USER, IC_CHART, IC_CLOCK};
    switch (c.wmIcon) {
    case 0: dl->AddCircleFilled(o, r, A(col), 24); break;
    case 1: dl->AddCircle(o, r * 0.8f, A(col), 24, r * 0.35f); break;
    case 2: dl->AddRectFilled(ImVec2(o.x - r * 0.75f, o.y - r * 0.75f), ImVec2(o.x + r * 0.75f, o.y + r * 0.75f), A(col), r * 0.25f); break;
    case 3: dl->AddQuadFilled(ImVec2(o.x, o.y - r), ImVec2(o.x + r, o.y), ImVec2(o.x, o.y + r), ImVec2(o.x - r, o.y), A(col)); break;
    default: DrawIcon(dl, ic[std::clamp(c.wmIcon - 4, 0, 6)], o, r, A(col)); break;
    }
}

// One plate: shadow, glow, background, edge, line. r < 0: a bar across the screen.
void WmPlate(ImDrawList* dl, ImVec2 a, ImVec2 b, float r, float k, bool glass) {
    const Config& c = g_cfg;
    const bool bar = r < 0;
    const float h = b.y - a.y, t = WmTime();
    r = bar ? 0.f : std::min(r, h * 0.5f);
    if (c.wmGlow > 0.01f) { float s = 16 * S * k; Shadow(dl, ImVec2(a.x, a.y - s * 0.35f), ImVec2(b.x, b.y - s * 0.35f), r, s, c.wmGlow, c.wmColOn ? Col3(c.wmGlowCol) : Accent()); }
    Shadow(dl, a, b, r, 10 * S, c.wmShadow * c.wmAlpha);
    if (!c.wmFill) Panel(dl, a, b, Col3(c.wmBgCol, c.wmAlpha), r, glass);
    else {
        if (glass) BlurRect(dl, a, b, r, g_alpha);
        float al = c.wmAlpha * (glass ? c.blurTint : 1.f), m = c.wmFill == 2 ? 0.5f + 0.5f * std::sin(t * 1.2f) : 0.f;
        ImU32 c1 = Col3(c.wmBgCol, al), c2 = Col3(c.wmFillCol, al), L = LerpCol(c1, c2, m), R = LerpCol(c2, c1, m);
        int v0 = dl->VtxBuffer.Size;
        dl->AddRectFilled(a, b, IM_COL32_WHITE, r);
        for (int i = v0; i < dl->VtxBuffer.Size; ++i) { ImDrawVert& v = dl->VtxBuffer[i]; v.col = A(WithAlpha(LerpCol(L, R, std::clamp((v.pos.x - a.x) / std::max(1.f, b.x - a.x), 0.f, 1.f)), (v.col >> IM_COL32_A_SHIFT) / 255.f)); }
    }
    if (c.wmBorder) {
        const float th = c.wmEdgeW * (c.wmEdgeW > 1.01f ? S : 1.f);
        ImU32 col = c.wmColOn ? Col3(c.wmEdgeCol) : IM_COL32_WHITE;
        if (!c.wmEdge) dl->AddRect(a, b, A(WithAlpha(col, std::min(1.f, c.wmEdgeA * c.wmAlpha / 0.93f))), r, 0, th);
        else {
            // short pieces of the outline, each with its own colour
            dl->PathRect(a, b, r);
            std::vector<ImVec2> q(dl->_Path.Data, dl->_Path.Data + dl->_Path.Size), v;
            dl->PathClear();
            float per = 0;
            for (size_t i = 0; i < q.size(); ++i) { ImVec2 n = q[(i + 1) % q.size()]; per += std::hypot(n.x - q[i].x, n.y - q[i].y); }
            const float step = std::max(8 * S, per / 160);
            for (size_t i = 0; i < q.size(); ++i) {
                ImVec2 n = q[(i + 1) % q.size()]; float l = std::hypot(n.x - q[i].x, n.y - q[i].y); int m = std::max(1, (int)(l / step));
                for (int j = 0; j < m; ++j) v.push_back(ImVec2(q[i].x + (n.x - q[i].x) * j / m, q[i].y + (n.y - q[i].y) * j / m));
            }
            float at = 0; per = std::max(per, 1.f);
            for (size_t i = 0; i < v.size(); ++i) {
                ImVec2 n = v[(i + 1) % v.size()]; float l = std::hypot(n.x - v[i].x, n.y - v[i].y), f = (at + l * 0.5f) / per; at += l;
                ImU32 s;
                if (c.wmEdge == 1) { float d = f - t * 0.18f; d -= std::floor(d); s = LerpCol(WithAlpha(col, c.wmEdgeA), Accent(), std::pow(d, 5.f)); }      // a light with a tail
                else if (c.wmEdge == 2) s = Hsv(f - t * 0.12f, 0.70f, 1.f);
                else s = LerpCol(col, Accent(), 0.5f + 0.5f * std::sin((f - t * 0.10f) * IM_PI * 4));
                dl->AddLine(v[i], n, A(s), th);
            }
        }
    }
    const int line = c.wmLine ? c.wmLine : c.wmStyle == 1 ? 2 : 1;
    const float in = bar ? 0.f : std::max(r * 0.8f, 6 * S * k), lw = 3 * S;
    if (line == 2) dl->AddRectFilled(ImVec2(a.x, a.y + h * 0.22f), ImVec2(a.x + lw, b.y - h * 0.22f), A(Accent()), 2 * S);
    if (line == 3) dl->AddRectFilled(ImVec2(a.x + in, b.y - lw * 0.7f), ImVec2(b.x - in, b.y), A(Accent()), 2 * S);
    if (line == 4) dl->AddRectFilled(ImVec2(a.x + in, a.y), ImVec2(b.x - in, a.y + lw * 0.7f), A(Accent()), 2 * S);
}

void WmGraph(ImDrawList* dl, float x, float cy, float w, float h) {
    ImVec2 pt[60];
    for (int i = 0; i < 60; ++i) {
        float ms = g_wmGraph[(g_wmGraphI + i) % 60] * 1000.f, bh = std::clamp(ms / 40.f, 0.04f, 1.f) * h * 0.55f, bx = x + i * w / 60;
        pt[i] = ImVec2(bx, cy + h * 0.275f - bh);
        if (!g_cfg.wmGraphKind) dl->AddRectFilled(pt[i], ImVec2(bx + w / 60, cy + h * 0.275f), A(ms > 34.f ? RGBA(255, 120, 120) : Accent(0.8f)));
    }
    if (g_cfg.wmGraphKind) dl->AddPolyline(pt, 60, A(Accent()), 0, 1.4f * S);
}

// Measures (dl == nullptr) or paints the whole thing with its corner at o. width: the plate, which follows the text smoothly.
// side: 0 left, 1 centre, 2 right - the free space of a bar and of a column.
ImVec2 WmBody(ImDrawList* dl, const std::vector<WmPart>& parts, float k, ImVec2 o, float width, int side, bool glass) {
    const Config& c = g_cfg;
    const bool chips = c.wmStyle == 3, bar = c.wmStyle == 4, col = c.wmColumn && !bar;
    const float px = F_Body->FontSize * k * c.wmTextK, h = c.wmHeight * S * k, gap = c.wmGap * S * k, pad = c.wmStyle == 2 ? std::min(c.wmPad, 4.f) * S * k : c.wmPad * S * k;
    const float icon = c.wmDot ? (c.wmIcon > 3 ? 7 : 5) * S * k : 0.f, iconW = icon > 0 ? icon * 2 + (parts.empty() ? 0.f : gap) : 0.f, gw = c.wmGraphW * S * k;
    const float sepW = c.wmSep == 4 ? 0.f : F_Body->CalcTextSizeA(px, FLT_MAX, 0.f, "|").x;
    const float r = bar ? -1.f : c.wmRadOn ? c.wmRad * S * k : c.wmStyle == 1 ? 7 * S * k : col && !chips ? 12 * S * k : h * 0.5f;
    std::vector<float> w(parts.size());
    float sum = 0, widest = 0;
    for (size_t i = 0; i < parts.size(); ++i) { w[i] = parts[i].el == WE_Graph ? gw : WmString(nullptr, parts[i], px, ImVec2()); sum += w[i]; widest = std::max(widest, w[i] + (i ? 0.f : iconW)); }
    auto draw = [&](size_t i, float x, float cy) {
        if (parts[i].el == WE_Graph) WmGraph(dl, x, cy, gw, h); else WmString(dl, parts[i], px, ImVec2(x, cy - px * 0.5f));
    };
    const float n = (float)parts.size();
    if (col) {                                            // one under another
        const float row = chips ? h : std::max(px * 1.35f, h * 0.66f), vp = chips ? 0.f : h * 0.22f, vg = chips ? gap * 0.6f : 0.f;
        ImVec2 size(widest + pad * 2, std::max(1.f, n) * row + std::max(0.f, n - 1) * vg + vp * 2);
        if (!dl) return size;
        if (!chips && c.wmStyle != 2) WmPlate(dl, o, ImVec2(o.x + width, o.y + size.y), r, k, glass);
        if (parts.empty() && icon > 0) WmIcon(dl, ImVec2(o.x + pad + icon, o.y + size.y * 0.5f), icon);
        for (size_t i = 0; i < parts.size(); ++i) {
            float own = w[i] + (i ? 0.f : iconW), y = o.y + vp + i * (row + vg), x = o.x + (side == 0 ? 0.f : (width - own - pad * 2) * (side == 1 ? 0.5f : 1.f));
            if (chips) WmPlate(dl, ImVec2(x, y), ImVec2(x + own + pad * 2, y + row), r, k, glass);
            x += pad;
            if (!i && icon > 0) { WmIcon(dl, ImVec2(x + icon, y + row * 0.5f), icon); x += iconW; }
            draw(i, x, y + row * 0.5f);
        }
        return size;
    }
    if (chips) {
        ImVec2 size(sum + iconW + std::max(1.f, n) * pad * 2 + std::max(0.f, n - 1) * gap * 0.7f, h);
        if (!dl) return size;
        float x = o.x;
        if (parts.empty()) { WmPlate(dl, o, ImVec2(o.x + size.x, o.y + h), r, k, glass); WmIcon(dl, ImVec2(o.x + pad + icon, o.y + h * 0.5f), icon); }
        for (size_t i = 0; i < parts.size(); ++i) {
            float own = w[i] + (i ? 0.f : iconW) + pad * 2;
            WmPlate(dl, ImVec2(x, o.y), ImVec2(x + own, o.y + h), r, k, glass);
            float tx = x + pad;
            if (!i && icon > 0) { WmIcon(dl, ImVec2(tx + icon, o.y + h * 0.5f), icon); tx += iconW; }
            draw(i, tx, o.y + h * 0.5f);
            x += own + gap * 0.7f;
        }
        return size;
    }
    float total = pad * 2 + iconW + sum;
    for (size_t i = 1; i < parts.size(); ++i) total += parts[i].el == WE_Graph ? gap : gap * 2 + sepW;
    if (!dl) return ImVec2(total, h);
    ImVec2 b(o.x + width, o.y + h);
    if (c.wmStyle != 2) WmPlate(dl, o, b, r, k, glass);
    float x = o.x + pad + (bar ? std::max(0.f, width - total) * side * 0.5f : 0.f), cy = o.y + h * 0.5f;
    const ImU32 sc = c.wmColOn ? Col3(c.wmSepCol) : IM_COL32_WHITE;
    if (icon > 0) { WmIcon(dl, ImVec2(x + icon, cy), icon); x += iconW; }
    dl->PushClipRect(ImVec2(o.x - 4, o.y - 4), ImVec2(b.x + 4, b.y + 4), true);
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) {
            x += gap;
            if (parts[i].el != WE_Graph) {
                const float mx = x + sepW * 0.5f, u = px * 0.5f;
                if (c.wmSep == 0) dl->AddText(F_Body, px, ImVec2(x, cy - px * 0.5f), A(WithAlpha(sc, c.wmColOn ? 0.6f : 0.22f)), "|");
                else if (c.wmSep == 1) dl->AddCircleFilled(ImVec2(mx, cy), px * 0.13f, A(WithAlpha(sc, 0.5f)), 12);
                else if (c.wmSep == 2) dl->AddLine(ImVec2(mx + u * 0.4f, cy - u * 0.8f), ImVec2(mx - u * 0.4f, cy + u * 0.8f), A(WithAlpha(sc, 0.4f)), 1.3f * S);
                else if (c.wmSep == 3) { dl->PathLineTo(ImVec2(mx - u * 0.25f, cy - u * 0.5f)); dl->PathLineTo(ImVec2(mx + u * 0.25f, cy)); dl->PathLineTo(ImVec2(mx - u * 0.25f, cy + u * 0.5f)); dl->PathStroke(A(WithAlpha(sc, 0.5f)), 0, 1.4f * S); }
                x += sepW + gap;
            }
        }
        draw(i, x, cy);
        x += w[i];
    }
    dl->PopClipRect();
    return ImVec2(total, h);
}

// ================================================================== on the screen
bool g_wmDrag = false;
ImVec2 g_wmGrab;
ImVec4 g_wmRect;                                    // x0 y0 x1 y1 of the last frame
void DrawWatermark(ImDrawList* dl, ImVec2 disp) {
    Config& c = g_cfg;
    g_fpsTimer -= g_dt;
    if (g_fpsTimer <= 0) { g_fpsTimer = 0.25f; g_fpsShown = ImGui::GetIO().Framerate; }
    // frame times of the last two seconds
    static float gt = 0.f, gmax = 0.f;
    gmax = std::max(gmax, g_dt); gt += g_dt;
    if (gt >= 1 / 30.f) { g_wmGraph[g_wmGraphI] = gmax; g_wmGraphI = (g_wmGraphI + 1) % 60; gt = 0.f; gmax = 0.f; }

    const bool edit = g_open && c.tab == kTabWm;
    WmData d = WmRead();
    std::vector<WmPart> parts = c.watermark ? WmParts(d) : std::vector<WmPart>();
    static std::vector<WmPart> last;                 // still there while it fades out
    const bool run = d.inGame && !d.inMenu, place = edit || c.wmShow == 0 || (c.wmShow == 1 && run) || (c.wmShow == 2 && d.inMenu) || (c.wmShow == 3 && !g_open);
    const bool want = c.watermark && !parts.empty() && !c.cleanScreen && place;
    if (want) last = parts;
    g_wmAnim = Approach(g_wmAnim, want ? 1.f : 0.f, 9.f);
    if (!want) g_wmDrag = false;
    if (g_wmAnim <= 0.002f || last.empty()) return;

    const bool bar = c.wmStyle == 4;
    const int side = c.wmPos == 1 || c.wmPos == 3 ? 0 : (c.wmPos == 2 || c.wmPos == 5) ? 2 : 1;
    ImVec2 size = WmBody(nullptr, last, c.wmScale, ImVec2(), 0, side, false);
    if (bar) g_wmWidth = disp.x; else g_wmWidth = g_wmWidth <= 0 || c.wmStyle == 3 ? size.x : Approach(g_wmWidth, size.x, 12.f);
    const float h = size.y, e = EaseOut(g_wmAnim), m = bar ? 0.f : 12 * S;
    const bool top = c.wmPos <= 2;
    const float away = c.wmEnter == 1 ? 0.f : (1 - e) * (h + 16 * S);
    auto homeX = [&](int s) { return s == 0 ? m : s == 2 ? disp.x - m - g_wmWidth : (disp.x - g_wmWidth) * 0.5f; };
    float x = homeX(side), y = top ? m : disp.y - h - m;
    if (!bar) x = std::clamp(x + c.wmOffX * S, 0.f, std::max(0.f, disp.x - g_wmWidth));
    y += c.wmOffY * S;
    if (g_wmAnim > 0.99f) y = std::clamp(y, 0.f, std::max(0.f, disp.y - h));

    // ---- moved with the mouse while its tab is open
    ImGuiIO& io = ImGui::GetIO();
    bool hov = false;
    if (edit && g_openAnim > 0.9f && want) {
        hov = io.MousePos.x >= x && io.MousePos.x <= x + g_wmWidth && io.MousePos.y >= y && io.MousePos.y <= y + h && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        if (hov && !g_wmDrag && ImGui::IsMouseClicked(0)) { g_wmDrag = true; g_dragging = false; g_wmGrab = ImVec2(io.MousePos.x - x, io.MousePos.y - y); ImGui::ClearActiveID(); }
    } else g_wmDrag = false;
    if (g_wmDrag) {
        x = bar ? 0.f : std::clamp(io.MousePos.x - g_wmGrab.x, 0.f, std::max(0.f, disp.x - g_wmWidth));
        y = std::clamp(io.MousePos.y - g_wmGrab.y, 0.f, std::max(0.f, disp.y - h));
        if (std::fabs(io.MouseDelta.x) + std::fabs(io.MouseDelta.y) > 0) {      // the nearest of the six places, the rest is the shift
            float mid = (x + g_wmWidth * 0.5f) / disp.x;
            int s = bar ? side : mid < 1 / 3.f ? 0 : mid > 2 / 3.f ? 2 : 1;
            bool up = y + h * 0.5f < disp.y * 0.5f;
            c.wmPos = up ? (s == 0 ? 1 : s == 1 ? 0 : 2) : (s == 0 ? 3 : s == 1 ? 4 : 5);
            c.wmOffX = bar ? 0.f : (x - homeX(s)) / S;
            c.wmOffY = (y - (up ? m : disp.y - h - m)) / S;
            if (std::fabs(c.wmOffX) < 8) { c.wmOffX = 0; x = homeX(s); }
            if (std::fabs(c.wmOffY) < 8) { c.wmOffY = 0; y = up ? m : disp.y - h - m; }
        }
        if (!ImGui::IsMouseDown(0)) { g_wmDrag = false; ConfigMarkDirty(); }
    }
    const bool nowTop = c.wmPos <= 2;
    if (std::fabs(c.wmOffX) < 40 && std::fabs(c.wmOffY) < 200) g_edge[c.wmPos] = std::max(0.f, (nowTop ? y + h : disp.y - y) * e);
    y += top ? -away : away;
    g_wmRect = ImVec4(x, y, x + g_wmWidth, y + h);
    const float sa = g_alpha;
    g_alpha = e * (edit ? std::max(c.wmOpacity, 0.35f) : c.wmOpacity);
    WmBody(dl, last, c.wmScale, ImVec2(x, y), g_wmWidth, side, c.wmStyle != 2 && OverGlass(dl, c.blurHud));
    g_alpha = 1.f;
    if (hov || g_wmDrag) { dl->AddRect(ImVec2(x - 4 * S, y - 4 * S), ImVec2(x + g_wmWidth + 4 * S, y + h + 4 * S), Accent(g_wmDrag ? 1.f : 0.6f), 6 * S, 0, 1.5f * S); ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll); }
    g_alpha = sa;
}

// ================================================================== the tab
int g_wmSub = 0;
Config g_wmPrev; bool g_wmHasPrev = false;           // the look before a ready one was chosen
// Everything about the look; the contents, the texts and the place are not the look.
void WmCopyLook(Config& d, const Config& s) {
    d.wmStyle = s.wmStyle; d.wmAlpha = s.wmAlpha; d.wmBorder = s.wmBorder; d.wmTextAccent = s.wmTextAccent; d.wmFont = s.wmFont; d.wmSep = s.wmSep; d.wmLine = s.wmLine; d.wmIcon = s.wmIcon; d.wmDot = s.wmDot;
    d.wmFill = s.wmFill; d.wmEdge = s.wmEdge; d.wmFx = s.wmFx; d.wmFxAll = s.wmFxAll; d.wmUpper = s.wmUpper; d.wmPulse = s.wmPulse; d.wmColOn = s.wmColOn; d.wmOutline = s.wmOutline; d.wmRadOn = s.wmRadOn; d.wmColumn = s.wmColumn;
    d.wmHeight = s.wmHeight; d.wmPad = s.wmPad; d.wmGap = s.wmGap; d.wmRad = s.wmRad; d.wmEdgeW = s.wmEdgeW; d.wmEdgeA = s.wmEdgeA; d.wmShadow = s.wmShadow; d.wmGlow = s.wmGlow; d.wmFxSpeed = s.wmFxSpeed; d.wmOpacity = s.wmOpacity; d.wmTextK = s.wmTextK; d.wmSpace = s.wmSpace;
    for (auto m : {&Config::wmBgCol, &Config::wmFillCol, &Config::wmNameCol, &Config::wmTextCol, &Config::wmSepCol, &Config::wmDotCol, &Config::wmEdgeCol, &Config::wmGlowCol}) memcpy(d.*m, s.*m, sizeof(float) * 3);
}
const char* kWmLooks[] = {"Стандарт", "Минимал", "Неон", "Радуга", "Стекло", "Терминал", "Золото", "Капсулы", "Полоса", "Кибер", "Лёд", "Карточка"};
void WmLook(int i, Config& c) {
    WmCopyLook(c, Config());
    auto set = [](float* d, float r, float g, float b) { d[0] = r; d[1] = g; d[2] = b; };
    switch (i) {
    case 1: c.wmStyle = 2; c.wmDot = false; c.wmSep = 1; break;
    case 2: c.wmStyle = 1; c.wmRadOn = true; c.wmRad = 12; c.wmLine = 1; c.wmEdge = 1; c.wmEdgeW = 1.8f; c.wmGlow = 0.6f; c.wmFx = 6; c.wmIcon = 4; break;
    case 3: c.wmEdge = 2; c.wmEdgeW = 1.8f; c.wmFx = 1; c.wmGlow = 0.2f; c.wmSep = 1; break;
    case 4: c.wmAlpha = 0.35f; c.wmHeight = 40; c.wmPad = 18; c.wmRadOn = true; c.wmRad = 14; c.wmEdgeA = 0.30f; c.wmShadow = 0.3f; c.wmSep = 4; c.wmGap = 7; break;
    case 5: c.wmStyle = 1; c.wmRadOn = true; c.wmRad = 2; c.wmLine = 1; c.wmColOn = true; set(c.wmBgCol, 0, 0.03f, 0.01f); set(c.wmNameCol, 0.35f, 1, 0.45f); set(c.wmTextCol, 0.25f, 0.8f, 0.35f); set(c.wmSepCol, 0.25f, 0.8f, 0.35f); set(c.wmDotCol, 0.35f, 1, 0.45f); set(c.wmEdgeCol, 0.25f, 0.9f, 0.35f); c.wmEdgeA = 0.4f; c.wmSep = 3; c.wmIcon = 2; c.wmFx = 4; c.wmSpace = 1; break;
    case 6: c.wmStyle = 1; c.wmRadOn = true; c.wmRad = 8; c.wmLine = 1; c.wmColOn = true; c.wmFill = 1; set(c.wmBgCol, 0.10f, 0.07f, 0.02f); set(c.wmFillCol, 0.24f, 0.17f, 0.05f); set(c.wmNameCol, 1, 0.82f, 0.40f); set(c.wmTextCol, 0.92f, 0.83f, 0.62f); set(c.wmSepCol, 1, 0.8f, 0.4f); set(c.wmDotCol, 1, 0.78f, 0.30f); set(c.wmEdgeCol, 1, 0.8f, 0.4f); set(c.wmGlowCol, 1, 0.7f, 0.2f); c.wmEdgeA = 0.55f; c.wmFx = 2; c.wmGlow = 0.25f; c.wmFont = 2; c.wmIcon = 3; break;
    case 7: c.wmStyle = 3; c.wmPad = 12; c.wmHeight = 30; break;
    case 8: c.wmStyle = 4; c.wmHeight = 28; c.wmLine = 3; c.wmBorder = false; c.wmAlpha = 0.8f; c.wmSep = 1; break;
    case 9: c.wmStyle = 1; c.wmRadOn = true; c.wmRad = 0; c.wmLine = 3; c.wmColOn = true; c.wmFill = 2; set(c.wmBgCol, 0.10f, 0.02f, 0.14f); set(c.wmFillCol, 0.02f, 0.12f, 0.18f); set(c.wmNameCol, 1, 0.25f, 0.65f); set(c.wmTextCol, 0.45f, 0.95f, 1); set(c.wmSepCol, 1, 0.25f, 0.65f); set(c.wmDotCol, 0.45f, 0.95f, 1); set(c.wmEdgeCol, 1, 0.25f, 0.65f); set(c.wmGlowCol, 1, 0.2f, 0.6f); c.wmEdgeA = 0.7f; c.wmGlow = 0.35f; c.wmSep = 2; c.wmUpper = true; c.wmFont = 3; c.wmIcon = 4; break;
    case 10: c.wmColOn = true; c.wmFill = 1; c.wmAlpha = 0.6f; set(c.wmBgCol, 0.10f, 0.20f, 0.30f); set(c.wmFillCol, 0.30f, 0.50f, 0.65f); set(c.wmNameCol, 0.92f, 0.98f, 1); set(c.wmTextCol, 0.80f, 0.93f, 1); set(c.wmSepCol, 1, 1, 1); set(c.wmDotCol, 0.65f, 0.92f, 1); set(c.wmEdgeCol, 0.80f, 0.95f, 1); set(c.wmGlowCol, 0.5f, 0.8f, 1); c.wmEdgeA = 0.5f; c.wmGlow = 0.2f; c.wmFx = 2; break;
    case 11: c.wmColumn = true; c.wmStyle = 1; c.wmRadOn = true; c.wmRad = 12; c.wmPad = 16; c.wmTextAccent = true; break;
    }
}

void WmPreview() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const Config& c = g_cfg;
    const float w = ImGui::GetContentRegionAvail().x;
    WmData d = WmRead();
    if (!d.inGame || d.inMenu || d.day <= 0) { d.inGame = true; d.inMenu = false; d.day = 2; d.dayMax = 5; }      // outside a run: an example
    if (d.run < 0) d.run = 754;
    if (d.dist < 0) { d.dist = 7.4f; d.enemy = "Гренни"; }
    std::vector<WmPart> parts = WmParts(d);
    float k = c.wmScale;
    ImVec2 s = WmBody(nullptr, parts, k, ImVec2(), 0, 1, false);
    const float room = w - 28 * S;
    if (c.wmStyle != 4 && s.x > room) { k *= room / s.x; s = WmBody(nullptr, parts, k, ImVec2(), 0, 1, false); }
    const float h = Anim("##wmprev", std::max(92 * S, s.y + 40 * S), 14.f);
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    GradientRect(dl, p, b, A(RGBA(58, 70, 82)), A(RGBA(26, 31, 38)), CardR());
    dl->PushClipRect(p, b, true);
    if (parts.empty()) { const char* t = "Всё выключено: выберите строки в разделе «Состав»"; ImVec2 ts = TextSize(F_Body, t); Text(dl, F_Body, ImVec2(p.x + (w - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), IM_COL32_WHITE, t); }
    else {
        const float sa = g_alpha;
        g_alpha *= std::max(c.wmOpacity, 0.2f);
        float bw = c.wmStyle == 4 ? w : s.x;
        WmBody(dl, parts, k, ImVec2(p.x + (w - bw) * 0.5f, p.y + (h - s.y) * 0.5f), bw, 1, false);
        g_alpha = sa;
    }
    dl->PopClipRect();
    dl->AddRect(p, b, A(Edge()), CardR());
    ImGui::Dummy(ImVec2(w, h + RowGap()));
}

void WmReady() {
    Config& c = g_cfg;
    SectionLabel("ГОТОВЫЕ ВИДЫ  ·  СТРОКИ И МЕСТО НЕ МЕНЯЮТСЯ");
    const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    const int cols = 3, n = (int)std::size(kWmLooks);
    ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * (cols - 1)) / cols, 62 * S);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    static const std::vector<WmPart> none;
    for (int i = 0; i < n; ++i) {
        ImVec2 a(g.x + (i % cols) * (cell.x + gap), g.y + (i / cols) * (cell.y + gap)), b(a.x + cell.x, a.y + cell.y);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##look", cell)) { WmCopyLook(g_wmPrev, c); g_wmHasPrev = true; WmLook(i, c); ConfigMarkDirty(); }
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        ImGui::PopID();
        Card(dl, a, b, hv, false, 11.f);
        // a small sample painted with that look
        Config keep; WmCopyLook(keep, c);
        WmLook(i, c); c.wmColumn = false;
        std::vector<WmPart> v = {{WE_Name, c.wmUpper ? "ZEN" : "Zen", c.wmFont == 3 ? &F_Big : &F_Semi, c.wmTextAccent ? Accent() : c.wmColOn ? Col3(c.wmNameCol) : C_TEXT}, {WE_Fps, "60", c.wmFont == 3 ? &F_Big : &F_Body, c.wmColOn ? Col3(c.wmTextCol) : RGBA(200, 205, 214)}};
        ImVec2 s = WmBody(nullptr, v, 0.72f, ImVec2(), 0, 1, false);
        dl->PushClipRect(a, b, true);
        float bw = c.wmStyle == 4 ? cell.x - 16 * S : s.x;
        WmBody(dl, v, 0.72f, ImVec2((a.x + b.x - bw) * 0.5f, a.y + 21 * S - s.y * 0.5f), bw, 1, false);
        dl->PopClipRect();
        WmCopyLook(c, keep);
        ImVec2 ts = TextSize(F_Small, kWmLooks[i]);
        Text(dl, F_Small, ImVec2((a.x + b.x - ts.x) * 0.5f, b.y - 19 * S), LerpCol(C_DIM, C_TEXT, hv), kWmLooks[i]);
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (n + cols - 1) / cols * (cell.y + gap)));
    ImGui::Dummy(ImVec2(w, 0));
    if (g_wmHasPrev && Button("wmback", "Вернуть прежний вид", ImVec2(200 * S, 36 * S), false, F_Body)) { Config now; WmCopyLook(now, c); WmCopyLook(c, g_wmPrev); WmCopyLook(g_wmPrev, now); ConfigMarkDirty(); }
    Note("Любой готовый вид можно доработать в соседних разделах. Водяной знак сохраняется в конфигах вместе с остальными настройками.");
}

void WmContents() {
    Config& c = g_cfg;
    SectionLabel("СТРОКИ И ИХ ПОРЯДОК");
    std::vector<int> v = WmOrder();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, h = 40 * S, bw = 30 * S, pad = 12 * S;
    int from = -1, to = -1;
    for (int k = 0; k < WE_Count; ++k) {
        const int i = v[k];
        bool& on = c.*kWmEls[i].on;
        ImVec2 p = ImGui::GetCursorScreenPos();
        Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, false, 11.f);
        TextFit(dl, F_Body, ImVec2(p.x + 14 * S, p.y + (h - F_Body->FontSize) * 0.5f), on ? C_TEXT : C_DIM, kWmEls[i].name, w - 2 * bw - 100 * S);
        ImGui::PushID(4000 + i);
        ImGui::SetCursorScreenPos(ImVec2(p.x + w - pad - 40 * S - 2 * bw - 16 * S, p.y + 6 * S));
        if (Button("up", "↑", ImVec2(bw, h - 12 * S), false, F_Body) && k > 0) { from = k; to = k - 1; }
        ImGui::SetCursorScreenPos(ImVec2(p.x + w - pad - 40 * S - bw - 10 * S, p.y + 6 * S));
        if (Button("dn", "↓", ImVec2(bw, h - 12 * S), false, F_Body) && k + 1 < WE_Count) { from = k; to = k + 1; }
        ImVec2 sp(p.x + w - pad - 40 * S, p.y + (h - 22 * S) * 0.5f);
        ImGui::SetCursorScreenPos(sp);
        if (ImGui::InvisibleButton("##on", ImVec2(40 * S, 22 * S))) { on = !on; ConfigMarkDirty(); }
        Switch(dl, sp, Anim(ImGui::GetID("t"), on ? 1.f : 0.f, 14.f), ImGui::IsItemHovered() ? 1.f : 0.f);
        ImGui::PopID();
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
        ImGui::Dummy(ImVec2(w, 0));
    }
    if (from >= 0) {
        std::swap(v[from], v[to]);
        c.wmOrder.clear();
        for (int i : v) c.wmOrder += (c.wmOrder.empty() ? "" : ",") + std::to_string(i);
        ConfigMarkDirty();
    }
    ImGui::Dummy(ImVec2(0, 4 * S));
    if (Button("wmord", "Порядок как был", ImVec2(170 * S, 36 * S), false, F_Body)) { c.wmOrder.clear(); ConfigMarkDirty(); }
    SectionLabel("ТЕКСТЫ");
    TextRow("wtx", "Название", &c.wmText, "ZenClient");
    if (c.wmNoteOn) TextRow("wnt", "Свой текст", &c.wmNote, "например: {fps} к/с, враг в {dist}");
    Note("В оба текста можно вставлять значения: {fps} {ms} {time} {date} {coins} {day} {run} {enemy} {dist} {mods} {where} {version}");
    SegRow("wtf", "Вид времени", &c.wmTimeFmt, {"21:45", "21:45:30", "9:45 PM"});
    if (c.wmGraph) {
        SegRow("wgk", "График", &c.wmGraphKind, {"Столбики", "Линия"});
        SliderRow("wgw", "Ширина графика", &c.wmGraphW, 30.f, 200.f, "%.0f px");
    }
}

void WmShape() {
    Config& c = g_cfg;
    SectionLabel("ФОРМА");
    SegRow("wsty", "Стиль", &c.wmStyle, {"Капсула", "Плашка", "Только текст", "По отдельности", "Полоса"});
    if (c.wmStyle != 4) ToggleRow("wcl", "Столбиком", "Строки друг под другом", &c.wmColumn);
    SliderRow("wsc", "Размер", &c.wmScale, 0.6f, 2.f, "x%.2f");
    SliderRow("whe", "Высота", &c.wmHeight, 22.f, 64.f, "%.0f px");
    SliderRow("wpa", "Поля по бокам", &c.wmPad, 4.f, 40.f, "%.0f px");
    SliderRow("wga", "Расстояние между строками", &c.wmGap, 2.f, 30.f, "%.0f px");
    if (c.wmStyle != 2 && c.wmStyle != 4) {
        ToggleRow("wro", "Своё скругление", nullptr, &c.wmRadOn, true);
        if (c.wmRadOn) SliderRow("wra", "Скругление", &c.wmRad, 0.f, 32.f, "%.0f px");
    }
    SectionLabel("ТЕКСТ");
    SegRow("wfo", "Начертание", &c.wmFont, {"Обычное", "Среднее", "Полужирное", "Жирное"});
    SliderRow("wtk", "Размер текста", &c.wmTextK, 0.6f, 1.6f, "x%.2f");
    SliderRow("wsp", "Расстояние между буквами", &c.wmSpace, 0.f, 8.f, "%.1f px");
    ToggleRow("wup", "Заглавные буквы", nullptr, &c.wmUpper, true);
    ToggleRow("wou", "Обводка текста", nullptr, &c.wmOutline, true);
    SectionLabel("ДЕТАЛИ");
    if (!c.wmColumn && c.wmStyle != 3) SegRow("wse", "Разделитель", &c.wmSep, {"Черта", "Точка", "Косая", "Стрелка", "Нет"});
    if (c.wmStyle != 2) SegRow("wli", "Полоска цвета акцента", &c.wmLine, {"По стилю", "Нет", "Слева", "Снизу", "Сверху"});
    ToggleRow("wdt", "Значок", nullptr, &c.wmDot, true);
    if (c.wmDot) {
        ChoiceRow("wic", "Какой значок", &c.wmIcon, kWmIcons, (int)std::size(kWmIcons));
        ToggleRow("wpu", "Значок пульсирует", nullptr, &c.wmPulse, true);
    }
}

void WmColors() {
    Config& c = g_cfg;
    SectionLabel("ФОН");
    if (c.wmStyle == 2) Note("У стиля «Только текст» фона нет.");
    SegRow("wfi", "Заливка", &c.wmFill, {"Один цвет", "Переход", "Живой переход"});
    ColorRow("wbg", "Цвет фона", c.wmBgCol);
    if (c.wmFill) ColorRow("wb2", "Второй цвет", c.wmFillCol);
    PctRow("wal", "Непрозрачность фона", &c.wmAlpha, 0.2f, 1.f);
    PctRow("wop", "Непрозрачность всего знака", &c.wmOpacity, 0.1f, 1.f);
    if (c.blurOn) ToggleRow("wbl", "Размывать игру под фоном", "Общее для водяного знака, панели и радара", &c.blurHud);
    SectionLabel("ТЕКСТ И ДЕТАЛИ");
    ToggleRow("wta", "Название цветом акцента", nullptr, &c.wmTextAccent, true);
    ToggleRow("wco", "Свои цвета", "Без них текст и значок обычных цветов, а свечение — цвета акцента", &c.wmColOn);
    if (c.wmColOn) {
        if (!c.wmTextAccent) ColorRow("wc1", "Название", c.wmNameCol);
        ColorRow("wc2", "Остальной текст", c.wmTextCol);
        ColorRow("wc3", "Разделители", c.wmSepCol);
        ColorRow("wc4", "Значок", c.wmDotCol);
        ColorRow("wc5", "Рамка", c.wmEdgeCol);
        ColorRow("wc6", "Свечение", c.wmGlowCol);
    }
}

void WmEffects() {
    Config& c = g_cfg;
    static const char* fx[] = {"Нет", "Радуга", "Блик", "Пульсация", "Печатается", "Волна", "Перелив в акцент"};
    static const char* edge[] = {"Обычная", "Бегущий огонёк", "Радуга", "Два цвета по кругу"};
    SectionLabel("ТЕКСТ");
    ChoiceRow("wfx", "Анимация", &c.wmFx, fx, (int)std::size(fx));
    if (c.wmFx) ToggleRow("wfa", "На всех строках, а не только на названии", nullptr, &c.wmFxAll, true);
    if (c.wmStyle != 2) {
        SectionLabel("РАМКА");
        ToggleRow("wbo", "Рамка", nullptr, &c.wmBorder, true);
        if (c.wmBorder) {
            ChoiceRow("wed", "Вид рамки", &c.wmEdge, edge, (int)std::size(edge));
            SliderRow("wew", "Толщина рамки", &c.wmEdgeW, 1.f, 5.f, "%.1f px");
            if (c.wmEdge < 2) PctRow("wea", "Заметность рамки", &c.wmEdgeA, 0.f, 1.f);
        }
        SectionLabel("СВЕТ И ТЕНЬ");
        PctRow("wgl", "Свечение", &c.wmGlow, 0.f, 1.f);
        PctRow("wsh", "Тень", &c.wmShadow, 0.f, 1.f);
    }
    SliderRow("wfs", "Скорость анимаций", &c.wmFxSpeed, 0.2f, 4.f, "x%.1f");
    if (!c.animations) Note("Анимации выключены во вкладке «Тема», поэтому всё стоит на месте.", true);
}

void WmPlace() {
    Config& c = g_cfg;
    SectionLabel("МЕСТО");
    Note("Водяной знак можно просто перетащить мышью по экрану, пока открыта эта вкладка. Возле краёв и середины он прилипает.", true);
    SegRow("wpos", "Положение", &c.wmPos, {"Верх", "Верх-лево", "Верх-право", "Низ-лево", "Низ", "Низ-право"});
    if (c.wmStyle != 4) SliderRow("wox", "Сдвиг по горизонтали", &c.wmOffX, -900.f, 900.f, "%.0f px");
    SliderRow("woy", "Сдвиг по вертикали", &c.wmOffY, -600.f, 600.f, "%.0f px");
    if ((c.wmOffX != 0 || c.wmOffY != 0) && Button("wmzero", "Убрать сдвиг", ImVec2(160 * S, 36 * S), false, F_Body)) { c.wmOffX = c.wmOffY = 0; ConfigMarkDirty(); }
    SectionLabel("ПОВЕДЕНИЕ");
    SegRow("wsw", "Когда показывать", &c.wmShow, {"Всегда", "В забеге", "В главном меню", "Меню закрыто"});
    SegRow("wen", "Появление", &c.wmEnter, {"Выезжает", "Проявляется"});
}

void TabWatermark() {
    Config& c = g_cfg;
    ToggleRow("wm", "Водяной знак", "Название и информация поверх игры", &c.watermark);
    WmPreview();
    SegRow("wmsub", nullptr, &g_wmSub, {"Виды", "Состав", "Форма", "Цвета", "Эффекты", "Место"});
    switch (g_wmSub) {
    case 1: WmContents(); return;
    case 2: WmShape(); break;
    case 3: WmColors(); break;
    case 4: WmEffects(); break;
    case 5: WmPlace(); return;
    default: WmReady(); return;
    }
    if (Button("wmreset", Confirming("wmreset") ? "Нажмите ещё раз" : "Сбросить вид", ImVec2(170 * S, 36 * S), Confirming("wmreset"), F_Body) && ConfirmClick("wmreset")) { WmCopyLook(g_wmPrev, c); g_wmHasPrev = true; WmLook(0, c); ConfigMarkDirty(); }
}
