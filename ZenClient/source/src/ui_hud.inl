// ZenClient - the HUD studio: widgets over the game, the warning at the edges and the editor that moves everything with the mouse.
// Included from ui.cpp inside its anonymous namespace, after ui_nav.inl.

const struct { const char* name; const char* desc; const char* looks[5]; } kWidgets[WG_Count] = {
    {"Компас", "Стороны света, враги, цель и метки по направлению взгляда", {"Лента", "Линия", "Крупный"}},
    {"Мини-карта", "План этажа вокруг вас: стены, путь, враги", {"Круг", "Квадрат", "Без фона"}},
    {"Карточки врагов", "Кто рядом, что делает и на каком этаже", {"Карточки", "Строки", "Полоски"}},
    {"Панель побега", "Сколько сделано у выхода и что дальше", {"Список", "Полоса", "Кольцо"}},
    {"Подсказка пути", "«Налево через 4 м» — куда свернуть до цели", {"Плашка", "Крупно", "Строка"}},
    {"Предмет в руках", "Что вы держите и где это пригодится", {"Плашка", "Крупно", "Строка"}},
    {"Отрыв от призрака", "На сколько метров вы впереди или позади", {"Число", "Шкала", "Строка"}},
    {"Таймер забега", "Время игры, рекорд и последние дела", {"Табло", "Неон", "Плашки", "Кольцо", "Капсула"}},
};
const char* const kPlaces[PL_Count] = {"Инфопанель", "Радар", "Маршрут", "Клавиши", "Скорость"};
int g_hudSub = 0, g_hudSel = 0;
bool g_hudHidden = false;                    // the key that hides all the widgets

void HudToggle() { g_hudHidden = !g_hudHidden; if (g_cfg.bindToast) Toast(g_hudHidden ? "Виджеты спрятаны" : "Виджеты снова на экране", TK_Info, TC_Game); }

void WidTimer(ImDrawList* dl, ImVec2 disp, bool sample);
void TimerRows();
void RecordsPage();

ImU32 WidCol(const Widget& w) { return w.accent ? Accent() : Col3(w.col); }
// The colours of the widgets. "In the colour of the theme" they are shades of one colour, otherwise every meaning has its own.
const ImU32 kAlarm = IM_COL32(255, 78, 92, 255);
ImU32 WidDim(const Widget& w) { return g_cfg.wdTheme ? LerpCol(C_DIM, LerpCol(WidCol(w), IM_COL32_WHITE, 0.30f), 0.55f) : C_DIM; }
ImU32 WidState(const Widget& w, int s) {
    if (!g_cfg.wdTheme) return StateCol(s);
    if (s == nav::FS_Chase && g_cfg.wdAlarm) return kAlarm;
    const ImU32 c = WidCol(w); return s == nav::FS_Chase || s == nav::FS_Search || s == nav::FS_Sound ? LerpCol(c, IM_COL32_WHITE, 0.45f) : c;      // the more awake, the brighter
}
ImU32 WidDist(const Widget& w, float d) { return !g_cfg.wdTheme ? DangerCol(d) : d >= 0 && d < 4 ? LerpCol(WidCol(w), IM_COL32_WHITE, 0.55f) : WidCol(w); }
ImU32 WidItem(const Widget& w, int cat) { return g_cfg.wdTheme ? LerpCol(WidCol(w), IM_COL32_WHITE, 0.45f) : ItemColor(cat); }
ImU32 GapCol(const Widget& w, bool good) { return !g_cfg.wdTheme ? (good ? RGBA(112, 224, 150) : RGBA(255, 120, 110)) : good ? WidCol(w) : LerpCol(WidCol(w), IM_COL32_WHITE, 0.70f); }
// Where a widget goes: its own place or a corner under what is already there.
ImVec2 WidPlace(int id, ImVec2 size, ImVec2 disp) {
    const Widget& w = g_cfg.wid[id];
    ImVec2 a;
    if (w.x >= 0 && w.y >= 0) a = FreeAt(w.x, w.y, size, disp);
    else {
        static const int edge[WG_Count] = {0, 5, 2, 1, 4, 4, 0, 0};
        const int e = edge[id]; const float y = TakeEdge(e, size.y, disp.y, id == WG_Turn && g_edge[4] <= 0 ? 70 * S : 0.f);
        a = ImVec2(e == 1 ? 12 * S : e == 2 || e == 5 ? disp.x - 12 * S - size.x : (disp.x - size.x) * 0.5f, y);
    }
    Boxed(id, a, ImVec2(a.x + size.x, a.y + size.y));
    return a;
}
void WidBack(ImDrawList* dl, ImVec2 a, ImVec2 b, const Widget& w, float r) {
    if (!w.back) return;
    const Config& c = g_cfg; const bool glass = OverGlass(dl, c.blurHud); const ImU32 col = WidCol(w); r = std::min(r * c.wdRound, std::min(b.x - a.x, b.y - a.y) * 0.5f);
    Shadow(dl, a, b, r, 9 * S, 0.4f * w.alpha); Panel(dl, a, b, c.wdTheme ? LerpCol(Col3(c.wmBgCol, w.alpha), WithAlpha(col, w.alpha), c.wdTint) : Col3(c.wmBgCol, w.alpha), r, glass);
    dl->AddRect(a, b, A(c.wdTheme ? WithAlpha(col, c.wdEdge) : RGBA(255, 255, 255, 0.07f)), r, 0, (c.wdTheme ? 1.3f : 1.f) * S);
}
void WText(ImDrawList* dl, ImFont* f, float fs, ImVec2 p, ImU32 col, const std::string& t, bool shade) {
    if (shade) dl->AddText(f, fs, ImVec2(p.x + 1, p.y + 1), A(RGBA(0, 0, 0, 0.85f)), t.c_str());
    dl->AddText(f, fs, p, A(col), t.c_str());
}
ImVec2 WSize(ImFont* f, float fs, const std::string& t) { return f->CalcTextSizeA(fs, FLT_MAX, 0, t.c_str()); }
std::string WCut(ImFont* f, float fs, const std::string& t, float w) {
    if (WSize(f, fs, t).x <= w) return t;
    const char* e = nullptr; f->CalcTextSizeA(fs, std::max(1.f, w - WSize(f, fs, "…").x), 0, t.c_str(), nullptr, &e);
    return std::string(t.c_str(), e ? e - t.c_str() : 0) + "…";
}
float Turned(float a) { while (a > IM_PI) a -= 2 * IM_PI; while (a < -IM_PI) a += 2 * IM_PI; return a; }

