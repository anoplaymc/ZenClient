// ZenClient - PvP mode: the tab of the menu and everything drawn over the fight.
// Included from ui.cpp inside its anonymous namespace.

const char* const kPvpLevels[] = {"Лёгкий", "Нормальный", "Сложный", "Extreme", "Impossible", "Hollow"};

void TabPvp() {
    Config& c = g_cfg;
    bool on, inGame, inMenu;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); on = g_snap.pvp.on; inGame = g_snap.inGame; inMenu = g_snap.inMainMenu; }
    SectionLabel("ДУЭЛЬ С ДЕДОМ");
    Note("Вы и Дед в доме, у обоих дробовики. Других врагов нет. Убили Деда — очко вам, он убил вас — очко ему. "
         "Дробовик выдаётся сам, патроны бесконечные: он перезаряжается, когда вы не стреляете. Ваши обычные настройки игры не меняются.");
    float w = ImGui::GetContentRegionAvail().x, bw = on ? (w - 8 * S) * 0.5f : w;
    ImVec2 p = ImGui::GetCursorScreenPos();
    if (Button("pvpgo", on ? "Начать заново" : "Начать дуэль", ImVec2(bw, 46 * S), true, F_Semi)) {
        if (inGame || inMenu) { ActionPvp(true); UiSetMenuOpen(false); }
        else Toast("Подождите, пока игра загрузится", TK_Warning, TC_Game);
    }
    if (on) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + bw + 8 * S, p.y));
        if (Button("pvpquit", "Выйти из режима", ImVec2(bw, 46 * S), false, F_Semi)) { ActionPvp(false); UiSetMenuOpen(false); }
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 46 * S));
    ImGui::Dummy(ImVec2(w, 8 * S));
    if (inGame && !on) Note("Сейчас идёт обычный забег: он закончится, когда начнётся дуэль.");
    if (c.god) Note("Включён God Mode: Дед не сможет вас ранить.", true);
    if (c.invisible) Note("Включена невидимость: Дед вас не замечает и не ищет.", true);
    if (c.freezeEnemies) Note("Включена заморозка врагов: Дед стоит на месте.", true);
    SectionLabel("ДЕД");
    ChoiceRow("plv", "Уровень", &c.pvpLevel, kPvpLevels, 6);
    SliderRow("phh", "Здоровье деда", &c.pvpHpHis, 20.f, 1000.f, "%.0f");
    SliderRow("pdh", "Урон деда", &c.pvpDmgHis, 5.f, 200.f, "%.0f");
    SliderRow("prs", "Возвращается через", &c.pvpRespawn, 1.f, 30.f, "%.0f с");
    ToggleRow("phu", "Сам ищет вас", "Идёт туда, где вы находитесь, и на звук выстрела. Выключите, чтобы он просто ходил по дому", &c.pvpHunt);
    ToggleRow("pgr", "Хватает вблизи", "Подошёл вплотную — раунд сразу за ним, как в обычной игре", &c.pvpGrab);
    SectionLabel("ВЫ");
    SliderRow("phm", "Ваше здоровье", &c.pvpHpMine, 20.f, 500.f, "%.0f");
    SliderRow("pdm", "Урон вашего дробовика", &c.pvpDmgMine, 5.f, 300.f, "%.0f");
    ToggleRow("phe", "Лечение за раунд", "Победа в раунде полностью восстанавливает здоровье", &c.pvpHeal);
    SectionLabel("МАТЧ");
    IntSliderRow("prn", "Побед до конца матча", &c.pvpRounds, 1, 20);
    ToggleRow("pfx", "Эффекты попаданий", "Красные края экрана, когда попали в вас, и отметка, когда попали вы", &c.pvpFx);
    Note("Урон вашего дробовика полный до 5 метров и падает до 40 % на 20 метрах.");
}

// ------------------------------------------------------------------ over the game
void HealthBar(ImDrawList* dl, ImVec2 a, ImVec2 b, float t, float ghost, ImU32 col, bool fromRight) {
    float r = (b.y - a.y) * 0.5f, w = b.x - a.x;
    dl->AddRectFilled(a, b, A(RGBA(10, 11, 15, 0.75f)), r);
    auto part = [&](float k, ImU32 c) {
        k = std::clamp(k, 0.f, 1.f);
        if (k * w < 1.f) return;
        dl->PushClipRect(fromRight ? ImVec2(b.x - w * k, a.y) : a, fromRight ? b : ImVec2(a.x + w * k, b.y), true);
        dl->AddRectFilled(a, b, A(c), r);
        dl->PopClipRect();
    };
    part(ghost, RGBA(255, 255, 255, 0.35f));
    part(t, col);
    dl->AddRect(a, b, A(RGBA(255, 255, 255, 0.14f)), r);
}

