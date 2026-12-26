// ZenClient - game modes: everything drawn over the fight.
// Included from ui.cpp inside its anonymous namespace.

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
    const GameModeDef& def = kGameModes[std::clamp(s.mode, 0, GM_Count - 1)];

    // ---- red edges
    float low = def.health && !s.dead && s.hp > 0 && s.hp < s.hpMax * 0.35f ? 0.16f + 0.08f * std::sin(g_time * 5.f) : 0.f;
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
    char t[96];
    std::string big, sub;
    const PvpFoe& gp = s.foe[1];
    if (def.rounds) { big = std::to_string(s.mine) + " : " + std::to_string(s.his); sub = "до " + std::to_string(s.need); }
    else if (s.mode == GM_Waves) { big = "Волна " + std::to_string(s.wave); sub = "жизни: " + std::to_string(s.lives); }
    else if (s.mode == GM_Time) { big = ClockText(std::ceil(s.clock)); sub = "убито: " + std::to_string(s.mine); }
    else { big = ClockText(s.clock); sub = s.hidden && !s.over ? "в укрытии время не идёт" : ModeRecord(s.mode); }
    if (!def.health && gp.respawn > 0) { snprintf(t, sizeof t, "Дед вернётся через %.0f с", std::ceil(gp.respawn)); sub = t; }
    const bool two = def.health && s.foe[0].on;
    float cardH = (two ? 98 : 58) * S, barW = std::min(230 * S, disp.x * 0.24f), mid = std::max(128 * S, std::max(TextSize(F_Big, big.c_str()).x, TextSize(F_Small, sub.c_str()).x) + 28 * S);
    float y = TakeEdge(0, cardH, disp.y);
    float cx = disp.x * 0.5f, side = def.health ? barW + 16 * S : 0.f;
    ImVec2 a(cx - mid * 0.5f - side, y), b(cx + mid * 0.5f + side, y + cardH);
    Shadow(dl, a, b, 16 * S, 10 * S, 0.5f);
    dl->AddRectFilled(a, b, A(Col3(g_cfg.wmBgCol, 0.82f)), 16 * S);
    dl->AddRect(a, b, A(RGBA(255, 255, 255, 0.08f)), 16 * S);
    if (def.health) {
        float mk = s.hpMax > 0 ? s.hp / s.hpMax : 0.f, by = y + 31 * S, bh = 14 * S;
        ImU32 mine = LerpCol(red, Accent(), std::clamp(mk * 1.4f - 0.2f, 0.f, 1.f));
        HealthBar(dl, ImVec2(a.x + 16 * S, by), ImVec2(a.x + 16 * S + barW, by + bh), Anim("##pvphp", mk, 16.f), Anim("##pvphpg", mk, 3.f), mine, false);
        Text(dl, F_Semi, ImVec2(a.x + 18 * S, y + 9 * S), C_TEXT, "Вы");
        snprintf(t, sizeof t, "%.0f", std::ceil(std::max(0.f, s.hp)));
        Text(dl, F_Small, ImVec2(a.x + 16 * S + barW - TextSize(F_Small, t).x, y + 11 * S), C_DIM, t);
        for (int i = 0; i < (two ? 2 : 1); ++i) {
            const PvpFoe& f = s.foe[i ? 0 : 1];
            const char* who = i ? "Гренни" : "Дед";
            float fk = f.hpMax > 0 ? f.hp / f.hpMax : 0.f, oy = i * 39 * S;
            HealthBar(dl, ImVec2(b.x - 16 * S - barW, by + oy), ImVec2(b.x - 16 * S, by + oy + bh), Anim(ImHashStr("##pvpfo") + i, fk, 16.f), Anim(ImHashStr("##pvpfog") + i, fk, 3.f), red, true);
            Text(dl, F_Semi, ImVec2(b.x - 18 * S - TextSize(F_Semi, who).x, y + 9 * S + oy), C_TEXT, who);
            if (f.respawn > 0) snprintf(t, sizeof t, "вернётся через %.0f с", std::ceil(f.respawn)); else snprintf(t, sizeof t, "%.0f", std::ceil(std::max(0.f, f.hp)));
            Text(dl, F_Small, ImVec2(b.x - 16 * S - barW, y + 11 * S + oy), C_DIM, t);
        }
    }
    Text(dl, F_Big, ImVec2(cx - TextSize(F_Big, big.c_str()).x * 0.5f, y + 5 * S), C_TEXT, big.c_str());
    Text(dl, F_Small, ImVec2(cx - TextSize(F_Small, sub.c_str()).x * 0.5f, y + 38 * S), C_FAINT, sub.c_str());

    // ---- shells in the gun
    if (def.gun && !s.dead && !s.over)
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
        const char* title = def.rounds ? (s.won ? "Победа" : "Поражение") : s.mode == GM_Time ? "Время вышло" : "Игра окончена";
        Text(dl, F_Huge, ImVec2(cx - TextSize(F_Huge, title).x * 0.5f, q.y + 24 * S), mark, title);
        if (def.rounds) snprintf(t, sizeof t, "Счёт %d : %d", s.mine, s.his);
        else if (s.mode == GM_Waves) snprintf(t, sizeof t, "Волна %d, убито врагов: %d", s.wave, s.mine);
        else if (s.mode == GM_Time) snprintf(t, sizeof t, "Убито: %d, ваших смертей: %d", s.mine, s.his);
        else snprintf(t, sizeof t, "Вы продержались %s", ClockText(s.clock).c_str());
        Text(dl, F_Title, ImVec2(cx - TextSize(F_Title, t).x * 0.5f, q.y + 96 * S), C_TEXT, t);
        if (!def.rounds) {
            std::string rec = s.record ? "Новый рекорд!" : s.cheated ? "Рекорд не засчитан: были включены функции клиента" : ModeRecord(s.mode);
            Text(dl, F_Small, ImVec2(cx - TextSize(F_Small, rec.c_str()).x * 0.5f, q.y + 126 * S), s.record ? Accent() : C_DIM, rec.c_str());
        }
        auto key = [&](float yy, const char* k, const char* what) {
            float kw = TextSize(F_Semi, k).x + 24 * S, ww = kw + 12 * S + TextSize(F_Body, what).x, x = cx - ww * 0.5f;
            dl->AddRectFilled(ImVec2(x, yy), ImVec2(x + kw, yy + 30 * S), A(RGBA(255, 255, 255, 0.10f)), 8 * S);
            Text(dl, F_Semi, ImVec2(x + 12 * S, yy + (30 * S - F_Semi->FontSize) * 0.5f), C_TEXT, k);
            Text(dl, F_Body, ImVec2(x + kw + 12 * S, yy + (30 * S - F_Body->FontSize) * 0.5f), C_DIM, what);
        };
        key(q.y + 152 * S, "Enter", "ещё раз");
        key(q.y + 192 * S, "Backspace", "в главное меню");
        g_alpha = sb;
    }
    g_alpha = sa;
}