// ---------------------------------------------------------------- 0: compass
void WidCompass(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg; const Widget& w = c.wid[WG_Compass]; const float k = w.scale, big = w.look == 2 ? 1.35f : 1.f;
    const ImVec2 size(std::min(c.cmpW * S * k, disp.x * 0.94f), (w.look == 1 ? 34 : 40 * big) * S * k), a = WidPlace(WG_Compass, size, disp), b(a.x + size.x, a.y + size.y);
    const float mid = (a.x + b.x) * 0.5f, half = c.cmpView * IM_PI / 360.f, yaw = g_nv.yaw, base = a.y + size.y * 0.40f; const ImU32 col = WidCol(w);
    if (w.look != 1) WidBack(dl, a, b, w, 10 * S * k); else dl->AddLine(ImVec2(a.x, b.y - 3 * S), ImVec2(b.x, b.y - 3 * S), A(c.wdTheme ? WithAlpha(col, 0.7f * w.alpha) : RGBA(255, 255, 255, 0.35f * w.alpha)), 1.5f * S);
    auto at = [&](float ang, float& x, float& f) { float d = Turned(ang - yaw); if (std::fabs(d) > half) return false; x = mid + d / half * size.x * 0.5f; f = std::clamp((half - std::fabs(d)) / (half * 0.22f), 0.f, 1.f); return true; };
    dl->PushClipRect(a, b, true);
    static const char* const names[8] = {"С", "СВ", "В", "ЮВ", "Ю", "ЮЗ", "З", "СЗ"};
    float x, f;
    for (int i = 0; i < 24; ++i) {
        if (!at(i * IM_PI / 12, x, f)) continue;
        if (i % 3 == 0) {
            const bool main = i % 6 == 0; ImFont* fn = main ? F_Semi : F_Small; const float fs = fn->FontSize * k * big * (main ? 1.f : 0.9f); ImVec2 ts = WSize(fn, fs, names[i / 3]);
            WText(dl, fn, fs, ImVec2(x - ts.x * 0.5f, base - ts.y * 0.5f), WithAlpha(i == 0 ? col : main ? (c.wdTheme ? LerpCol(col, IM_COL32_WHITE, 0.62f) : C_TEXT) : WidDim(w), f), names[i / 3], !w.back || w.look == 1);
        } else dl->AddLine(ImVec2(x, base - 4 * S * k), ImVec2(x, base + 4 * S * k), A(c.wdTheme ? WithAlpha(col, 0.55f * f) : RGBA(255, 255, 255, 0.30f * f)), 1.3f * S);
    }
    const float y = b.y - 9 * S * k;
    auto ang = [&](P3 p) { return std::atan2(p.x - g_nv.me.x, p.z - g_nv.me.z); };
    if (c.cmpHide) for (auto& p : g_nv.hides) if (world::Dist(p, g_nv.me) < c.hideFar * 2 && at(ang(p), x, f)) dl->AddRectFilled(ImVec2(x - 2.5f * S * k, y - 2.5f * S * k), ImVec2(x + 2.5f * S * k, y + 2.5f * S * k), A(c.wdTheme ? WithAlpha(col, 0.75f * f) : Col3(c.hideCol, f)), 1 * S);
    if (c.cmpItems) for (auto& t : g_nv.things) if (t.dist < 40 && at(ang(t.p), x, f)) dl->AddRectFilled(ImVec2(x - 2 * S * k, y - 2 * S * k), ImVec2(x + 2 * S * k, y + 2 * S * k), A(WithAlpha(WidItem(w, t.cat), f * std::clamp(1.2f - t.dist / 40, 0.25f, 1.f))), 1 * S);
    if (c.cmpMarks) for (auto& m : g_nv.marks) if (at(ang(m.p), x, f)) { dl->AddTriangleFilled(ImVec2(x, y + 4 * S * k), ImVec2(x - 4 * S * k, y - 4 * S * k), ImVec2(x + 4 * S * k, y - 4 * S * k), A(WithAlpha(C_TEXT, f * 0.8f))); }
    if (c.cmpFoes) for (auto& e : g_nv.foes) if (at(ang(e.p), x, f)) { const float r = std::clamp(6.5f - e.dist * 0.12f, 3.f, 6.5f) * S * k; ImU32 fc = e.state == nav::FS_Chase ? WidState(w, e.state) : WidDist(w, e.dist); if (e.dist < 9) dl->AddCircleFilled(ImVec2(x, y), r * (1.6f + 0.3f * std::sin(g_time * 8)), A(WithAlpha(fc, 0.25f * f)), 20); dl->AddCircleFilled(ImVec2(x, y), r, A(WithAlpha(fc, f)), 18); }
    if (c.cmpGoal && g_nv.from) {
        guide::Target t; { std::lock_guard<std::mutex> lk(guide::g_guide.m); t = guide::g_guide.target; }
        const float ga = !g_nv.path.empty() ? ang(g_nv.path.back()) : yaw + std::atan2(t.rx, t.rz);
        if (t.has || !g_nv.path.empty()) { float d = std::clamp(Turned(ga - yaw), -half * 0.97f, half * 0.97f); x = mid + d / half * size.x * 0.5f; const float r = 6 * S * k; ImVec2 q[4] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}}; dl->AddConvexPolyFilled(q, 4, A(col)); dl->AddPolyline(q, 4, A(RGBA(0, 0, 0, 0.6f)), ImDrawFlags_Closed, 1.2f * S); }
    }
    dl->PopClipRect();
    dl->AddTriangleFilled(ImVec2(mid, a.y + 5 * S * k), ImVec2(mid - 4.5f * S * k, a.y - 1 * S), ImVec2(mid + 4.5f * S * k, a.y - 1 * S), A(col));
}

