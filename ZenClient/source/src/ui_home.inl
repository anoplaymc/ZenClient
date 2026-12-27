// ZenClient - the first tab: what is going on, the most used switches and the way to everything else.
// Included from ui.cpp inside its anonymous namespace.

struct HomeSwitch { const char* id; const char* name; bool Config::*flag; bool Config::*other; };      // other: cannot be on together
const HomeSwitch kHome[] = {
    {"god", "God Mode", &Config::god, nullptr}, {"inv", "Невидимость", &Config::invisible, nullptr}, {"frz", "Заморозка врагов", &Config::freezeEnemies, nullptr},
    {"fly", "Полёт", &Config::fly, &Config::noclip}, {"nc", "Noclip", &Config::noclip, &Config::fly}, {"spd", "Ускорение", &Config::speed, nullptr},
    {"fb", "Full Bright", &Config::fullBright, nullptr}, {"hb", "Хитбоксы", &Config::hitboxes, nullptr}, {"tsc", "Скорость времени", &Config::timeOn, nullptr},
};

void TabHome() {
    Config& c = g_cfg;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, gap = 8 * S, pad = 16 * S;
    bool inGame, inMenu; int day, dayMax; float coins; PvpSnap pvp;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame; inMenu = g_snap.inMainMenu; day = g_snap.day; dayMax = g_snap.dayMax; coins = g_snap.coins; pvp = g_snap.pvp; }

    // ---- now
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + 76 * S);
    Card(dl, p, b, 0.f, inGame, 11.f);
    std::string big = inGame ? "Идёт забег" : inMenu ? "Главное меню" : "Игра загружается", sub;
    if (inGame && pvp.on) sub = std::string("Режим: ") + kGameModes[std::clamp(pvp.mode, 0, GM_Count - 1)].name;
    else if (inGame && day > 0) sub = "День " + std::to_string(day) + (dayMax > 0 ? " из " + std::to_string(dayMax) : "");
    else sub = std::string("Меню открывает ") + MenuKeyName();
    char money[32];
    snprintf(money, sizeof money, "%.0f", coins);
    float mw = TextSize(F_Title, money).x;
    TextFit(dl, F_Title, ImVec2(p.x + pad, p.y + 15 * S), C_TEXT, big, w - mw - 90 * S);
    TextFit(dl, F_Small, ImVec2(p.x + pad, p.y + 44 * S), C_DIM, sub, w - mw - 90 * S);
    Text(dl, F_Title, ImVec2(b.x - pad - mw, p.y + 15 * S), C_TEXT, money);
    DrawIcon(dl, IC_COIN, ImVec2(b.x - pad - mw - 18 * S, p.y + 26 * S), 9 * S, A(Accent()));
    Text(dl, F_Small, ImVec2(b.x - pad - TextSize(F_Small, "монет").x, p.y + 44 * S), C_DIM, "монет");
    ImGui::SetCursorScreenPos(ImVec2(p.x, b.y));
    ImGui::Dummy(ImVec2(w, RowGap()));

    // ---- switches
    SectionLabel("БЫСТРЫЕ ФУНКЦИИ");
    const int cols = 3, count = (int)std::size(kHome);
    ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * (cols - 1)) / cols, 44 * S);
    int on = 0;
    for (int i = 0; i < count; ++i) {
        const HomeSwitch& h = kHome[i];
        bool& v = c.*h.flag;
        ImVec2 a(g.x + (i % cols) * (cell.x + gap), g.y + (i / cols) * (cell.y + gap)), e(a.x + cell.x, a.y + cell.y);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(h.id);
        if (ImGui::InvisibleButton("##home", cell)) { v = !v; if (v && h.other) c.*h.other = false; ConfigMarkDirty(); }
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f), k = Anim(ImGui::GetID("on"), v ? 1.f : 0.f, 14.f);
        ImGui::PopID();
        dl->AddRectFilled(a, e, A(LerpCol(CardCol(hv), AccentMix(0.f), k * 0.22f)), CardR(-1));
        dl->AddRect(a, e, A(LerpCol(LerpCol(Edge(), Accent(0.4f), hv), Accent(0.85f), k)), CardR(-1));
        dl->AddCircleFilled(ImVec2(a.x + 16 * S, a.y + cell.y * 0.5f), 4 * S, A(LerpCol(WithAlpha(C_DIM, 0.5f), Accent(), k)), 14);
        TextFit(dl, F_Semi, ImVec2(a.x + 28 * S, a.y + (cell.y - F_Semi->FontSize) * 0.5f), LerpCol(C_DIM, C_TEXT, 0.5f + 0.5f * k), h.name, cell.x - 36 * S);
        on += v;
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (count + cols - 1) / cols * (cell.y + gap)));
    ImGui::Dummy(ImVec2(w, 0));
    if (on) {
        std::string t = "Выключить всё  ·  " + std::to_string(on);
        if (Button("homeoff", t.c_str(), ImVec2(200 * S, 36 * S), false, F_Body)) { for (auto& h : kHome) c.*h.flag = false; ConfigMarkDirty(); }
        ImGui::Dummy(ImVec2(w, 2 * S));
    }

    // ---- where to go
    SectionLabel("РАЗДЕЛЫ");
    g = ImGui::GetCursorScreenPos();
    int n = 0;
    for (int i : TabList()) {
        if (i == kTabHome) continue;
        ImVec2 a(g.x + (n % cols) * (cell.x + gap), g.y + (n / cols) * (cell.y + gap)), e(a.x + cell.x, a.y + cell.y);
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID(100 + i);
        if (ImGui::InvisibleButton("##go", cell)) { c.tab = i; ConfigMarkDirty(); }
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        ImGui::PopID();
        dl->AddRectFilled(a, e, A(CardCol(hv)), CardR(-1));
        dl->AddRect(a, e, A(LerpCol(Edge(), Accent(0.45f), hv)), CardR(-1));
        DrawIcon(dl, kTabs[i].icon, ImVec2(a.x + 20 * S, a.y + cell.y * 0.5f), 8 * S, A(LerpCol(C_DIM, Accent(), hv)));
        TextFit(dl, F_Semi, ImVec2(a.x + 38 * S, a.y + (cell.y - F_Semi->FontSize) * 0.5f), C_TEXT, kTabs[i].name, cell.x - 46 * S);
        ++n;
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (n + cols - 1) / cols * (cell.y + gap)));
    ImGui::Dummy(ImVec2(w, 0));

    // ---- what is chosen
    SectionLabel("СЕЙЧАС ВЫБРАНО");
    p = ImGui::GetCursorScreenPos();
    float h = 4 * 34 * S + 12 * S;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(CardCol()), CardR(1));
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(Edge()), CardR(1));
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 8 * S));
    InfoRow("Автоматика", !c.autoOn ? "выключена" : c.autoRules.empty() ? "нет правил" : ("правил: " + std::to_string(world::RulesParse(c.autoRules).size())).c_str());
    InfoRow("Тема", c.theme.empty() ? "своя" : c.theme.c_str());
    InfoRow("Конфиг", c.profile.empty() ? "без имени" : c.profile.c_str());
    InfoRow("Версия", "ZenClient " ZEN_VERSION);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
    ImGui::Dummy(ImVec2(w, RowGap()));
    Note("Новое в 3.0: карта, перемотка, автоматика, поиск предметов, маршруты, тренировка, оверлей, блюр и свой водяной знак. Вкладки собраны в группы, а лаунчер настраивается кнопкой с ползунками.");
}
