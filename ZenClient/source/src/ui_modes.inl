// ZenClient - the tab with the game modes: a card that is leafed through and the settings of the chosen mode.
// Included from ui.cpp inside its anonymous namespace.

const char* const kPvpLevels[] = {"Лёгкий", "Нормальный", "Сложный", "Extreme", "Impossible", "Hollow"};

std::string ClockText(float s) { char b[24]; snprintf(b, sizeof b, "%d:%02d", (int)s / 60, (int)s % 60); return b; }

std::string ModeRecord(int m) {
    if (m == GM_Waves) return g_cfg.pvpBestWave ? "Рекорд: волна " + std::to_string(g_cfg.pvpBestWave) : "Рекорда пока нет";
    if (m == GM_Time) return g_cfg.pvpBestKills ? "Рекорд, убито: " + std::to_string(g_cfg.pvpBestKills) : "Рекорда пока нет";
    if (m == GM_Survive) return g_cfg.pvpBestTime > 0 ? "Рекорд: " + ClockText(g_cfg.pvpBestTime) : "Рекорда пока нет";
    return "До " + std::to_string(g_cfg.pvpRounds) + (g_cfg.pvpRounds % 10 == 1 && g_cfg.pvpRounds != 11 ? " победы" : " побед");
}

// ------------------------------------------------------------------ the picture
void Figure(ImDrawList* dl, ImVec2 foot, float h, ImU32 col, int hands, float dir) {     // hands: 0 empty, 1 shotgun, 2 bat, 3 cane
    float r = h * 0.17f;
    ImVec2 head(foot.x, foot.y - h + r);
    dl->AddCircleFilled(head, r, col, 24);
    dl->AddRectFilled(ImVec2(foot.x - h * 0.17f, foot.y - h * 0.62f), ImVec2(foot.x + h * 0.17f, foot.y - h * 0.24f), col, h * 0.09f);
    dl->AddRectFilled(ImVec2(foot.x - h * 0.15f, foot.y - h * 0.32f), ImVec2(foot.x - h * 0.02f, foot.y), col, h * 0.04f);
    dl->AddRectFilled(ImVec2(foot.x + h * 0.02f, foot.y - h * 0.32f), ImVec2(foot.x + h * 0.15f, foot.y), col, h * 0.04f);
    ImVec2 g(foot.x + dir * h * 0.12f, foot.y - h * 0.46f);
    if (hands == 1) {
        dl->AddLine(g, ImVec2(g.x + dir * h * 0.52f, g.y - h * 0.05f), col, h * 0.07f);
        dl->AddLine(ImVec2(g.x - dir * h * 0.10f, g.y + h * 0.06f), g, col, h * 0.10f);
    } else if (hands == 2) dl->AddLine(g, ImVec2(g.x + dir * h * 0.26f, g.y - h * 0.40f), col, h * 0.08f);
    else if (hands == 3) dl->AddLine(ImVec2(g.x + dir * h * 0.14f, g.y), ImVec2(g.x + dir * h * 0.16f, foot.y), col, h * 0.045f);
}