// ---------------------------------------------------------------- 1: the plan of the floor
struct Strip { float x0, x1, z, y; };        // neighbouring squares of one row are drawn as one piece
std::vector<Strip> g_strips;
void MakeStrips() {
    static int rev = -2; if (rev == g_nv.floorRev) return;
    rev = g_nv.floorRev;
    struct Q { int z, x; float y; }; std::vector<Q> v; v.reserve(g_nv.floor.size());
    for (auto& p : g_nv.floor) v.push_back({nav::Square(p.z), nav::Square(p.x), p.y});
    // rows of one storey one after another: a storey is far more than 1.2 m high, stairs just give shorter pieces
    std::sort(v.begin(), v.end(), [](const Q& a, const Q& b) { int la = (int)std::floor(a.y / 1.2f + 0.5f), lb = (int)std::floor(b.y / 1.2f + 0.5f); return la != lb ? la < lb : a.z != b.z ? a.z < b.z : a.x < b.x; });
    g_strips.clear(); const float st = nav::kStep;
    for (size_t i = 0; i < v.size();) {
        size_t j = i + 1; while (j < v.size() && v[j].z == v[i].z && v[j].x == v[j - 1].x + 1 && std::fabs(v[j].y - v[j - 1].y) < 0.3f && std::fabs(v[j].y - v[i].y) < 0.6f) ++j;
        g_strips.push_back({v[i].x * st, (v[j - 1].x + 1) * st, v[i].z * st, v[i].y}); i = j;
    }
}
void WidMap(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg; const Widget& w = c.wid[WG_Map]; const float k = w.scale, R = c.mapSize * S * k * 0.5f, range = c.mapRange, px = R / range;
    const ImVec2 a = WidPlace(WG_Map, ImVec2(R * 2, R * 2), disp), o(a.x + R, a.y + R), b(a.x + R * 2, a.y + R * 2); const bool round = w.look != 1; const ImU32 col = WidCol(w);
    if (w.look == 0) { if (w.back) { if (OverGlass(dl, c.blurHud)) BlurRect(dl, a, b, R, g_alpha); const float ba = w.alpha * (g_overGlass ? c.blurTint : 1.f); dl->AddCircleFilled(o, R, A(c.wdTheme ? LerpCol(Col3(c.wmBgCol, ba), WithAlpha(col, ba), c.wdTint) : Col3(c.wmBgCol, ba)), 64); } }
    else if (w.look == 1) WidBack(dl, a, b, w, 10 * S * k);
    const float cs = c.mapTurn ? std::cos(g_nv.yaw) : 1.f, sn = c.mapTurn ? std::sin(g_nv.yaw) : 0.f; const P3 me = g_nv.me;
    auto at = [&](float x, float z) { x -= me.x; z -= me.z; return ImVec2(o.x + (x * cs - z * sn) * px, o.y - (x * sn + z * cs) * px); };
    dl->PushClipRect(ImVec2(a.x + 1, a.y + 1), ImVec2(b.x - 1, b.y - 1), true);
    MakeStrips();
    const ImDrawListFlags fl = dl->Flags; dl->Flags &= ~ImDrawListFlags_AntiAliasedFill;                     // no thin gaps between the pieces, and half the vertices
    const float rr = round ? range * 0.985f : range * 1.42f; const ImU32 ground = c.wdTheme ? LerpCol(col, RGBA(20, 24, 32), 0.15f) : LerpCol(RGBA(150, 160, 178), col, 0.35f), way = c.wdTheme ? LerpCol(col, IM_COL32_WHITE, 0.55f) : NavCol();
    for (auto& s : g_strips) {
        const float dy = s.y - me.y, dz = s.z + nav::kStep * 0.5f - me.z; if (std::fabs(dy) > 2.4f || std::fabs(dz) > rr) continue;
        const float reach = std::sqrt(rr * rr - dz * dz), x0 = std::max(s.x0, me.x - reach), x1 = std::min(s.x1, me.x + reach); if (x0 >= x1) continue;
        dl->AddQuadFilled(at(x0, s.z), at(x1, s.z), at(x1, s.z + nav::kStep), at(x0, s.z + nav::kStep), A(WithAlpha(ground, 0.42f * std::clamp(1.5f - std::fabs(dy) * 0.6f, 0.15f, 1.f))));
    }
    dl->Flags = fl;
    auto in = [&](P3 p, ImVec2& q, bool rim) { ImVec2 d(p.x - me.x, p.z - me.z); float len = std::hypot(d.x, d.y), most = range * 0.93f; if (round ? len > most : std::max(std::fabs(d.x * cs - d.y * sn), std::fabs(d.x * sn + d.y * cs)) > most) { if (!rim) return false; float m = most / std::max(len, 0.01f); d.x *= m; d.y *= m; } q = at(me.x + d.x, me.z + d.y); return true; };
    ImVec2 q, r;
    if (g_nv.path.size() > 1) { const auto v = nav::Resample(g_nv.path, 0.6f, range * 1.5f); for (size_t i = 1; i < v.size(); ++i) if (in(v[i - 1], q, false) && in(v[i], r, false)) dl->AddLine(q, r, A(WithAlpha(way, std::fabs(v[i].y - me.y) < 2.4f ? 1.f : 0.35f)), 2.4f * S * k); }
    if (c.mapItems) for (auto& t : g_nv.things) if (std::fabs(t.p.y - me.y) < 3 && in(t.p, q, false)) dl->AddRectFilled(ImVec2(q.x - 2.2f * S * k, q.y - 2.2f * S * k), ImVec2(q.x + 2.2f * S * k, q.y + 2.2f * S * k), A(WidItem(w, t.cat)), 1 * S);
    if (g_nv.ghostOn && in(g_nv.ghost.p, q, false)) dl->AddCircle(q, 4 * S * k, A(c.wdTheme ? way : GhostCol()), 16, 1.8f * S);
    if (!g_nv.path.empty() && in(g_nv.path.back(), q, true)) { const float d = 5 * S * k; ImVec2 v[4] = {{q.x, q.y - d}, {q.x + d, q.y}, {q.x, q.y + d}, {q.x - d, q.y}}; dl->AddConvexPolyFilled(v, 4, A(way)); }
    if (c.mapFoes) for (auto& e : g_nv.foes) {
        if (!in(e.p, q, MainFoe(e.type))) continue;
        const bool level = std::fabs(e.p.y - me.y) < 2.4f; ImU32 fc = WithAlpha(c.wdTheme ? LerpCol(WidState(w, e.state), IM_COL32_WHITE, e.state == nav::FS_Chase ? 0.f : 0.25f) : FoeCol(e), level ? 1.f : 0.45f); const float t = e.yaw - (c.mapTurn ? g_nv.yaw : 0.f), rad = (MainFoe(e.type) ? 5.f : 3.f) * S * k; const ImVec2 d(std::sin(t), -std::cos(t));
        if (level && MainFoe(e.type)) dl->AddTriangleFilled(ImVec2(q.x + d.x * rad * 2, q.y + d.y * rad * 2), ImVec2(q.x - d.y * rad * 0.8f, q.y + d.x * rad * 0.8f), ImVec2(q.x + d.y * rad * 0.8f, q.y - d.x * rad * 0.8f), A(fc));
        dl->AddCircleFilled(q, rad, A(fc), 16);
        if (!level && MainFoe(e.type)) { const char* up = e.p.y > me.y ? "↑" : "↓"; WText(dl, F_Small, F_Small->FontSize * k, ImVec2(q.x + rad + 1 * S, q.y - F_Small->FontSize * k * 0.5f), C_TEXT, up, true); }
    }
    dl->PopClipRect();
    if (w.look == 0) dl->AddCircle(o, R, A(WithAlpha(col, 0.6f)), 64, 1.6f * S);
    const float t = c.mapTurn ? 0.f : g_nv.yaw, l = 7 * S * k; const ImVec2 d(std::sin(t), -std::cos(t));
    const ImVec2 tip(o.x + d.x * l, o.y + d.y * l), p1(o.x - d.x * l * 0.7f - d.y * l * 0.65f, o.y - d.y * l * 0.7f + d.x * l * 0.65f), p2(o.x - d.x * l * 0.7f + d.y * l * 0.65f, o.y - d.y * l * 0.7f - d.x * l * 0.65f);
    dl->AddTriangleFilled(tip, p1, p2, A(IM_COL32_WHITE)); dl->AddTriangle(tip, p1, p2, A(RGBA(0, 0, 0, 0.6f)), 1.2f * S);
    if (g_strips.empty()) { const char* m = g_nv.building ? "Изучаю дом…" : "Нет плана"; ImVec2 ts = WSize(F_Small, F_Small->FontSize * k, m); WText(dl, F_Small, F_Small->FontSize * k, ImVec2(o.x - ts.x * 0.5f, o.y + R * 0.45f), WidDim(w), m, true); }
}

// ---------------------------------------------------------------- 2: the enemies
void WidFoes(ImDrawList* dl, ImVec2 disp, bool sample) {
    const Config& c = g_cfg; const Widget& w = c.wid[WG_Foes]; const float k = w.scale;
    std::vector<nav::FoeView> v; for (auto& f : g_nv.foes) if (MainFoe(f.type) || !c.foeMain) v.push_back(f);
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.dist < b.dist; });
    if (v.empty() && sample) { nav::FoeView f; f.label = "Гренни"; f.dist = 7.4f; f.state = nav::FS_Search; f.p = g_nv.me; v.push_back(f); }
    if ((int)v.size() > c.foesMost) v.resize(c.foesMost);
    if (v.empty()) return;
    const float rowH = (w.look == 0 ? 50 : w.look == 1 ? 26 : 30) * S * k, gap = (w.look == 0 ? 7 : 0) * S * k, pad = w.look == 0 ? 0 : 8 * S * k, W = (w.look == 0 ? 216 : 236) * S * k;
    const ImVec2 size(W, v.size() * (rowH + gap) - gap + pad * 2), a = WidPlace(WG_Foes, size, disp), b(a.x + W, a.y + size.y); const float fs = F_Semi->FontSize * k, ss = F_Small->FontSize * k;
    if (w.look) WidBack(dl, a, b, w, 10 * S * k);
    for (size_t i = 0; i < v.size(); ++i) {
        const auto& f = v[i]; const float y = a.y + pad + i * (rowH + gap), part = std::clamp(1 - f.dist / 25.f, 0.03f, 1.f); const ImU32 sc = WidState(w, f.state), dc = WidDist(w, f.dist); const bool hunt = f.state == nav::FS_Chase;
        std::string dist = DistText(f.dist, f.p.y - g_nv.me.y), st = f.state ? nav::kFoeStates[f.state] : "";
        if (w.look == 0) {
            const ImVec2 p(a.x, y), q(b.x, y + rowH); WidBack(dl, p, q, w, 10 * S * k);
            if (hunt) dl->AddRect(p, q, A(WithAlpha(sc, 0.55f + 0.45f * std::sin(g_time * 9))), 10 * S * k, 0, 1.8f * S);
            dl->AddRectFilled(ImVec2(p.x, p.y + 11 * S * k), ImVec2(p.x + 3 * S * k, q.y - 11 * S * k), A(sc), 2 * S);
            const float dw = WSize(F_Small, ss, dist).x;
            WText(dl, F_Semi, fs, ImVec2(p.x + 13 * S * k, p.y + 7 * S * k), C_TEXT, WCut(F_Semi, fs, f.label, W - dw - 34 * S * k), !w.back); WText(dl, F_Small, ss, ImVec2(p.x + 13 * S * k, p.y + 25 * S * k), sc, st, !w.back); WText(dl, F_Small, ss, ImVec2(q.x - 11 * S * k - dw, p.y + 9 * S * k), dc, dist, !w.back);
            const ImVec2 u(p.x + 13 * S * k, q.y - 6 * S * k), z(q.x - 11 * S * k, q.y - 4 * S * k); dl->AddRectFilled(u, z, A(WithAlpha(c.wdTheme ? dc : IM_COL32_WHITE, c.wdTheme ? 0.18f : 0.10f)), 2 * S); dl->AddRectFilled(u, ImVec2(u.x + (z.x - u.x) * part, z.y), A(dc), 2 * S);
        } else {
            const float dw = WSize(F_Small, ss, dist).x, ty = y + (rowH - (w.look == 2 ? 5 * S * k : 0) - ss) * 0.5f;
            dl->AddCircleFilled(ImVec2(a.x + pad + 5 * S * k, ty + ss * 0.5f), 3.5f * S * k, A(sc), 14);
            WText(dl, F_Small, ss, ImVec2(a.x + pad + 14 * S * k, ty), C_TEXT, WCut(F_Small, ss, st.empty() ? f.label : f.label + " · " + st, W - pad * 2 - dw - 24 * S * k), !w.back); WText(dl, F_Small, ss, ImVec2(b.x - pad - dw, ty), dc, dist, !w.back);
            if (w.look == 2) { const ImVec2 u(a.x + pad, y + rowH - 6 * S * k), z(b.x - pad, y + rowH - 3 * S * k); dl->AddRectFilled(u, z, A(WithAlpha(c.wdTheme ? dc : IM_COL32_WHITE, c.wdTheme ? 0.18f : 0.10f)), 2 * S); dl->AddRectFilled(u, ImVec2(u.x + (z.x - u.x) * part, z.y), A(dc), 2 * S); }
        }
    }
}

