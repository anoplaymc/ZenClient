// ZenClient - tabs: the map, the time machine, the rules, the statistics; the overlay of the rewind and of the "sense".
// Included from ui.cpp inside its anonymous namespace. The logic is in world.hpp, the game side in features_world.inl.

std::string Clock(float t) { char b[32]; int s = (int)std::max(0.f, t); if (s >= 3600) snprintf(b, sizeof b, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); else snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60); return b; }
std::string Metres(float d) { char b[32]; if (d < 0) return "—"; if (d >= 1000) snprintf(b, sizeof b, "%.2f км", d / 1000); else snprintf(b, sizeof b, d < 10 ? "%.1f м" : "%.0f м", d); return b; }
ImU32 DangerCol(float d) { return d < 0 ? C_FAINT : d < 4 ? RGBA(255, 92, 104) : d < 9 ? RGBA(255, 186, 72) : Accent(); }

// Distance to the nearest enemy over time: the closer, the higher and the redder.
void DangerGraph(ImDrawList* dl, ImVec2 a, ImVec2 b, const std::vector<float>& v) {
    dl->AddRectFilled(a, b, A(RGBA(255, 255, 255, 0.025f)), CardR(-4));
    if (v.empty()) return;
    float w = (b.x - a.x) / v.size();
    for (size_t i = 0; i < v.size(); ++i) {
        float k = v[i] < 0 ? 0.f : 1.f - std::clamp(v[i] / 25.f, 0.f, 1.f);
        float h = std::max(2 * S, k * (b.y - a.y - 4 * S));
        dl->AddRectFilled(ImVec2(a.x + i * w, b.y - h), ImVec2(a.x + i * w + std::max(1.f, w - (w > 3 ? 1.f : 0.f)), b.y), A(WithAlpha(DangerCol(v[i]), 0.85f)));
    }
}

// ================================================================== map
float g_mapZoom = 0.f;                       // pixels per metre, 0: everything fits
ImVec2 g_mapPan(0, 0);                       // metres
int g_mapFloor = -1;                         // -1: where the player is
char g_markName[40] = "";