void ModeArt(ImDrawList* dl, ImVec2 a, ImVec2 b, int m) {
    const ImU32 me = Accent(), foe = RGBA(255, 84, 92);
    float w = b.x - a.x, y = b.y - 18 * S, h = (b.y - a.y) * 0.62f, cx = (a.x + b.x) * 0.5f, k = std::clamp((w * 0.5f - 68 * S) / (m == GM_Waves ? 0.98f : 0.62f), 60 * S, 150 * S);    // between the buttons
    // the floor and a window of the house
    dl->AddLine(ImVec2(a.x + 16 * S, y), ImVec2(b.x - 16 * S, y), A(RGBA(255, 255, 255, 0.10f)), 1.5f * S);
    ImVec2 q(cx - 17 * S, a.y + 16 * S);
    dl->AddRect(q, ImVec2(q.x + 34 * S, q.y + 40 * S), A(RGBA(255, 255, 255, 0.08f)), 3 * S, 0, 1.5f * S);
    dl->AddLine(ImVec2(cx, q.y), ImVec2(cx, q.y + 40 * S), A(RGBA(255, 255, 255, 0.08f)), 1.5f * S);
    dl->AddLine(ImVec2(q.x, q.y + 20 * S), ImVec2(q.x + 34 * S, q.y + 20 * S), A(RGBA(255, 255, 255, 0.08f)), 1.5f * S);
    float L = cx - k * 0.62f, R = cx + k * 0.62f;
    const bool gun = kGameModes[m].gun;
    if (m == GM_Survive) {
        Figure(dl, ImVec2(R, y), h, A(me), 0, 1);
        Figure(dl, ImVec2(L - 12 * S, y), h, A(foe), 3, 1);
        Figure(dl, ImVec2(L + k * 0.38f, y), h * 0.94f, A(WithAlpha(foe, 0.7f)), 2, 1);
        for (int i = 0; i < 3; ++i) dl->AddLine(ImVec2(R - (26 + i * 4) * S, y - h * (0.3f + i * 0.2f)), ImVec2(R - (40 + i * 4) * S, y - h * (0.3f + i * 0.2f)), A(WithAlpha(me, 0.5f)), 2 * S);
        return;
    }
    Figure(dl, ImVec2(L, y), h, A(me), gun, 1);
    if (m == GM_Waves) for (int i = 3; i-- > 0;) Figure(dl, ImVec2(R - k * 0.18f + i * k * 0.26f, y), h * (1 - i * 0.10f), A(WithAlpha(foe, 1.f - i * 0.32f)), i == 0, -1);
    else Figure(dl, ImVec2(R, y), h, A(m == GM_Fog ? WithAlpha(foe, 0.45f) : foe), 1, -1);
    if (m == GM_Duo) Figure(dl, ImVec2(R - k * 0.42f, y), h * 0.94f, A(WithAlpha(foe, 0.8f)), 2, -1);
    if (m == GM_OneShot) {      // one shell
        ImVec2 p(cx - 6 * S, y - h * 0.55f);
        dl->AddRectFilled(p, ImVec2(p.x + 12 * S, p.y + 22 * S), A(RGBA(196, 40, 44)), 3 * S, ImDrawFlags_RoundCornersTop);
        dl->AddRectFilled(ImVec2(p.x - 1 * S, p.y + 22 * S), ImVec2(p.x + 13 * S, p.y + 30 * S), A(RGBA(226, 176, 72)), 2 * S);
    }
    if (m == GM_Fog) for (int i = 0; i < 5; ++i) {
        float t = g_cfg.animations ? g_time : 0.f, fy = y - (4 + i * 15) * S, d = std::sin(t * 0.5f + i * 1.8f) * 16 * S;
        dl->AddRectFilled(ImVec2(cx - k * 0.5f + d + i * 9 * S, fy - 5 * S), ImVec2(std::min(b.x - 8 * S, cx + k * 1.0f + d), fy + 5 * S), A(RGBA(200, 210, 225, 0.13f)), 5 * S);
    }
    if (m == GM_Time) {
        ImVec2 c(cx, y - h * 0.42f);
        dl->AddCircleFilled(c, 17 * S, A(RGBA(18, 20, 26)), 32);
        dl->AddCircle(c, 17 * S, A(C_TEXT), 32, 2.4f * S);
        float g = (g_cfg.animations ? g_time : 0.7f) * 1.2f;
        dl->AddLine(c, ImVec2(c.x + std::sin(g) * 12 * S, c.y - std::cos(g) * 12 * S), A(me), 2.2f * S);
        dl->AddLine(ImVec2(c.x, c.y - 21 * S), ImVec2(c.x, c.y - 17 * S), A(C_TEXT), 3 * S);
    }
}