// ---------------------------------------------------------------- 3: the escape
void WidEscape(ImDrawList* dl, ImVec2 disp, bool sample) {
    const Config& c = g_cfg; const Widget& w = c.wid[WG_Escape]; const nav::Facts& f = g_nv.facts; if (!f.live && !sample) return;
    const float k = w.scale, pad = 11 * S * k, fs = F_Semi->FontSize * k, ss = F_Small->FontSize * k; const ImU32 col = WidCol(w);
    const int ex = !f.live ? 0 : c.escExit ? c.escExit - 1 : std::max(0, g_nv.advice.exit >= 0 ? g_nv.advice.exit : nav::BestExit(f));
    int d = 2, all = 5; if (f.live) nav::Count(f, ex, d, all);
    static float part = 0; part = Approach(part, all ? (float)d / all : 0.f, 6.f);
    std::string num = std::to_string(d) + "/" + std::to_string(all), tip = f.live ? nav::AdviceText(g_nv.advice) : "Возьмите: Молоток";
    if (w.look == 2) {
        const float D = 74 * S * k; const ImVec2 size(D + 170 * S * k, D), a = WidPlace(WG_Escape, size, disp), o(a.x + D * 0.5f, a.y + D * 0.5f); const float r = D * 0.5f - 7 * S * k;
        WidBack(dl, a, ImVec2(a.x + size.x, a.y + size.y), w, 14 * S * k);
        dl->AddCircle(o, r, A(WithAlpha(c.wdTheme ? col : IM_COL32_WHITE, c.wdTheme ? 0.20f : 0.12f)), 48, 5 * S * k); if (part > 0.01f) { dl->PathArcTo(o, r, -IM_PI * 0.5f, -IM_PI * 0.5f + 2 * IM_PI * part, 48); dl->PathStroke(A(col), 0, 5 * S * k); }
        ImVec2 ts = WSize(F_Semi, fs, num); WText(dl, F_Semi, fs, ImVec2(o.x - ts.x * 0.5f, o.y - ts.y * 0.5f), C_TEXT, num, !w.back);
        const float tw = 156 * S * k; WText(dl, F_Semi, fs, ImVec2(a.x + D + 2 * S, o.y - fs - 2 * S * k), C_TEXT, WCut(F_Semi, fs, nav::kExitNames[ex], tw), !w.back); WText(dl, F_Small, ss, ImVec2(a.x + D + 2 * S, o.y + 3 * S * k), WidDim(w), WCut(F_Small, ss, tip, tw), !w.back);
        return;
    }
    std::vector<int> left; if (w.look == 0) for (int i = 0; i < nav::kStepCount && (int)left.size() < c.escRows; ++i) if (nav::kSteps[i].exit == ex && !nav::kSteps[i].extra && (f.live ? nav::Needed(f, i) && !(f.known[i] && f.done[i]) : true)) left.push_back(i);
    const float W = 250 * S * k, rowH = 20 * S * k; const ImVec2 size(W, pad * 2 + fs + 13 * S * k + ss + (left.empty() ? 0 : left.size() * rowH + 7 * S * k)), a = WidPlace(WG_Escape, size, disp), b(a.x + W, a.y + size.y);
    WidBack(dl, a, b, w, 10 * S * k);
    const float nw = WSize(F_Semi, fs, num).x; float y = a.y + pad;
    WText(dl, F_Semi, fs, ImVec2(a.x + pad, y), C_TEXT, WCut(F_Semi, fs, nav::kExitNames[ex], W - pad * 2 - nw - 8 * S), !w.back); WText(dl, F_Semi, fs, ImVec2(b.x - pad - nw, y), col, num, !w.back); y += fs + 5 * S * k;
    dl->AddRectFilled(ImVec2(a.x + pad, y), ImVec2(b.x - pad, y + 4 * S * k), A(WithAlpha(c.wdTheme ? col : IM_COL32_WHITE, c.wdTheme ? 0.20f : 0.12f)), 2 * S * k); if (part > 0.01f) dl->AddRectFilled(ImVec2(a.x + pad, y), ImVec2(a.x + pad + (W - pad * 2) * part, y + 4 * S * k), A(col), 2 * S * k); y += 9 * S * k;
    WText(dl, F_Small, ss, ImVec2(a.x + pad, y), col, WCut(F_Small, ss, tip, W - pad * 2), !w.back); y += ss + 6 * S * k;
    for (int i : left) { const bool can = !f.live || nav::Ready(f, i); dl->AddCircle(ImVec2(a.x + pad + 5 * S * k, y + rowH * 0.5f), 4 * S * k, A(WithAlpha(c.wdTheme ? col : IM_COL32_WHITE, can ? (c.wdTheme ? 0.95f : 0.5f) : 0.25f)), 14, 1.3f * S); WText(dl, F_Small, ss, ImVec2(a.x + pad + 16 * S * k, y + (rowH - ss) * 0.5f), can ? WidDim(w) : C_FAINT, WCut(F_Small, ss, nav::kSteps[i].name, W - pad * 2 - 16 * S * k), !w.back); y += rowH; }
}