void TabMap() {
    static std::vector<world::Cell> cells;
    static std::vector<float> floors;
    static int rev = -1;
    std::vector<world::Seen> foes, items;
    std::vector<world::Mark> marks;
    world::P3 me; float yaw; bool live, control;
    {
        std::lock_guard<std::mutex> lk(world::g_world.m);
        auto& w = world::g_world;
        if (rev != w.cellsRev) { rev = w.cellsRev; cells = w.cells; floors = world::Floors(cells); }
        foes = w.foes; items = w.items; marks = w.marks; me = w.me; yaw = w.yaw; live = w.live; control = w.control;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    if (!live) Note("Начните забег: карта рисуется сама, пока вы ходите по дому. Пройденное сохраняется между забегами.", true);
    // ---- storeys and the scale
    int here = world::FloorOf(floors, me.y), shown = g_mapFloor < 0 || g_mapFloor >= (int)floors.size() ? here : g_mapFloor;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float x = p.x, bh = 32 * S;
    auto put = [&](const char* id, const char* label, float bw, bool on) { ImGui::SetCursorScreenPos(ImVec2(x, p.y)); bool r = Button(id, label, ImVec2(bw, bh), on, F_Small); x += bw + 6 * S; return r; };
    if (put("mfa", "Мой этаж", 84 * S, g_mapFloor < 0)) g_mapFloor = -1;
    for (int i = 0; i < (int)floors.size(); ++i) {
        char id[8], t[8]; snprintf(id, sizeof id, "mf%d", i); snprintf(t, sizeof t, "%d", i + 1);
        if (put(id, t, 32 * S, g_mapFloor == i)) g_mapFloor = i;
    }
    x = p.x + w - 32 * S * 2 - 74 * S - 12 * S;
    float mul = 0;
    if (put("mzo", "-", 32 * S, false)) mul = 1 / 1.4f;
    if (put("mzi", "+", 32 * S, false)) mul = 1.4f;
    if (put("mza", "Целиком", 74 * S, g_mapZoom <= 0)) { g_mapZoom = 0; g_mapPan = ImVec2(0, 0); }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + bh + 6 * S));

    // ---- the picture
    p = ImGui::GetCursorScreenPos();
    ImVec2 size(w, 330 * S), b(p.x + size.x, p.y + size.y), mid((p.x + b.x) * 0.5f, (p.y + b.y) * 0.5f);
    ImGui::InvisibleButton("##map", size);
    bool hov = ImGui::IsItemHovered();
    static float moved = 0;
    if (ImGui::IsItemActivated()) moved = 0;
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    auto grow = [&](float X, float Z) { x0 = std::min(x0, X); x1 = std::max(x1, X); z0 = std::min(z0, Z); z1 = std::max(z1, Z); };
    for (auto& c : cells) if (floors.empty() || world::FloorOf(floors, c.p.y) == shown) grow(c.p.x, c.p.z);
    if (live && shown == here) grow(me.x, me.z);
    if (x1 < x0) { x0 = z0 = -5; x1 = z1 = 5; }
    float fit = std::clamp(std::min((size.x - 30 * S) / (x1 - x0 + 2), (size.y - 30 * S) / (z1 - z0 + 2)), 2.f, 40 * S);
    if (mul > 0) g_mapZoom = std::clamp((g_mapZoom > 0 ? g_mapZoom : fit) * mul, 3.f, 90 * S);
    float k = Anim("##mapzoom", g_mapZoom > 0 ? g_mapZoom : fit, 12.f);
    if (k < 1) k = fit;
    if (ImGui::IsItemActive()) { ImVec2 d = ImGui::GetIO().MouseDelta; moved += std::fabs(d.x) + std::fabs(d.y); if (moved > 5 * S) { if (g_mapZoom <= 0) g_mapZoom = fit; g_mapPan.x -= d.x / k; g_mapPan.y += d.y / k; } }
    g_mapPan.x = std::clamp(g_mapPan.x, -(x1 - x0) * 0.5f - 5, (x1 - x0) * 0.5f + 5); g_mapPan.y = std::clamp(g_mapPan.y, -(z1 - z0) * 0.5f - 5, (z1 - z0) * 0.5f + 5);
    float cx = (x0 + x1) * 0.5f + g_mapPan.x, cz = (z0 + z1) * 0.5f + g_mapPan.y;
    auto at = [&](float X, float Z) { return ImVec2(mid.x + (X - cx) * k, mid.y - (Z - cz) * k); };
    dl->AddRectFilled(p, b, A(Surface(-6, -6, -7)), CardR());
    dl->PushClipRect(p, b, true);
    int top = 1;
    for (auto& c : cells) if (c.mine) top = std::max(top, c.visits);
    float half = world::kCell * k * 0.5f + 0.5f;
    for (auto& c : cells) {
        if (!floors.empty() && world::FloorOf(floors, c.p.y) != shown) continue;
        ImVec2 q = at((std::floor(c.p.x / world::kCell) + 0.5f) * world::kCell, (std::floor(c.p.z / world::kCell) + 0.5f) * world::kCell);
        if (q.x < p.x - half || q.x > b.x + half || q.y < p.y - half || q.y > b.y + half) continue;
        float heat = std::log1p((float)c.visits) / std::log1p((float)top);
        dl->AddRectFilled(ImVec2(q.x - half, q.y - half), ImVec2(q.x + half, q.y + half), A(c.mine ? AccentMix(0.f, 0.22f + 0.5f * heat) : RGBA(150, 160, 185, 0.22f)));
    }
    ImVec2 ms = ImGui::GetIO().MousePos;
    std::string tip;
    float best = 11 * S;
    world::P3 to; bool aim = false;
    auto near_ = [&](ImVec2 q, const std::string& t, world::P3 where) { float d = std::hypot(q.x - ms.x, q.y - ms.y); if (hov && d < best) { best = d; tip = t; to = where; aim = true; } };
    auto same = [&](float y) { return floors.empty() || world::FloorOf(floors, y) == shown; };
    for (auto& i : items) {
        if (!same(i.p.y - 0.6f)) continue;
        ImVec2 q = at(i.p.x, i.p.z);
        dl->AddRectFilled(ImVec2(q.x - 3 * S, q.y - 3 * S), ImVec2(q.x + 3 * S, q.y + 3 * S), A(Col3(g_cfg.espCatCol[std::clamp(i.type, 0, (int)IT_Count - 1)])), 1.5f * S);
        near_(q, i.label, i.p);
    }
    for (auto& m : marks) {
        if (!same(m.p.y)) continue;
        ImVec2 q = at(m.p.x, m.p.z);
        dl->AddTriangleFilled(q, ImVec2(q.x - 5 * S, q.y - 10 * S), ImVec2(q.x + 5 * S, q.y - 10 * S), A(RGBA(255, 214, 90)));
        dl->AddCircleFilled(ImVec2(q.x, q.y - 11 * S), 5 * S, A(RGBA(255, 214, 90)), 14);
        near_(ImVec2(q.x, q.y - 8 * S), m.name, m.p);
    }
    for (auto& f : foes) {
        if (!same(f.p.y)) continue;
        ImVec2 q = at(f.p.x, f.p.z);
        ImU32 col = Col3(g_cfg.espNpcCol);
        dl->AddCircleFilled(q, (9 + 2 * std::sin(g_time * 5)) * S, A(WithAlpha(col, 0.25f)), 20);
        dl->AddCircleFilled(q, 5 * S, A(col), 16);
        if (f.type <= 2) Text(dl, F_Small, ImVec2(q.x + 9 * S, q.y - 8 * S), C_TEXT, f.label.c_str());
    }
    if (live && shown == here) {
        ImVec2 q = at(me.x, me.z), d(std::sin(yaw), -std::cos(yaw)), n(-d.y, d.x);
        dl->AddTriangleFilled(ImVec2(q.x + d.x * 10 * S, q.y + d.y * 10 * S), ImVec2(q.x - d.x * 6 * S + n.x * 6 * S, q.y - d.y * 6 * S + n.y * 6 * S), ImVec2(q.x - d.x * 6 * S - n.x * 6 * S, q.y - d.y * 6 * S - n.y * 6 * S), A(IM_COL32_WHITE));
    }
    if (cells.empty()) { const char* t = "Карта пока пустая"; ImVec2 ts = TextSize(F_Semi, t); Text(dl, F_Semi, ImVec2(mid.x - ts.x * 0.5f, mid.y - ts.y * 0.5f), C_DIM, t); }
    // ---- a click takes the player there
    if (hov && !cells.empty()) {
        world::P3 spot{cx + (ms.x - mid.x) / k, floors.empty() ? me.y : floors[shown], cz - (ms.y - mid.y) / k};
        if (!aim) {
            float d = std::max(0.8f, 9 * S / k); d *= d;
            for (auto& c : cells) if (c.mine && same(c.p.y)) { float X = c.p.x - spot.x, Z = c.p.z - spot.z; if (X * X + Z * Z < d) { d = X * X + Z * Z; to = c.p; aim = true; } }
            if (aim) { dl->AddCircle(at(to.x, to.z), 7 * S, A(IM_COL32_WHITE), 20, 1.5f * S); tip = "Перейти сюда"; }
        }
        if (aim && live && ImGui::IsMouseReleased(0) && moved <= 5 * S) ActionWorld(WA_Goto, to.x, to.y, to.z);
    }
    dl->PopClipRect();
    dl->AddRect(p, b, A(Edge()), CardR());
    if (!tip.empty()) {
        ImVec2 ts = TextSize(F_Small, tip.c_str()), t0(std::min(ms.x + 14 * S, b.x - ts.x - 18 * S), ms.y - 28 * S);
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        fg->AddRectFilled(t0, ImVec2(t0.x + ts.x + 16 * S, t0.y + ts.y + 8 * S), A(RGBA(8, 9, 12, 0.95f)), 6 * S);
        Text(fg, F_Small, ImVec2(t0.x + 8 * S, t0.y + 4 * S), C_TEXT, tip.c_str());
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, b.y));
    ImGui::Dummy(ImVec2(w, RowGap()));
    Note("Нажмите на пройденное место, предмет или метку, чтобы оказаться там. Серое — где ходили враги, а вы ещё нет: туда телепорта нет. Карту можно двигать мышью.");

    // ---- marks
    SectionLabel("МЕТКИ");
    ImVec2 q = ImGui::GetCursorScreenPos();
    float bw = 150 * S;
    InputField("##markname", "Название метки", g_markName, sizeof g_markName, w - bw - gap, 36 * S);
    ImGui::SetCursorScreenPos(ImVec2(q.x + w - bw, q.y));
    if (Button("mkadd", "Поставить здесь", ImVec2(bw, 36 * S), control, F_Body)) { ActionWorld(WA_Mark, 0, 0, 0, g_markName); g_markName[0] = 0; }
    ImGui::SetCursorScreenPos(ImVec2(q.x, q.y + 36 * S + gap));
    for (int i = 0; i < (int)marks.size(); ++i) {
        ImVec2 r = ImGui::GetCursorScreenPos();
        float h = 42 * S;
        Card(dl, r, ImVec2(r.x + w, r.y + h), 0.f, false, 11.f);
        TextFit(dl, F_Semi, ImVec2(r.x + 14 * S, r.y + (h - F_Semi->FontSize) * 0.5f), C_TEXT, marks[i].name + (live ? "  ·  " + Metres(world::Dist(marks[i].p, me)) : ""), w - 220 * S);
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(ImVec2(r.x + w - 186 * S, r.y + 6 * S));
        if (Button("mkgo", "Перейти", ImVec2(90 * S, h - 12 * S), control, F_Body)) ActionWorld(WA_GoMark, (float)i);
        ImGui::SetCursorScreenPos(ImVec2(r.x + w - 90 * S, r.y + 6 * S));
        if (Button("mkdel", "Удалить", ImVec2(84 * S, h - 12 * S), false, F_Body)) ActionWorld(WA_DelMark, (float)i);
        ImGui::PopID();
        ImGui::SetCursorScreenPos(ImVec2(r.x, r.y + h));
        ImGui::Dummy(ImVec2(w, RowGap()));
    }
    SectionLabel("НАСТРОЙКИ");
    ToggleRow("wlog", "Вести карту и журнал", "Запоминать пройденные места и статистику забегов", &g_cfg.worldLog);
    if (!cells.empty() && Button("mapclr", Confirming("mapclr") ? "Нажмите ещё раз" : "Стереть карту", ImVec2(170 * S, 36 * S), Confirming("mapclr"), F_Body) && ConfirmClick("mapclr")) ActionWorld(WA_ClearMap);
}