// ------------------------------------------------------------------ the card
bool Confirming(const std::string& id); bool ConfirmClick(const std::string& id);
void ModeCard(int& m) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    static float slide = 0.f;           // 1 → 0 after leafing, sign = direction
    auto leaf = [&](int to, float dir) { m = (to + GM_Count) % GM_Count; slide = dir; ConfigMarkDirty(); };
    float w = ImGui::GetContentRegionAvail().x, artH = 118 * S, pad = 16 * S;
    const int shown = m;
    const GameModeDef& d = kGameModes[shown];
    // the tallest description sets the height: the settings below stay in place while leafing
    float textH = 0.f;
    for (int i = 0; i < GM_Count; ++i) textH = std::max(textH, WrappedHeight(F_Small, kGameModes[i].desc, w - pad * 2));
    float h = artH + 48 * S + textH + 34 * S;
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
    Card(dl, p, b, 0.f, true, 14.f);
    dl->AddRectFilled(ImVec2(p.x + 1, p.y + 1), ImVec2(b.x - 1, p.y + artH), A(RGBA(13, 15, 20)), 14 * S, ImDrawFlags_RoundCornersTop);
    dl->AddRectFilledMultiColor(ImVec2(p.x + 14 * S, p.y + 1), ImVec2(b.x - 14 * S, p.y + artH), A(Accent(0.f)), A(Accent(0.f)), A(Accent(0.10f)), A(Accent(0.10f)));
    if (!g_cfg.animations) slide = 0.f;
    slide = Approach(slide, 0.f, 11.f);
    float sa = g_alpha, dx = slide * 46 * S;
    g_alpha *= 1.f - std::min(1.f, std::fabs(slide));
    dl->PushClipRect(p, b, true);
    ModeArt(dl, ImVec2(p.x + dx, p.y), ImVec2(b.x + dx, p.y + artH), shown);
    float y = p.y + artH + 12 * S;
    char n[16]; snprintf(n, sizeof n, "%d / %d", shown + 1, GM_Count);
    TextFit(dl, F_Title, ImVec2(p.x + pad + dx, y), C_TEXT, d.name, w - pad * 2 - 50 * S);
    TextWrapped(dl, F_Small, ImVec2(p.x + pad + dx, y + 30 * S), C_DIM, d.desc, w - pad * 2);
    Text(dl, F_Small, ImVec2(p.x + pad + dx, b.y - 26 * S), Accent(), ModeRecord(shown).c_str());
    dl->PopClipRect();
    g_alpha = sa;
    Text(dl, F_Small, ImVec2(b.x - pad - TextSize(F_Small, n).x, y + 5 * S), C_FAINT, n);
    ImVec2 bs(34 * S, 44 * S);
    ImGui::SetCursorScreenPos(ImVec2(p.x + 10 * S, p.y + (artH - bs.y) * 0.5f));
    if (Button("mdprev", "<", bs, false)) leaf(m - 1, -1.f);
    ImGui::SetCursorScreenPos(ImVec2(b.x - 10 * S - bs.x, p.y + (artH - bs.y) * 0.5f));
    if (Button("mdnext", ">", bs, false)) leaf(m + 1, 1.f);
    for (int i = 0; i < GM_Count; ++i) {
        char id[16]; snprintf(id, sizeof id, "##mdot%d", i);
        ImVec2 c(p.x + w * 0.5f + (i - (GM_Count - 1) * 0.5f) * 15 * S, p.y + artH - 8 * S);
        ImGui::SetCursorScreenPos(ImVec2(c.x - 7 * S, c.y - 8 * S));
        if (ImGui::InvisibleButton(id, ImVec2(14 * S, 16 * S)) && i != m) leaf(i, i > m ? 1.f : -1.f);
        float t = Anim(ImHashStr(id), i == m ? 1.f : ImGui::IsItemHovered() ? 0.5f : 0.f, 14.f);
        dl->AddRectFilled(ImVec2(c.x - (2.5f + 3 * t) * S, c.y - 2.5f * S), ImVec2(c.x + (2.5f + 3 * t) * S, c.y + 2.5f * S), A(LerpCol(RGBA(255, 255, 255, 0.25f), Accent(), t)), 2.5f * S);
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, b.y));
    ImGui::Dummy(ImVec2(w, 6 * S));
}