// ---------------------------------------------------------------- 4 and 5: a line with a picture
void WidLine(ImDrawList* dl, int id, ImVec2 disp, const std::string& big, const std::string& small, const std::function<void(ImVec2, float, ImU32)>& icon) {
    const Widget& w = g_cfg.wid[id]; const float k = w.scale * (w.look == 1 ? 1.45f : 1.f), fs = F_Semi->FontSize * k, ss = F_Small->FontSize * k, pad = 10 * S * k, most = disp.x * 0.42f; const ImU32 col = WidCol(w);
    const float ic = w.look == 2 ? 20 * S * k : 34 * S * k; std::string t = w.look == 2 && !small.empty() ? big + " · " + small : big; t = WCut(F_Semi, fs, t, most); std::string s = w.look == 2 ? "" : WCut(F_Small, ss, small, most);
    const float tw = std::max(WSize(F_Semi, fs, t).x, s.empty() ? 0.f : WSize(F_Small, ss, s).x); static float was[WG_Count] = {}; was[id] = was[id] <= 0 ? tw : Approach(was[id], tw, 14.f);
    const ImVec2 size(pad * 2 + ic + 8 * S * k + was[id], pad * 1.4f + (s.empty() ? std::max(fs, ic * 0.8f) : fs + ss + 4 * S * k)), a = WidPlace(id, size, disp), b(a.x + size.x, a.y + size.y);
    WidBack(dl, a, b, w, 10 * S * k);
    icon(ImVec2(a.x + pad + ic * 0.5f, (a.y + b.y) * 0.5f), ic * 0.5f, col);
    const float x = a.x + pad + ic + 8 * S * k, y = (a.y + b.y) * 0.5f - (s.empty() ? fs * 0.5f : (fs + ss + 3 * S * k) * 0.5f);
    dl->PushClipRect(a, b, true); WText(dl, F_Semi, fs, ImVec2(x, y), C_TEXT, t, !w.back); if (!s.empty()) WText(dl, F_Small, ss, ImVec2(x, y + fs + 3 * S * k), WidDim(w), s, !w.back); dl->PopClipRect();
}
void TurnIcon(ImDrawList* dl, int kind, ImVec2 o, float r, ImU32 col) {
    const float th = std::max(2.f, r * 0.24f), h = r * 0.72f; auto head = [&](ImVec2 p, float ang) { ImVec2 d(std::cos(ang), std::sin(ang)); const float s = r * 0.45f; dl->AddTriangleFilled(ImVec2(p.x + d.x * s, p.y + d.y * s), ImVec2(p.x - d.y * s * 0.85f, p.y + d.x * s * 0.85f), ImVec2(p.x + d.y * s * 0.85f, p.y - d.x * s * 0.85f), A(col)); };
    auto line = [&](std::initializer_list<ImVec2> v) { for (auto& p : v) dl->PathLineTo(ImVec2(o.x + p.x * h, o.y + p.y * h)); dl->PathStroke(A(col), 0, th); };
    switch (kind) {
    case nav::TN_Left: case nav::TN_Right: { const float s = kind == nav::TN_Left ? -1.f : 1.f; line({{-s * 0.6f, 1}, {-s * 0.6f, -0.35f}, {s * 0.45f, -0.35f}}); head(ImVec2(o.x + s * h * 0.5f, o.y - h * 0.35f), s > 0 ? 0.f : IM_PI); break; }
    case nav::TN_Back: dl->PathLineTo(ImVec2(o.x + h * 0.6f, o.y + h)); dl->PathArcTo(ImVec2(o.x, o.y - h * 0.2f), h * 0.6f, 0, -IM_PI, 14); dl->PathStroke(A(col), 0, th); head(ImVec2(o.x - h * 0.6f, o.y + h * 0.15f), IM_PI * 0.5f); break;
    case nav::TN_Up: case nav::TN_Down: { const float s = kind == nav::TN_Up ? 1.f : -1.f; line({{-1, 0.8f * s}, {-0.35f, 0.8f * s}, {-0.35f, 0.2f * s}, {0.3f, 0.2f * s}, {0.3f, -0.4f * s}, {1, -0.4f * s}}); head(ImVec2(o.x - h * 0.45f, o.y - h * 0.5f * (s > 0 ? 1.f : -1.f)), s > 0 ? -IM_PI * 0.5f : IM_PI * 0.5f); break; }
    case nav::TN_Here: dl->AddCircle(o, h * 0.8f, A(col), 28, th * 0.8f); dl->AddCircleFilled(o, h * 0.35f, A(col), 20); break;
    default: line({{0, 1}, {0, -0.4f}}); head(ImVec2(o.x, o.y - h * 0.5f), -IM_PI * 0.5f);
    }
}
void WidTurn(ImDrawList* dl, ImVec2 disp, bool sample) {
    int kind = g_nv.turn.kind; float in = g_nv.turn.in; std::string goal = g_nv.goal; float all = g_nv.metres;
    const bool on = g_nv.state == nav::PS_Found && kind != nav::TN_None; if (!on) { if (!sample) return; kind = nav::TN_Left; in = 4; goal = "Молоток"; all = 23; }
    static const char* const names[] = {"", "Прямо", "Налево", "Направо", "Развернитесь", "Вверх по лестнице", "Вниз по лестнице", "Вы на месте"};
    std::string t = names[kind]; if (kind != nav::TN_Here && kind != nav::TN_Back) { char b[32]; if (kind == nav::TN_Ahead) { snprintf(b, sizeof b, " %.0f м", in); t += b; } else if (in >= 1.5f) { snprintf(b, sizeof b, " через %.0f м", in); t += b; } }
    WidLine(dl, WG_Turn, disp, t, goal + " · " + Metres(all), [&](ImVec2 o, float r, ImU32 col) { TurnIcon(dl, kind, o, r, col); });
}
void WidUse(ImDrawList* dl, ImVec2 disp, bool sample) {
    int held = g_nv.held; if (held < 0) { if (!sample) return; held = guide::ItemOfKey("Hammer"); if (held < 0) return; }
    std::string s;
    if (g_nv.uses.empty()) s = g_nv.held < 0 ? "Пригодится: сбить доску с двери" : "Для побегов сейчас не нужен";
    else { P3 at; const int i = g_nv.uses[0]; s = std::string(nav::kSteps[i].name); if (nav::PlaceOf(g_nv.facts, i, g_nv.me, at)) s += " · " + DistText(world::Dist(at, g_nv.me), at.y - g_nv.me.y); if (g_nv.uses.size() > 1) s += " · и ещё " + std::to_string(g_nv.uses.size() - 1); }
    WidLine(dl, WG_Use, disp, kGameItems[held].name, s, [&](ImVec2 o, float r, ImU32 col) { DrawIcon(dl, IC_BOX, o, r * 0.7f, A(col)); });
}

// ---------------------------------------------------------------- 6: ahead of the ghost or behind it
void WidGhost(ImDrawList* dl, ImVec2 disp, bool sample) {
    const Widget& w = g_cfg.wid[WG_Ghost]; const bool on = g_nv.ghostOn && g_nv.aheadOk; if (!on && !sample) return;
    static float v = 0; v = Approach(v, on ? g_nv.ahead : 3.6f, 6.f);
    const float k = w.scale, fs = (w.look == 0 ? F_Title : F_Semi)->FontSize * k, ss = F_Small->FontSize * k, pad = 9 * S * k; ImFont* f = w.look == 0 ? F_Title : F_Semi; const ImU32 col = GapCol(w, v >= 0);
    char b[32]; snprintf(b, sizeof b, "%s%.1f м", v >= 0 ? "+" : "–", std::fabs(v)); std::string t = b; const char* what = v >= 0 ? "впереди призрака" : "позади призрака";
    if (w.look == 2) t += std::string(" · ") + what;
    const ImVec2 ts = WSize(f, fs, t), ws = WSize(F_Small, ss, "впереди призрака"); const float W = std::max(w.look == 1 ? 190 * S * k : ts.x, w.look == 0 ? ws.x : 0.f) + pad * 2.4f, H = ts.y + pad * 1.5f + (w.look == 0 ? ss + 2 * S * k : w.look == 1 ? 9 * S * k : 0);
    const ImVec2 a = WidPlace(WG_Ghost, ImVec2(W, H), disp), e(a.x + W, a.y + H); WidBack(dl, a, e, w, 10 * S * k); const float mid = (a.x + e.x) * 0.5f;
    WText(dl, f, fs, ImVec2(mid - ts.x * 0.5f, a.y + pad * 0.7f), col, t, !w.back);
    if (w.look == 0) { ImVec2 q = WSize(F_Small, ss, what); WText(dl, F_Small, ss, ImVec2(mid - q.x * 0.5f, a.y + pad * 0.7f + ts.y + 1 * S), WidDim(w), what, !w.back); }
    if (w.look == 1) { const float y = e.y - pad - 2 * S, half = W * 0.5f - pad * 1.2f, x = mid + std::clamp(v / 15.f, -1.f, 1.f) * half; dl->AddRectFilled(ImVec2(mid - half, y), ImVec2(mid + half, y + 4 * S * k), A(WithAlpha(g_cfg.wdTheme ? WidCol(w) : IM_COL32_WHITE, g_cfg.wdTheme ? 0.20f : 0.12f)), 2 * S); dl->AddRectFilled(ImVec2(std::min(mid, x), y), ImVec2(std::max(mid, x), y + 4 * S * k), A(col), 2 * S); dl->AddLine(ImVec2(mid, y - 2 * S), ImVec2(mid, y + 6 * S * k), A(C_TEXT), 1.5f * S); }
}