// ================================================================== time machine
void TabTime() {
    std::vector<float> danger; float len; bool live;
    { std::lock_guard<std::mutex> lk(world::g_world.m); danger = world::g_world.danger; len = world::g_world.history; live = world::g_world.live; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    SectionLabel("ПОСЛЕДНЯЯ МИНУТА");
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + 118 * S);
    Card(dl, p, b, 0.f, live, 11.f);
    char t[64];
    snprintf(t, sizeof t, live ? "Записано %.0f с" : "Запись начнётся вместе с забегом", len);
    Text(dl, F_Semi, ImVec2(p.x + 14 * S, p.y + 10 * S), C_TEXT, t);
    const char* hint = "чем выше столбик, тем ближе был враг";
    Text(dl, F_Small, ImVec2(b.x - 14 * S - TextSize(F_Small, hint).x, p.y + 12 * S), C_DIM, hint);
    DangerGraph(dl, ImVec2(p.x + 14 * S, p.y + 36 * S), ImVec2(b.x - 14 * S, b.y - 12 * S), danger);
    ImGui::SetCursorScreenPos(ImVec2(p.x, b.y));
    ImGui::Dummy(ImVec2(w, RowGap()));
    ImVec2 g = ImGui::GetCursorScreenPos();
    static const int sec[] = {5, 10, 30, 60};
    float bw = (w - gap * 3) / 4;
    for (int i = 0; i < 4; ++i) {
        char id[8], l[32]; snprintf(id, sizeof id, "rw%d", sec[i]); snprintf(l, sizeof l, "Назад %d с", sec[i]);
        ImGui::SetCursorScreenPos(ImVec2(g.x + i * (bw + gap), g.y));
        if (Button(id, l, ImVec2(bw, 40 * S), live && len >= 1, F_Semi)) ActionWorld(WA_Rewind, (float)sec[i]);
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + 40 * S));
    ImGui::Dummy(ImVec2(w, RowGap()));
    SectionLabel("КЛАВИШИ");
    const int was = g_bindCapture;
    for (int a : {BA_Rewind, BA_Mark, BA_Return}) BindRow(a);
    if (was >= 0 && ImGui::IsMouseClicked(0) && g_bindCapture == was && !ImGui::IsAnyItemActive()) g_bindCapture = -1;
    SectionLabel("НАСТРОЙКИ");
    ToggleRow("rwf", "Вместе с врагами", "Враги тоже возвращаются туда, где были", &g_cfg.rewindFoes);
    SliderRow("rws", "Скорость перемотки", &g_cfg.rewindSpeed, 1.f, 8.f, "x%.1f");
    Note("Перемотка возвращает вас и врагов по вашему же пути. Двери, предметы и сломанные вещи остаются как есть, поимку она не отменяет.");
}