void TabModes() {
    Config& c = g_cfg;
    bool on, inGame, inMenu;
    int playing;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); on = g_snap.pvp.on; playing = g_snap.pvp.mode; inGame = g_snap.inGame; inMenu = g_snap.inMainMenu; }
    SectionLabel("ВЫБЕРИТЕ РЕЖИМ");
    c.pvpMode = std::clamp(c.pvpMode, 0, GM_Count - 1); ModeCard(c.pvpMode);
    const int m = c.pvpMode;
    const GameModeDef& d = kGameModes[m];
    float w = ImGui::GetContentRegionAvail().x, bw = on ? (w - 8 * S) * 0.5f : w;
    ImVec2 p = ImGui::GetCursorScreenPos();
    if (Button("pvpgo", on && playing == m ? "Начать заново" : "Играть", ImVec2(bw, 46 * S), true, F_Semi)) {
        if (inGame || inMenu) { ActionPvp(true, m); UiSetMenuOpen(false); }
        else Toast("Подождите, пока игра загрузится", TK_Warning, TC_Game);
    }
    if (on) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + bw + 8 * S, p.y));
        if (Button("pvpquit", "Выйти из режима", ImVec2(bw, 46 * S), false, F_Semi)) { ActionPvp(false); UiSetMenuOpen(false); }
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 46 * S));
    ImGui::Dummy(ImVec2(w, 8 * S));
    if (on && playing != m) Note((std::string("Сейчас идёт «") + kGameModes[playing].name + "»: он закончится, когда начнётся другой режим.").c_str());
    if (inGame && !on) Note("Сейчас идёт обычный забег: он закончится, когда начнётся режим.");
    if (c.god) Note("Включён God Mode: враги не смогут вас убить.", true);
    if (c.invisible) Note("Включена невидимость: враги вас не замечают и не ищут.", true);
    if (c.freezeEnemies) Note("Включена заморозка врагов: они стоят на месте.", true);
    if (m == GM_Fog && c.fullBright) Note("Включён Full Bright: он убирает туман.", true);
    if (!d.rounds && (c.god || c.invisible || c.freezeEnemies || c.fly || c.noclip || c.speed || c.timeOn)) Note("С God Mode, невидимостью, заморозкой, полётом, noclip, ускорением или своей скоростью времени рекорд не засчитывается.", true);
    SectionLabel("ВРАГИ");
    ChoiceRow("plv", d.rounds || m == GM_Time ? "Уровень" : "Начальный уровень", &c.pvpLevel, kPvpLevels, 6);
    if (d.health) {
        SliderRow("phh", m == GM_Waves ? "Здоровье в первой волне" : "Здоровье врага", &c.pvpHpHis, 20.f, 1000.f, "%.0f");
        SliderRow("pdh", "Урон дробовика деда", &c.pvpDmgHis, 5.f, 200.f, "%.0f");
    }
    if (d.gun) {
        SliderRow("prs", m == GM_Waves ? "Перерыв между волнами" : "Возвращается через", &c.pvpRespawn, 1.f, 30.f, "%.0f с");
        ToggleRow("phu", "Сами ищут вас", "Идут туда, где вы находитесь, и на звук выстрела. Выключите, чтобы они просто ходили по дому", &c.pvpHunt);
        ToggleRow("pgr", "Дед хватает вблизи", "Подошёл вплотную — вы убиты, как в обычной игре", &c.pvpGrab);
    }
    if (d.health) {
        SectionLabel("ВЫ");
        SliderRow("phm", "Ваше здоровье", &c.pvpHpMine, 20.f, 500.f, "%.0f");
        SliderRow("pdm", "Урон вашего дробовика", &c.pvpDmgMine, 5.f, 300.f, "%.0f");
        ToggleRow("phe", "Лечение за убийство", "Каждое убийство полностью восстанавливает здоровье", &c.pvpHeal);
    }
    if (d.gun) SectionLabel("МАТЧ");
    if (d.rounds) IntSliderRow("prn", "Побед до конца матча", &c.pvpRounds, 1, 20);
    if (d.gun) ToggleRow("pfx", "Эффекты попаданий", "Красные края экрана, когда попали в вас, и отметка, когда попали вы", &c.pvpFx);
    Note(d.gun && !d.health ? "Дробовик выдаётся сам и перезаряжается, когда вы не стреляете. Ваши обычные настройки игры не меняются."
       : d.gun ? "Дробовик выдаётся сам и перезаряжается, когда вы не стреляете. Полный урон до 5 метров, на 20 метрах — 40 %. Ваши обычные настройки игры не меняются."
               : "Ваши обычные настройки игры не меняются.");
}