// ================================================================== the warning at the edges
void DrawDanger(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg; static float power = 0, side[4] = {}, hot = 0, beat = 0;
    const nav::FoeView* e = nullptr;                       // the one that hunts is worse than the one that is merely closer
    auto worse = [&](const nav::FoeView& f) { const bool a = f.state == nav::FS_Chase && f.dist < c.dangDist, b = e->state == nav::FS_Chase && e->dist < c.dangDist; return a != b ? a : f.dist < e->dist; };
    for (auto& f : g_nv.foes) if (MainFoe(f.type) && f.state != nav::FS_Down && (!e || worse(f))) e = &f;
    const bool look = g_open && c.tab == kTabHudId && g_hudSub == 1 && !g_hudEdit, on = c.dangOn && !c.cleanScreen && !g_disclaimerOpen && (look || (g_nv.live && g_nv.run && !g_open && e && e->dist < c.dangDist));
    float want = 0, dir = 0, chase = 0; if (on) { want = look ? 0.7f : std::pow(1 - e->dist / c.dangDist, 0.8f); dir = look ? g_time * 0.8f : Turned(std::atan2(e->p.x - g_nv.me.x, e->p.z - g_nv.me.z) - g_nv.yaw); chase = look || e->state == nav::FS_Chase ? 1.f : 0.f; }
    power = Approach(power, want, 5.f); hot = Approach(hot, on ? chase : hot, 6.f);
    const float to[4] = {std::max(0.f, std::cos(dir)), std::max(0.f, std::sin(dir)), std::max(0.f, -std::cos(dir)), std::max(0.f, -std::sin(dir))}; for (int i = 0; i < 4; ++i) if (on) side[i] = Approach(side[i], c.dangStyle == 2 ? to[i] : 1.f, 8.f);        // up, right, down, left
    if (power <= 0.01f) return;
    beat += g_dt * (2.5f + 7 * power); const float pulse = c.dangPulse ? 0.78f + 0.22f * std::sin(beat) : 1.f, sa = g_alpha; g_alpha = 1.f;
    const ImU32 col = c.dangState ? LerpCol(RGBA(255, 176, 64), Col3(c.dangCol), hot) : Col3(c.dangCol); const float p = std::clamp(power * c.dangPower * pulse, 0.f, 1.f);
    if (c.dangStyle == 1) { const float th = (3 + 9 * power) * S, r = 14 * S; for (int i = 0; i < 4; ++i) dl->AddRect(ImVec2(th * i * 0.8f, th * i * 0.8f), ImVec2(disp.x - th * i * 0.8f, disp.y - th * i * 0.8f), A(WithAlpha(col, p * (1 - i * 0.24f))), r, 0, th); g_alpha = sa; return; }
    const float d = std::min(disp.x, disp.y) * (0.12f + 0.20f * power); const ImU32 none = WithAlpha(col, 0.f);
    auto k = [&](int i) { return A(WithAlpha(col, p * side[i])); };
    if (side[0] > 0.02f) dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(disp.x, d), k(0), k(0), none, none);
    if (side[1] > 0.02f) dl->AddRectFilledMultiColor(ImVec2(disp.x - d, 0), disp, none, k(1), k(1), none);
    if (side[2] > 0.02f) dl->AddRectFilledMultiColor(ImVec2(0, disp.y - d), disp, none, none, k(2), k(2));
    if (side[3] > 0.02f) dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(d, disp.y), k(3), none, none, k(3));
    g_alpha = sa;
}

// ================================================================== all of them, the editor
void DrawWidgets(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg; static float vis[WG_Count] = {}; const bool look = g_hudEdit || (g_open && c.tab == kTabHudId && c.menuStyle != 3);
    for (int i = 0; i < WG_Count; ++i) {
        const bool on = c.wid[i].on && !c.cleanScreen && !g_disclaimerOpen && (look || (g_nv.live && g_nv.run && !g_open && !g_hudHidden));
        vis[i] = Approach(vis[i], on ? 1.f : 0.f, 12.f); if (vis[i] <= 0.01f) continue;
        const float sa = g_alpha; g_alpha = EaseOut(vis[i]);
        switch (i) {
        case WG_Compass: WidCompass(dl, disp); break;
        case WG_Map: WidMap(dl, disp); break;
        case WG_Foes: WidFoes(dl, disp, look); break;
        case WG_Escape: WidEscape(dl, disp, look); break;
        case WG_Turn: WidTurn(dl, disp, look); break;
        case WG_Use: WidUse(dl, disp, look); break;
        case WG_Ghost: WidGhost(dl, disp, look); break;
        case WG_Timer: WidTimer(dl, disp, look); break;
        }
        g_alpha = sa;
    }
}
const char* BoxName(int i) { return i < WG_Count ? kWidgets[i].name : kPlaces[i - WG_Count]; }
float* BoxX(int i) { return i < WG_Count ? &g_cfg.wid[i].x : &g_cfg.place[i - WG_Count][0]; }
float* BoxY(int i) { return i < WG_Count ? &g_cfg.wid[i].y : &g_cfg.place[i - WG_Count][1]; }
void BoxWheel(int i, float d) {
    Config& c = g_cfg; auto add = [&](float& v, float by, float mn, float mx) { v = std::clamp(v + d * by, mn, mx); };
    if (i < WG_Count) add(c.wid[i].scale, 0.05f, 0.6f, 2.f);
    else switch (i - WG_Count) { case PL_Hud: add(c.hudScale, 0.05f, 0.7f, 1.6f); break; case PL_Radar: add(c.radarSize, 8, 120.f, 320.f); break; case PL_Route: add(c.routeScale, 0.05f, 0.7f, 1.8f); break; case PL_Keys: add(c.keysScale, 0.05f, 0.6f, 2.f); break; case PL_Speed: add(c.speedScale, 0.05f, 0.6f, 2.5f); break; }
    ConfigMarkDirty();
}
void HudReset() { for (int i = 0; i < kBoxes; ++i) *BoxX(i) = *BoxY(i) = -1.f; ConfigMarkDirty(); }