// ================================================================== rules
const char* kConds[world::WC_Count] = {"Враг ближе, чем", "Врага нет ближе, чем", "Враг бежит на вас", "Вы стоите на месте", "Забег идёт дольше", "Наступил день"};
const char* kCondFmt[world::WC_Count] = {"%.1f м", "%.0f м", "%.1f м/с", "%.0f с", "%.0f мин", "%.0f"};
const char* kActs[world::WD_Count] = {"Невидимость", "Заморозка врагов", "God Mode", "Замедлить время", "Ускорение", "Уведомить", "Назад на 5 секунд", "К последней метке"};

void TabAuto() {
    Config& c = g_cfg;
    static std::string src = "?";
    static std::vector<world::Rule> rules;
    if (src != c.autoRules) { src = c.autoRules; rules = world::RulesParse(src); }
    unsigned active; bool live;
    { std::lock_guard<std::mutex> lk(world::g_world.m); active = world::g_world.active; live = world::g_world.live; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    bool changed = false;
    ToggleRow("aon", "Автоматика", "Клиент сам включает функции, когда выполняется условие, и выключает их обратно", &c.autoOn);
    // ---- ready ones
    SectionLabel("ГОТОВЫЕ ПРАВИЛА  ·  НАЖМИТЕ, ЧТОБЫ ДОБАВИТЬ");
    static const struct { const char *name, *desc; world::Rule r; } ready[] = {
        {"Тень", "враг ближе 5 м — невидимость", {true, world::WC_Near, 0, 5, world::WD_Invisible}},
        {"Рефлекс", "враг ближе 7 м — время медленнее", {true, world::WC_Near, 0, 7, world::WD_Slow}},
        {"Рывок", "враг бежит на вас — ускорение", {true, world::WC_Rush, 0, 2, world::WD_Speed}},
        {"Спасатель", "враг ближе 2 м — назад на 5 секунд", {true, world::WC_Near, 0, 2, world::WD_Rewind}},
        {"Сторож", "враг ближе 12 м — уведомление", {true, world::WC_Near, 0, 12, world::WD_Tell}},
        {"Передышка", "стоите 10 секунд — враги замирают", {true, world::WC_Still, 0, 10, world::WD_Freeze}},
    };
    const int cols = 3;
    ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * (cols - 1)) / cols, 62 * S);
    for (int i = 0; i < (int)std::size(ready); ++i) {
        ImVec2 a(g.x + (i % cols) * (cell.x + gap), g.y + (i / cols) * (cell.y + gap)), e(a.x + cell.x, a.y + cell.y);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##ready", cell)) { if ((int)rules.size() < world::kMaxRules) { rules.push_back(ready[i].r); changed = true; } else Toast("Правил уже 12, это предел", TK_Warning); }
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        ImGui::PopID();
        Card(dl, a, e, hv, false, 11.f);
        TextFit(dl, F_Semi, ImVec2(a.x + 12 * S, a.y + 8 * S), LerpCol(C_TEXT, Accent(), hv), ready[i].name, cell.x - 24 * S);
        dl->PushClipRect(a, e, true);
        TextWrapped(dl, F_Small, ImVec2(a.x + 12 * S, a.y + 28 * S), C_DIM, ready[i].desc, cell.x - 20 * S);
        dl->PopClipRect();
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + 2 * (cell.y + gap)));
    ImGui::Dummy(ImVec2(w, 0));
    // ---- own ones
    SectionLabel("ВАШИ ПРАВИЛА");
    if (rules.empty()) Note("Правил пока нет. Добавьте готовое или создайте своё.");
    static const char* who[32]; int whoN = 1; who[0] = "Любой враг";
    for (int i = 0; i < NpcTypeCount() && whoN < 32; ++i) who[whoN++] = NpcTypeName(i);
    int del = -1;
    for (int i = 0; i < (int)rules.size(); ++i) {
        world::Rule& r = rules[i];
        ImGui::PushID(100 + i);
        bool work = live && c.autoOn && (active >> i & 1);
        std::string title = std::to_string(i + 1) + ". " + kConds[r.cond], sub = std::string("тогда: ") + kActs[r.act] + (work ? "  ·  работает" : "");
        changed |= ToggleRow("ron", title.c_str(), sub.c_str(), &r.on);
        if (ChoiceRow("rc", "Если", &r.cond, kConds, world::WC_Count)) { float lo, hi; world::CondRange(r.cond, lo, hi, r.val); changed = true; }
        if (r.cond <= world::WC_Rush) changed |= ChoiceRow("rw", "Кто", &r.who, who, whoN);
        float lo, hi, def; world::CondRange(r.cond, lo, hi, def);
        changed |= SliderRow("rv", "Значение", &r.val, lo, hi, kCondFmt[r.cond]);
        changed |= ChoiceRow("ra", "Тогда", &r.act, kActs, world::WD_Count);
        if (Button("rdel", "Удалить правило", ImVec2(160 * S, 32 * S), false, F_Small)) del = i;
        ImGui::Dummy(ImVec2(w, 10 * S));
        ImGui::PopID();
    }
    if (del >= 0) { rules.erase(rules.begin() + del); changed = true; }
    if ((int)rules.size() < world::kMaxRules && Button("radd", "Новое правило", ImVec2(170 * S, 38 * S), true, F_Semi)) { rules.push_back({}); changed = true; }
    ImGui::Dummy(ImVec2(w, 4 * S));
    if (changed) { src = c.autoRules = world::RulesText(rules); ConfigMarkDirty(); }
    SliderRow("asl", "Насколько замедлять время", &c.autoSlow, 0.1f, 0.9f, "x%.2f");
    Note("Правило держит функцию, пока условие верно, и ещё не меньше секунды. То, что вы включили сами, автоматика не выключает. Ускорение берёт множитель из вкладки «Игрок».");
}
// The game side hears about every change, also from a loaded config. Every frame, render thread.
void RulesSync() {
    static std::string sent;
    if (sent == g_cfg.autoRules) return;
    sent = g_cfg.autoRules;
    ActionRules(world::RulesParse(sent));
}

