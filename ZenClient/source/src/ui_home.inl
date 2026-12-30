// ZenClient - the first tab: what is going on, the way to a friend, the most used switches and the other tabs.
// Included from ui.cpp inside its anonymous namespace.

struct HomeSwitch { const char* id; const char* name; bool Config::*flag; bool Config::*other; };      // other: cannot be on together
const HomeSwitch kHome[] = {
    {"god", "God Mode", &Config::god, nullptr}, {"inv", "Невидимость", &Config::invisible, nullptr}, {"frz", "Заморозка врагов", &Config::freezeEnemies, nullptr},
    {"fly", "Полёт", &Config::fly, &Config::noclip}, {"nc", "Noclip", &Config::noclip, &Config::fly}, {"spd", "Ускорение", &Config::speed, nullptr},
    {"fb", "Full Bright", &Config::fullBright, nullptr}, {"hb", "Хитбоксы", &Config::hitboxes, nullptr}, {"tsc", "Скорость времени", &Config::timeOn, nullptr},
};
int g_homePage = 0;                   // 0 the quick things, 1 how this tab looks

// A cell of a grid that is switched on and off.
bool HomeChip(const char* id, const char* name, bool on, ImVec2 a, ImVec2 cell) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 e(a.x + cell.x, a.y + cell.y);
    ImGui::SetCursorScreenPos(a);
    ImGui::PushID(id);
    const bool hit = ImGui::InvisibleButton("##home", cell);
    float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f), k = Anim(ImGui::GetID("on"), on ? 1.f : 0.f, 14.f);
    ImGui::PopID();
    dl->AddRectFilled(a, e, A(LerpCol(CardCol(hv), AccentMix(0.f), k * 0.22f)), CardR(-1));
    dl->AddRect(a, e, A(LerpCol(LerpCol(Edge(), Accent(0.4f), hv), Accent(0.85f), k)), CardR(-1));
    dl->AddCircleFilled(ImVec2(a.x + 16 * S, a.y + cell.y * 0.5f), 4 * S, A(LerpCol(WithAlpha(C_DIM, 0.5f), Accent(), k)), 14);
    TextFit(dl, F_Semi, ImVec2(a.x + 28 * S, a.y + (cell.y - F_Semi->FontSize) * 0.5f), LerpCol(C_DIM, C_TEXT, 0.5f + 0.5f * k), name, cell.x - 36 * S);
    return hit;
}

void HomeStatus() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, pad = 16 * S, h = 54 * S;
    bool inGame, inMenu; int day, dayMax; float coins; PvpSnap pvp;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame; inMenu = g_snap.inMainMenu; day = g_snap.day; dayMax = g_snap.dayMax; coins = g_snap.coins; pvp = g_snap.pvp; }
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    Card(dl, p, b, 0.f, inGame, 11.f);
    std::string big = inGame ? "Идёт забег" : inMenu ? "Главное меню" : "Игра загружается", sub;
    if (inGame && pvp.on) sub = std::string("Режим: ") + kGameModes[std::clamp(pvp.mode, 0, GM_Count - 1)].name;
    else if (inGame && day > 0) sub = "День " + std::to_string(day) + (dayMax > 0 ? " из " + std::to_string(dayMax) : "");
    else sub = std::string("Меню открывает ") + MenuKeyName();
    float x = b.x - pad;
    auto sum = [&](Icon ic, const std::string& n, const std::string& what) {
        const float tw = std::max(TextSize(F_Semi, n.c_str()).x + 22 * S, TextSize(F_Small, what.c_str()).x);
        Text(dl, F_Semi, ImVec2(x - TextSize(F_Semi, n.c_str()).x, p.y + 9 * S), C_TEXT, n.c_str());
        DrawIcon(dl, ic, ImVec2(x - TextSize(F_Semi, n.c_str()).x - 14 * S, p.y + 9 * S + F_Semi->FontSize * 0.5f), 7 * S, A(Accent()));
        Text(dl, F_Small, ImVec2(x - TextSize(F_Small, what.c_str()).x, p.y + 31 * S), C_DIM, what.c_str());
        x -= tw + 22 * S;
    };
    sum(IC_COIN, std::to_string((long long)coins), "монеты");
    TextFit(dl, F_Semi, ImVec2(p.x + pad, p.y + 9 * S), C_TEXT, big, x - p.x - pad);
    TextFit(dl, F_Small, ImVec2(p.x + pad, p.y + 31 * S), C_DIM, sub, x - p.x - pad);
    ImGui::Dummy(ImVec2(w, h + RowGap()));
}