int g_drag = -1;
void DrawHudEditor(ImDrawList* dl, ImVec2 disp) {
    static float vis = 0; vis = Approach(vis, g_hudEdit ? 1.f : 0.f, 14.f);
    if (!g_hudEdit) { g_drag = -1; if (vis <= 0.01f) return; }
    const float sa = g_alpha; g_alpha = vis; ImGuiIO& io = ImGui::GetIO(); static ImVec2 grab; static bool moved = false;
    // ---- the plate with the buttons
    bool over = false; const ImVec2 size(std::min(560 * S, disp.x - 20 * S), 128 * S), p((disp.x - size.x) * 0.5f, (disp.y - size.y) * 0.32f);
    ImGui::SetNextWindowPos(p); ImGui::SetNextWindowSize(size); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16 * S, 12 * S)); ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
    if (ImGui::Begin("##zenhudedit", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse | (g_hudEdit ? 0 : ImGuiWindowFlags_NoInputs))) {
        ImDrawList* wd = ImGui::GetWindowDrawList(); const ImVec2 q(p.x + size.x, p.y + size.y); const float w = size.x - 32 * S;
        wd->AddRectFilled(p, q, A(RGBA(18, 20, 26, 0.96f)), 14 * S); wd->AddRect(p, q, A(Accent(0.5f)), 14 * S);
        TextFit(wd, F_Semi, ImVec2(p.x + 16 * S, p.y + 13 * S), C_TEXT, "Перетащите блоки мышью", w); TextFit(wd, F_Small, ImVec2(p.x + 16 * S, p.y + 38 * S), C_DIM, "Колесо — размер, правая кнопка — вернуть на обычное место", w);
        ImGui::SetCursorScreenPos(ImVec2(p.x + 16 * S, p.y + 72 * S)); const float bw = (w - 16 * S) / 3;
        if (Button("hedone", "Готово", ImVec2(bw, 38 * S), true, F_Body)) g_hudEdit = false; ImGui::SameLine(0, 8 * S);
        if (Button("hesnap", g_cfg.hudSnap ? "Прилипание: да" : "Прилипание: нет", ImVec2(bw, 38 * S), false, F_Body)) { g_cfg.hudSnap = !g_cfg.hudSnap; ConfigMarkDirty(); } ImGui::SameLine(0, 8 * S);
        if (Button("hereset", "Всё на место", ImVec2(bw, 38 * S), false, F_Body)) HudReset();
        over = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
    }
    ImGui::End(); ImGui::PopStyleVar(2);
    // ---- the blocks
    const ImVec2 m = io.MousePos; int hit = -1; float least = 1e18f;
    if (g_hudEdit && !over) for (int i = 0; i < kBoxes; ++i) { const Box& b = g_box[i]; if (!b.on || m.x < b.a.x || m.y < b.a.y || m.x > b.b.x || m.y > b.b.y) continue; const float s = (b.b.x - b.a.x) * (b.b.y - b.a.y); if (s < least) { least = s; hit = i; } }
    if (g_hudEdit && hit >= 0 && g_drag < 0) {
        if (ImGui::IsMouseClicked(0)) { g_drag = hit; grab = ImVec2(m.x - g_box[hit].a.x, m.y - g_box[hit].a.y); moved = false; }
        else if (ImGui::IsMouseClicked(1)) { *BoxX(hit) = *BoxY(hit) = -1.f; ConfigMarkDirty(); }
        if (io.MouseWheel != 0) BoxWheel(hit, io.MouseWheel);
    }
    if (g_drag >= 0 && (!ImGui::IsMouseDown(0) || !g_box[g_drag].on)) g_drag = -1;
    if (g_drag >= 0) {
        const Box& b = g_box[g_drag]; const ImVec2 s(b.b.x - b.a.x, b.b.y - b.a.y); ImVec2 a(m.x - grab.x, m.y - grab.y);
        if (moved || std::fabs(a.x - b.a.x) + std::fabs(a.y - b.a.y) > 3 * S) {
            moved = true;
            if (g_cfg.hudSnap) {                             // the edges, the middle and the sides of the other blocks
                const float r = 9 * S, e = 12 * S; float bx = r, by = r, lx = -1, ly = -1; const float ax = a.x, ay = a.y;
                auto tx = [&](float at, float line) { if (std::fabs(ax - at) < bx) { bx = std::fabs(ax - at); a.x = at; lx = line; } }; auto ty = [&](float at, float line) { if (std::fabs(ay - at) < by) { by = std::fabs(ay - at); a.y = at; ly = line; } };
                tx(e, e); tx(disp.x - e - s.x, disp.x - e); tx((disp.x - s.x) * 0.5f, disp.x * 0.5f); ty(e, e); ty(disp.y - e - s.y, disp.y - e); ty((disp.y - s.y) * 0.5f, disp.y * 0.5f);
                for (int i = 0; i < kBoxes; ++i) if (i != g_drag && g_box[i].on) { const Box& o = g_box[i]; tx(o.a.x, o.a.x); tx(o.b.x - s.x, o.b.x); ty(o.a.y, o.a.y); ty(o.b.y - s.y, o.b.y); ty(o.b.y + 10 * S, o.b.y); ty(o.a.y - 10 * S - s.y, o.a.y); }
                if (lx >= 0) dl->AddLine(ImVec2(lx, 0), ImVec2(lx, disp.y), A(Accent(0.6f)), 1 * S); if (ly >= 0) dl->AddLine(ImVec2(0, ly), ImVec2(disp.x, ly), A(Accent(0.6f)), 1 * S);
            }
            *BoxX(g_drag) = std::clamp(a.x / std::max(1.f, disp.x - s.x), 0.f, 1.f); *BoxY(g_drag) = std::clamp(a.y / std::max(1.f, disp.y - s.y), 0.f, 1.f); ConfigMarkDirty();
        }
    }
    for (int i = 0; i < kBoxes; ++i) {
        const Box& b = g_box[i]; if (!b.on) continue; const bool act = i == g_drag || (g_drag < 0 && i == hit), own = *BoxX(i) >= 0; const ImVec2 q(b.a.x - 3 * S, b.a.y - 3 * S), z(b.b.x + 3 * S, b.b.y + 3 * S);
        if (act) dl->AddRectFilled(q, z, A(Accent(0.12f)), 8 * S); dl->AddRect(q, z, A(act ? Accent() : RGBA(255, 255, 255, own ? 0.55f : 0.28f)), 8 * S, 0, (act ? 2 : 1.2f) * S);
        if (act) { std::string t = BoxName(i); if (i < WG_Count) { char s[16]; snprintf(s, sizeof s, " · %.0f%%", g_cfg.wid[i].scale * 100); t += s; } const ImVec2 ts = TextSize(F_Small, t.c_str()); const float y = q.y > ts.y + 12 * S ? q.y - ts.y - 8 * S : z.y + 4 * S, x = std::clamp(q.x, 4 * S, std::max(4 * S, disp.x - ts.x - 18 * S)); dl->AddRectFilled(ImVec2(x, y), ImVec2(x + ts.x + 14 * S, y + ts.y + 5 * S), A(Accent()), 5 * S); Text(dl, F_Small, ImVec2(x + 7 * S, y + 2 * S), OnAccent(), t.c_str()); }
    }
    g_alpha = sa;
}