void DrawPvp(ImDrawList* dl, ImVec2 disp) {
    PvpSnap s;
    bool pause;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); s = g_snap.pvp; pause = g_snap.inPause; }
    static float vis = 0.f, hurtT = 0.f, hitT = 0.f, endT = 0.f;
    static int hits = 0, hurts = 0;
    if (s.hurts > hurts) hurtT = 1.f;
    if (s.hits > hits) hitT = 1.f;
    hits = s.hits; hurts = s.hurts;
    hurtT = std::max(0.f, hurtT - g_dt * 1.6f); hitT = std::max(0.f, hitT - g_dt * 3.5f);
    vis = Approach(vis, s.fight && !pause && !g_cfg.cleanScreen ? 1.f : 0.f, 10.f);
    endT = Approach(endT, s.fight && s.over ? 1.f : 0.f, 7.f);
    if (vis <= 0.002f) return;
    float sa = g_alpha;
    g_alpha = EaseOut(vis);
    const ImU32 red = RGBA(255, 84, 92);

    // ---- red edges
    float low = !s.dead && s.hp > 0 && s.hp < s.hpMax * 0.35f ? 0.16f + 0.08f * std::sin(g_time * 5.f) : 0.f;
    float edge = g_cfg.pvpFx ? std::max(hurtT * 0.38f, low) : 0.f;
    if (edge > 0.01f) {
        float m = std::min(disp.x, disp.y) * 0.22f;
        ImU32 c = A(RGBA(210, 12, 24, edge)), n = A(RGBA(210, 12, 24, 0.f));
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(disp.x, m), c, c, n, n);
        dl->AddRectFilledMultiColor(ImVec2(0, disp.y - m), disp, n, n, c, c);
        dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(m, disp.y), c, n, n, c);
        dl->AddRectFilledMultiColor(ImVec2(disp.x - m, 0), disp, n, c, c, n);
    }
    // ---- hit mark
    if (g_cfg.pvpFx && hitT > 0.01f) {
        ImVec2 c(disp.x * 0.5f, disp.y * 0.5f);
        float r0 = (7 + 5 * (1 - hitT)) * S, r1 = r0 + 9 * S;
        for (int i = 0; i < 4; ++i) {
            float x = i & 1 ? 1.f : -1.f, y = i & 2 ? 1.f : -1.f;
            dl->AddLine(ImVec2(c.x + x * r0, c.y + y * r0), ImVec2(c.x + x * r1, c.y + y * r1), A(RGBA(255, 255, 255, hitT)), 2.4f * S);
        }
    }
    // ---- health and score
    float cardH = 58 * S, barW = std::min(230 * S, disp.x * 0.24f), mid = 128 * S;
    float y = TakeEdge(0, cardH, disp.y);
    float cx = disp.x * 0.5f;
    ImVec2 a(cx - mid * 0.5f - barW - 16 * S, y), b(cx + mid * 0.5f + barW + 16 * S, y + cardH);
    Shadow(dl, a, b, 16 * S, 10 * S, 0.5f);
    dl->AddRectFilled(a, b, A(Col3(g_cfg.wmBgCol, 0.82f)), 16 * S);
    dl->AddRect(a, b, A(RGBA(255, 255, 255, 0.08f)), 16 * S);
    float mk = s.hpMax > 0 ? s.hp / s.hpMax : 0.f, fk = s.foeMax > 0 ? s.foe / s.foeMax : 0.f;
    float by = y + 31 * S, bh = 14 * S;
    ImU32 mine = LerpCol(red, Accent(), std::clamp(mk * 1.4f - 0.2f, 0.f, 1.f));
    HealthBar(dl, ImVec2(a.x + 16 * S, by), ImVec2(a.x + 16 * S + barW, by + bh), Anim("##pvphp", mk, 16.f), Anim("##pvphpg", mk, 3.f), mine, false);
    HealthBar(dl, ImVec2(b.x - 16 * S - barW, by), ImVec2(b.x - 16 * S, by + bh), Anim("##pvpfo", fk, 16.f), Anim("##pvpfog", fk, 3.f), red, true);
    char t[64];
    Text(dl, F_Semi, ImVec2(a.x + 18 * S, y + 9 * S), C_TEXT, "Вы");
    snprintf(t, sizeof t, "%.0f", std::ceil(std::max(0.f, s.hp)));
    Text(dl, F_Small, ImVec2(a.x + 16 * S + barW - TextSize(F_Small, t).x, y + 11 * S), C_DIM, t);
    Text(dl, F_Semi, ImVec2(b.x - 18 * S - TextSize(F_Semi, "Дед").x, y + 9 * S), C_TEXT, "Дед");
    if (s.respawn > 0) snprintf(t, sizeof t, "вернётся через %.0f с", std::ceil(s.respawn)); else snprintf(t, sizeof t, "%.0f", std::ceil(std::max(0.f, s.foe)));
    Text(dl, F_Small, ImVec2(b.x - 16 * S - barW, y + 11 * S), C_DIM, t);
    snprintf(t, sizeof t, "%d : %d", s.mine, s.his);
    Text(dl, F_Big, ImVec2(cx - TextSize(F_Big, t).x * 0.5f, y + 5 * S), C_TEXT, t);
    snprintf(t, sizeof t, "до %d", s.need);
    Text(dl, F_Small, ImVec2(cx - TextSize(F_Small, t).x * 0.5f, y + 38 * S), C_FAINT, t);

    // ---- shells in the gun
    if (!s.dead && !s.over)
        for (int i = 0; i < 2; ++i) {
            float k = Anim(ImHashStr("##pvpsh") + i, i < s.ammo ? 1.f : 0.f, 14.f);
            ImVec2 p(cx + (i ? 4 : -18) * S, disp.y - g_edge[4] - 54 * S + (1 - k) * 4 * S);
            dl->AddRectFilled(p, ImVec2(p.x + 14 * S, p.y + 34 * S), A(RGBA(10, 11, 15, 0.6f)), 3 * S);
            if (k > 0.01f) {
                dl->AddRectFilled(p, ImVec2(p.x + 14 * S, p.y + 25 * S), A(RGBA(196, 40, 44, k)), 3 * S, ImDrawFlags_RoundCornersTop);
                dl->AddRectFilled(ImVec2(p.x + 3 * S, p.y + 2 * S), ImVec2(p.x + 5.5f * S, p.y + 24 * S), A(RGBA(255, 255, 255, 0.25f * k)), 1 * S);
                dl->AddRectFilled(ImVec2(p.x - 1 * S, p.y + 25 * S), ImVec2(p.x + 15 * S, p.y + 34 * S), A(RGBA(226, 176, 72, k)), 2 * S);
            }
            dl->AddRect(p, ImVec2(p.x + 14 * S, p.y + 34 * S), A(RGBA(255, 255, 255, 0.18f)), 3 * S);
        }

    // ---- "round won"
    if (!s.msg.empty() && !s.over) {
        float k = std::min(1.f, s.msgT / 0.5f) * std::min(1.f, (2.6f - s.msgT) / 0.2f + 0.05f);
        ImVec2 ts = TextSize(F_Huge, s.msg.c_str());
        ImVec2 p(cx - ts.x * 0.5f, disp.y * 0.24f);
        Text(dl, F_Huge, ImVec2(p.x + 2 * S, p.y + 3 * S), RGBA(0, 0, 0, 0.55f * k), s.msg.c_str());
        Text(dl, F_Huge, p, RGBA(255, 255, 255, k), s.msg.c_str());
    }
    // ---- the end
    if (endT > 0.01f) {
        float sb = g_alpha;
        g_alpha *= endT;
        dl->AddRectFilled(ImVec2(0, 0), disp, A(RGBA(0, 0, 0, 0.45f)));
        ImVec2 size(460 * S, 250 * S), q(cx - size.x * 0.5f, disp.y * 0.5f - size.y * 0.5f + (1 - endT) * 20 * S), r(q.x + size.x, q.y + size.y);
        ImU32 mark = s.won ? Accent() : red;
        Shadow(dl, q, r, 22 * S, 22 * S, 0.8f);
        dl->AddRectFilled(q, r, A(Col3(g_cfg.menuBg, 0.97f)), 22 * S);
        dl->AddRect(q, r, A(WithAlpha(mark, 0.5f)), 22 * S, 0, 1.5f * S);
        const char* title = s.won ? "Победа" : "Поражение";
        Text(dl, F_Huge, ImVec2(cx - TextSize(F_Huge, title).x * 0.5f, q.y + 24 * S), mark, title);
        snprintf(t, sizeof t, "Счёт %d : %d", s.mine, s.his);
        Text(dl, F_Title, ImVec2(cx - TextSize(F_Title, t).x * 0.5f, q.y + 104 * S), C_TEXT, t);
        auto key = [&](float yy, const char* k, const char* what) {
            float kw = TextSize(F_Semi, k).x + 24 * S, ww = kw + 12 * S + TextSize(F_Body, what).x, x = cx - ww * 0.5f;
            dl->AddRectFilled(ImVec2(x, yy), ImVec2(x + kw, yy + 30 * S), A(RGBA(255, 255, 255, 0.10f)), 8 * S);
            Text(dl, F_Semi, ImVec2(x + 12 * S, yy + (30 * S - F_Semi->FontSize) * 0.5f), C_TEXT, k);
            Text(dl, F_Body, ImVec2(x + kw + 12 * S, yy + (30 * S - F_Body->FontSize) * 0.5f), C_DIM, what);
        };
        key(q.y + 152 * S, "Enter", "ещё один матч");
        key(q.y + 192 * S, "Backspace", "в главное меню");
        g_alpha = sb;
    }
    g_alpha = sa;
}