// ================================================================== statistics
void TabStats() {
    world::Run cur; std::vector<float> curve; bool on; std::vector<world::Run> runs;
    { std::lock_guard<std::mutex> lk(world::g_world.m); cur = world::g_world.cur; curve = world::g_world.curve; on = world::g_world.runOn; runs = world::g_world.runs; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    auto tiles = [&](std::initializer_list<std::pair<const char*, std::string>> v) {
        const int cols = 4;
        ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * (cols - 1)) / cols, 58 * S);
        int i = 0;
        for (auto& [name, val] : v) {
            ImVec2 a(g.x + (i % cols) * (cell.x + gap), g.y + (i / cols) * (cell.y + gap));
            Card(dl, a, ImVec2(a.x + cell.x, a.y + cell.y), 0.f, false, 11.f);
            TextFit(dl, F_Title, ImVec2(a.x + 12 * S, a.y + 8 * S), C_TEXT, val, cell.x - 20 * S);
            TextFit(dl, F_Small, ImVec2(a.x + 12 * S, a.y + 35 * S), C_DIM, name, cell.x - 20 * S);
            ++i;
        }
        ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (i + cols - 1) / cols * (cell.y + gap)));
        ImGui::Dummy(ImVec2(w, 0));
    };
    SectionLabel("ТЕКУЩИЙ ЗАБЕГ");
    if (!on) Note(g_cfg.worldLog ? "Сейчас забега нет." : "Журнал выключен: включите «Вести карту и журнал» во вкладке «Карта».", !g_cfg.worldLog);
    else {
        tiles({{"время", Clock(cur.time)}, {"пройдено", Metres(cur.dist)}, {"ближе всего враг", Metres(cur.nearest)}, {"опасных встреч", std::to_string(cur.meets)},
               {"поймали", std::to_string(cur.caught)}, {"день", cur.day ? std::to_string(cur.day) : "—"}, {"перемоток", std::to_string(cur.rewinds)}, {"телепортов", std::to_string(cur.jumps)}});
        ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + 80 * S);
        DangerGraph(dl, p, b, curve);
        ImGui::Dummy(ImVec2(w, 80 * S + RowGap()));
    }
    SectionLabel("ВСЕГО");
    float time = 0, dist = 0, longest = 0; int meets = 0, caught = 0, clean = 0;
    for (auto& r : runs) { time += r.time; dist += r.dist; longest = std::max(longest, r.time); meets += r.meets; caught += r.caught; clean += !r.caught; }
    tiles({{"забегов", std::to_string(runs.size())}, {"в игре", Clock(time)}, {"пройдено", Metres(dist)}, {"самый долгий", Clock(longest)},
           {"опасных встреч", std::to_string(meets)}, {"поймали", std::to_string(caught)}, {"без поимки", std::to_string(clean)}, {"встреч за забег", runs.empty() ? "—" : std::to_string((int)std::lround((float)meets / runs.size()))}});
    SectionLabel("ПОСЛЕДНИЕ ЗАБЕГИ");
    if (runs.empty()) Note("Здесь появятся забеги дольше 20 секунд.");
    for (size_t i = 0; i < runs.size() && i < 20; ++i) {
        const world::Run& r = runs[i];
        ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + 54 * S);
        Card(dl, p, b, 0.f, false, 11.f);
        time_t st = (time_t)r.start; char when[32] = "—"; tm lt{};
        if (localtime_s(&lt, &st) == 0) strftime(when, sizeof when, "%d.%m  %H:%M", &lt);
        std::string sub = Metres(r.dist) + "  ·  встреч: " + std::to_string(r.meets) + "  ·  " + (r.caught ? "поймали: " + std::to_string(r.caught) : std::string("без поимки"));
        TextFit(dl, F_Semi, ImVec2(p.x + 14 * S, p.y + 9 * S), C_TEXT, std::string(when) + "  ·  " + Clock(r.time), w * 0.6f - 20 * S);
        TextFit(dl, F_Small, ImVec2(p.x + 14 * S, p.y + 30 * S), r.caught ? RGBA(255, 140, 148) : C_DIM, sub, w * 0.6f - 20 * S);
        std::vector<float> v(world::kGraph);
        for (int k = 0; k < world::kGraph; ++k) v[k] = r.graph[k] < 0 ? -1.f : r.graph[k] / 10.f;
        DangerGraph(dl, ImVec2(p.x + w * 0.62f, p.y + 8 * S), ImVec2(b.x - 10 * S, b.y - 8 * S), v);
        ImGui::Dummy(ImVec2(w, 54 * S + RowGap()));
    }
    if (!runs.empty() && Button("runclr", Confirming("runclr") ? "Нажмите ещё раз" : "Стереть журнал", ImVec2(170 * S, 36 * S), Confirming("runclr"), F_Body) && ConfirmClick("runclr")) ActionWorld(WA_ClearRuns);
    Note("Опасная встреча — Гренни, Дед или Слендрина ближе 4 метров. Столбики показывают, как близко они были по ходу забега.");
}