void HomeQuick() {
    Config& c = g_cfg;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    const int cols = 3; const ImVec2 cell((w - gap * (cols - 1)) / cols, 44 * S);
    auto at = [&](ImVec2 g, int n) { return ImVec2(g.x + (n % cols) * (cell.x + gap), g.y + (n / cols) * (cell.y + gap)); };
    auto end = [&](ImVec2 g, int n) { ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (n + cols - 1) / cols * (cell.y + gap))); ImGui::Dummy(ImVec2(w, 0)); };

    auto switches = [&] {
        int n = 0, on = 0; for (int i = 0; i < (int)std::size(kHome); ++i) { n += !(c.homeHide >> i & 1); on += c.*kHome[i].flag; }
        if (!c.homeQuick || (!n && !on)) return;
        SectionLabel("БЫСТРЫЕ ФУНКЦИИ");
        const ImVec2 g = ImGui::GetCursorScreenPos(); n = 0;
        for (int i = 0; i < (int)std::size(kHome); ++i) {
            const HomeSwitch& h = kHome[i]; bool& v = c.*h.flag;
            if (c.homeHide >> i & 1) continue;
            if (HomeChip(h.id, h.name, v, at(g, n++), cell)) { v = !v; if (v && h.other) c.*h.other = false; ConfigMarkDirty(); }
        }
        end(g, n);
        if (on) {
            std::string t = "Выключить всё  ·  " + std::to_string(on);
            if (Button("homeoff", t.c_str(), ImVec2(200 * S, 36 * S), false, F_Body)) { for (auto& h : kHome) c.*h.flag = false; ConfigMarkDirty(); }
            ImGui::Dummy(ImVec2(w, 2 * S));
        }
    };
    auto tabs = [&] {
        if (!c.homeTabs) return;
        SectionLabel("РАЗДЕЛЫ");
        const ImVec2 g = ImGui::GetCursorScreenPos(); int n = 0;
        for (int i : TabList()) {
            if (i == kTabHome) continue;
            const ImVec2 a = at(g, n++), e(a.x + cell.x, a.y + cell.y);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(100 + i);
            if (ImGui::InvisibleButton("##go", cell)) { c.tab = i; ConfigMarkDirty(); }
            float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
            ImGui::PopID();
            dl->AddRectFilled(a, e, A(CardCol(hv)), CardR(-1));
            dl->AddRect(a, e, A(LerpCol(Edge(), Accent(0.45f), hv)), CardR(-1));
            DrawIcon(dl, kTabs[i].icon, ImVec2(a.x + 20 * S, a.y + cell.y * 0.5f), 8 * S, A(LerpCol(C_DIM, Accent(), hv)));
            TextFit(dl, F_Semi, ImVec2(a.x + 38 * S, a.y + (cell.y - F_Semi->FontSize) * 0.5f), C_TEXT, kTabs[i].name, cell.x - 46 * S);
        }
        end(g, n);
    };
    if (c.homeFirst) { tabs(); switches(); } else { switches(); tabs(); }

    if (c.homeInfo) {
        SectionLabel("СЕЙЧАС ВЫБРАНО");
        ImVec2 p = ImGui::GetCursorScreenPos();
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
    }
    Note("Новое в 3.1: вкладка «Друзья». Соберите комнату в Steam и пройдите дом вместе: общие двери, замки, предметы и враги.");
}

void HomeLook() {
    Config& c = g_cfg;
    SectionLabel("ГЛАВНАЯ");
    ToggleRow("hmq", "Быстрые функции", nullptr, &c.homeQuick);
    ToggleRow("hmt", "Разделы", "Кнопки всех вкладок", &c.homeTabs);
    ToggleRow("hmi", "Что сейчас выбрано", "Автоматика, тема, конфиг и версия", &c.homeInfo);
    if (c.homeQuick && c.homeTabs) { int v = c.homeFirst; if (SegRow("hmf", "Что выше", &v, {"Быстрые функции", "Разделы"})) c.homeFirst = v; }
    if (c.homeQuick) {
        SectionLabel("КАКИЕ ФУНКЦИИ ПОКАЗЫВАТЬ");
        const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S; const ImVec2 g = ImGui::GetCursorScreenPos(), cell((w - gap * 2) / 3, 44 * S);
        for (int i = 0; i < (int)std::size(kHome); ++i) if (HomeChip((std::string("sh_") + kHome[i].id).c_str(), kHome[i].name, !(c.homeHide >> i & 1), ImVec2(g.x + (i % 3) * (cell.x + gap), g.y + (i / 3) * (cell.y + gap)), cell)) { c.homeHide ^= 1 << i; ConfigMarkDirty(); }
        ImGui::SetCursorScreenPos(g); ImGui::Dummy(ImVec2(w, ((int)std::size(kHome) + 2) / 3 * (cell.y + gap)));
    }
}

void TabHome() {
    HomeStatus();
    HomeFriends();
    SegRow("hmpg", nullptr, &g_homePage, {"Быстрое", "Вид"});
    if (g_homePage) HomeLook(); else HomeQuick();
}