// ================================================================== the tab
struct HudLook { const char* name; const char* desc; unsigned on; int look[WG_Count]; bool foeWay, foeState, foeLook, dang; int dangStyle; bool hide; };
const HudLook kHudLooks[] = {
    {"Минимум", "Только подсказка, куда идти", 1u << WG_Turn, {0, 0, 0, 0, 2, 2, 2, 4}, false, false, false, false, 0, false},
    {"Разведка", "Мини-карта, компас и планы врагов", 1u << WG_Compass | 1u << WG_Map | 1u << WG_Foes, {0, 0, 1, 1, 0, 0, 0, 4}, true, true, true, false, 2, true},
    {"Спидран", "Таймер, путь, побег, предмет и призрак", 1u << WG_Escape | 1u << WG_Turn | 1u << WG_Use | 1u << WG_Ghost | 1u << WG_Timer, {1, 1, 1, 1, 1, 2, 1, 0}, false, false, false, false, 0, false},
    {"Хоррор", "Почти пустой экран и тревога по краям", 0, {1, 2, 2, 2, 2, 2, 2, 1}, false, false, false, true, 0, false},
    {"Всё сразу", "Все виджеты и подсказки", (1u << WG_Count) - 1, {0, 0, 0, 0, 0, 0, 0, 0}, true, true, true, true, 2, true},
};
void HudPreset(int i) {
    const HudLook& l = kHudLooks[i]; Config& c = g_cfg;
    for (int k = 0; k < WG_Count; ++k) { c.wid[k].on = l.on >> k & 1; c.wid[k].look = l.look[k]; }
    c.foeWay = l.foeWay; c.foeState = l.foeState; c.foeLook = l.foeLook; c.dangOn = l.dang; c.dangStyle = l.dangStyle; c.hideShow = l.hide; ConfigMarkDirty();
}
void TabHud() {
    Config& c = g_cfg; ImDrawList* dl = ImGui::GetWindowDrawList(); const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    if (Button("hded", "Расставить всё мышью", ImVec2(w, 46 * S), true, F_Semi)) { g_hudEdit = true; g_hudHidden = false; }
    ImGui::Dummy(ImVec2(w, 2 * S));
    SegRow("hdsub", nullptr, &g_hudSub, {"Виджеты", "Тревога по краям", "Готовые наборы", "Рекорды"});
    if (g_hudSub == 0) {
        const int cols = w > 460 * S ? 2 : 1; const ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * (cols - 1)) / cols, 60 * S);
        for (int i = 0; i < WG_Count; ++i) {
            const ImVec2 a(g.x + (i % cols) * (cell.x + gap), g.y + (i / cols) * (cell.y + gap)), b(a.x + cell.x, a.y + cell.y); const float sw = 58 * S; bool& on = c.wid[i].on;
            ImGui::PushID(8500 + i); ImGui::SetCursorScreenPos(a); if (ImGui::InvisibleButton("##wid", ImVec2(cell.x - sw, cell.y))) g_hudSel = i; float hv = ImGui::IsItemHovered() ? 1.f : 0.f;
            ImGui::SetCursorScreenPos(ImVec2(b.x - sw, a.y)); if (ImGui::InvisibleButton("##won", ImVec2(sw, cell.y))) { on = !on; g_hudSel = i; ConfigMarkDirty(); } const bool sh = ImGui::IsItemHovered(); hv = Anim(ImGui::GetID("hv"), std::max(hv, sh ? 1.f : 0.f), 16.f); const float k = Anim(ImGui::GetID("on"), on ? 1.f : 0.f, 14.f); ImGui::PopID();
            Card(dl, a, b, hv, g_hudSel == i, 11.f); TextFit(dl, F_Semi, ImVec2(a.x + 13 * S, a.y + 11 * S), C_TEXT, kWidgets[i].name, cell.x - sw - 14 * S); TextFit(dl, F_Small, ImVec2(a.x + 13 * S, a.y + 33 * S), C_DIM, kWidgets[i].desc, cell.x - sw - 14 * S); Switch(dl, ImVec2(b.x - 50 * S, a.y + (cell.y - 22 * S) * 0.5f), k, sh ? 1.f : 0.f);
        }
        ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (WG_Count + cols - 1) / cols * (cell.y + gap))); ImGui::Dummy(ImVec2(w, 0));
        const int i = std::clamp(g_hudSel, 0, WG_Count - 1); Widget& q = c.wid[i];
        SectionLabel((std::string("НАСТРОЙКА: ") + kWidgets[i].name).c_str());
        ImGui::PushID(8600 + i);
        { const auto& l = kWidgets[i].looks; if (l[3]) SegRow("look", "Вид", &q.look, {l[0], l[1], l[2], l[3], l[4]}); else SegRow("look", "Вид", &q.look, {l[0], l[1], l[2]}); }
        PctRow("scale", "Размер", &q.scale, 0.6f, 2.f);
        ToggleRow("back", "Подложка", nullptr, &q.back, true);
        if (q.back) PctRow("alpha", "Непрозрачность подложки", &q.alpha, 0.1f, 1.f);
        if (c.wdTheme || (i != WG_Foes && i != WG_Ghost)) { ToggleRow("accent", "Цветом акцента", nullptr, &q.accent, true); if (!q.accent) ColorRow("col", "Цвет", q.col); }
        if (i == WG_Compass) { SliderRow("cw", "Ширина", &c.cmpW, 240.f, 1100.f, "%.0f px"); SliderRow("cv", "Угол обзора", &c.cmpView, 90.f, 360.f, "%.0f°"); ToggleRow("cf", "Враги", nullptr, &c.cmpFoes, true); ToggleRow("cg", "Цель", nullptr, &c.cmpGoal, true); ToggleRow("cm", "Метки с карты", nullptr, &c.cmpMarks, true); ToggleRow("ci", "Предметы", nullptr, &c.cmpItems, true); ToggleRow("ch", "Укрытия", nullptr, &c.cmpHide, true); }
        if (i == WG_Map) { SliderRow("ms", "Диаметр", &c.mapSize, 120.f, 420.f, "%.0f px"); SliderRow("mr", "Радиус обзора", &c.mapRange, 8.f, 50.f, "%.0f м"); ToggleRow("mt", "Поворачивать за взглядом", nullptr, &c.mapTurn, true); ToggleRow("mi", "Предметы", nullptr, &c.mapItems, true); ToggleRow("mf", "Враги", nullptr, &c.mapFoes, true); }
        if (i == WG_Foes) IntSliderRow("fm", "Сколько показывать", &c.foesMost, 1, 6);
        if (i == WG_Timer) TimerRows();
        if (i == WG_Escape) IntSliderRow("er", "Сколько дел показывать", &c.escRows, 0, 8);
        if (q.x >= 0 && Button("home", "Вернуть на обычное место", ImVec2(230 * S, 36 * S), false, F_Body)) { q.x = q.y = -1.f; ConfigMarkDirty(); }
        ImGui::PopID();
        SectionLabel("ЦВЕТА ВСЕХ ВИДЖЕТОВ");
        ToggleRow("wdth", "Всё в цвет темы", "Рамки, подложки, цифры и значки — оттенки одного цвета. Выключите, чтобы у каждого смысла был свой цвет", &c.wdTheme);
        if (c.wdTheme) {
            ToggleRow("wdal", "Погоню выделять красным", nullptr, &c.wdAlarm, true);
            PctRow("wdti", "Оттенок подложки", &c.wdTint, 0.f, 0.6f); PctRow("wded", "Заметность рамки", &c.wdEdge, 0.f, 1.f);
            if (std::any_of(std::begin(c.wid), std::end(c.wid), [](const Widget& x) { return !x.accent; }) && Button("wdall", "Всем виджетам цвет темы", ImVec2(250 * S, 36 * S), false, F_Body)) { for (auto& x : c.wid) x.accent = true; ConfigMarkDirty(); }
        }
        PctRow("wdro", "Скругление", &c.wdRound, 0.f, 2.f);
        BindRow(BA_Widgets); BindRow(BA_Timer);
        Note("Пока открыта эта вкладка, включённые виджеты видны за меню: изменения заметны сразу. Клавиша прячет и возвращает их во время игры.");
    } else if (g_hudSub == 1) {
        ToggleRow("dgon", "Тревога по краям", "Края экрана наливаются цветом, когда враг близко: чем ближе, тем сильнее и чаще пульс", &c.dangOn);
        SegRow("dgst", "Вид", &c.dangStyle, {"Все края", "Рамка", "Сторона врага"});
        SliderRow("dgds", "С какого расстояния", &c.dangDist, 4.f, 40.f, "%.0f м");
        PctRow("dgpw", "Сила", &c.dangPower, 0.1f, 1.f);
        ToggleRow("dgpl", "Пульс", nullptr, &c.dangPulse, true);
        ToggleRow("dgsc", "Жёлтая, пока враг не гонится", nullptr, &c.dangState, true);
        ColorRow("dgcl", "Цвет", c.dangCol);
        Note("Пока открыта эта страница, тревога показывается для примера.");
    } else if (g_hudSub == 3) RecordsPage();
    else {
        for (int i = 0; i < (int)std::size(kHudLooks); ++i) {
            const float h = 58 * S; const ImVec2 p = ImGui::GetCursorScreenPos(); ImGui::PushID(8700 + i);
            if (ImGui::InvisibleButton("##set", ImVec2(w, h))) { HudPreset(i); Toast(std::string("Набор «") + kHudLooks[i].name + "» включён", TK_Success, TC_Game); }
            const float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f); ImGui::PopID();
            Card(dl, p, ImVec2(p.x + w, p.y + h), hv, false, 11.f); TextFit(dl, F_Semi, ImVec2(p.x + 16 * S, p.y + 10 * S), LerpCol(C_TEXT, Accent(), hv), kHudLooks[i].name, w - 60 * S); TextFit(dl, F_Small, ImVec2(p.x + 16 * S, p.y + 33 * S), C_DIM, kHudLooks[i].desc, w - 60 * S); DrawIcon(dl, IC_ARROW, ImVec2(p.x + w - 22 * S, p.y + h * 0.5f), 8 * S, A(LerpCol(C_DIM, Accent(), hv))); ImGui::Dummy(ImVec2(w, RowGap()));
        }
        Note("Набор меняет только состав и вид: места, размеры и цвета блоков остаются вашими. Свой набор целиком сохраняется во вкладке «Конфиги».");
        if (Button("hdall", Confirming("hdall") ? "Нажмите ещё раз" : "Вернуть все блоки на места", ImVec2(250 * S, 36 * S), Confirming("hdall"), F_Body) && ConfirmClick("hdall")) HudReset();
    }
}