// ================================================================== over the game
void DrawWorld(ImDrawList* dl, ImVec2 disp) {
    bool rew, inGame; float back; unsigned hold;
    static std::vector<RadarDot> dots;
    { std::lock_guard<std::mutex> lk(world::g_world.m); rew = world::g_world.rewinding; back = world::g_world.rewound; hold = world::g_world.hold; }
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame && !g_snap.inPause; if (g_cfg.senseOn) dots = g_snap.radar; }
    const float sa = g_alpha;
    // ---- where the enemies are: arcs around the middle, thicker and redder when closer
    static float sense = 0.f;
    sense = Approach(sense, g_cfg.senseOn && inGame && !g_open && !g_cfg.cleanScreen ? 1.f : 0.f, 9.f);
    if (sense > 0.01f) {
        g_alpha = sense;
        ImVec2 o(disp.x * 0.5f, disp.y * 0.5f);
        float R = std::min(disp.x, disp.y) * 0.20f;
        for (auto& d : dots) {
            if (!d.npc || d.dist > g_cfg.senseDist) continue;
            float k = 1.f - d.dist / g_cfg.senseDist, a = std::atan2(-d.z, d.x), half = 0.10f + 0.22f * k, beat = 0.75f + 0.25f * std::sin(g_time * (3 + 9 * k));
            dl->PathArcTo(o, R, a - half, a + half, 20);
            dl->PathStroke(A(WithAlpha(DangerCol(d.dist), (0.25f + 0.65f * k) * beat)), 0, (2 + 5 * k) * S);
        }
    }
    // ---- rewind
    static float vis = 0.f;
    vis = Approach(vis, rew ? 1.f : 0.f, 14.f);
    if (vis > 0.01f) {
        g_alpha = vis;
        for (float y = std::fmod(g_time * -140 * S, 6 * S); y < disp.y; y += 6 * S) dl->AddRectFilled(ImVec2(0, y), ImVec2(disp.x, y + 1.5f * S), A(RGBA(120, 170, 255, 0.05f)));
        float m = disp.y * 0.16f;
        ImU32 c = A(RGBA(70, 120, 255, 0.30f)), n = A(RGBA(70, 120, 255, 0.f));
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(disp.x, m), c, c, n, n);
        dl->AddRectFilledMultiColor(ImVec2(0, disp.y - m), disp, n, n, c, c);
        char t[32]; snprintf(t, sizeof t, "-%.1f с", back);
        ImVec2 ts = TextSize(F_Big, t);
        float x = disp.x * 0.5f - ts.x * 0.5f, y = disp.y * 0.14f;
        for (int i = 0; i < 2; ++i) { float l = x - (24 + i * 13) * S, cy = y + ts.y * 0.5f; dl->AddTriangleFilled(ImVec2(l - 6 * S, cy), ImVec2(l + 6 * S, cy - 9 * S), ImVec2(l + 6 * S, cy + 9 * S), A(IM_COL32_WHITE)); }
        Text(dl, F_Big, ImVec2(x, y), IM_COL32_WHITE, t);
    }
    // ---- what the rules hold
    static float av = 0.f; static std::string text;
    if (hold) { text.clear(); for (int i = 0; i < world::WD_HoldCount; ++i) if (hold >> i & 1) text += (text.empty() ? "" : "  ·  ") + std::string(kActs[i]); }
    av = Approach(av, hold && inGame && !g_cfg.cleanScreen ? 1.f : 0.f, 10.f);
    if (av > 0.01f) {
        g_alpha = av;
        ImVec2 ts = TextSize(F_Small, text.c_str());
        ImVec2 a(disp.x * 0.5f - ts.x * 0.5f - 24 * S, disp.y - 92 * S), b(a.x + ts.x + 42 * S, a.y + 28 * S);
        dl->AddRectFilled(a, b, A(RGBA(10, 12, 16, 0.85f)), 14 * S);
        dl->AddRect(a, b, A(Accent(0.6f)), 14 * S);
        DrawIcon(dl, IC_BOLT, ImVec2(a.x + 16 * S, a.y + 14 * S), 7 * S, A(Accent()));
        Text(dl, F_Small, ImVec2(a.x + 30 * S, a.y + (28 * S - ts.y) * 0.5f), C_TEXT, text.c_str());
    }
    g_alpha = sa;
}
