// ZenClient - the timer widget, its settings and the page of records ("Студия HUD").
// Included from ui.cpp inside its anonymous namespace, after ui_hud.inl. The logic is in timer.hpp, the game side in features_timer.inl.

struct TimerView {
    bool live = false, done = false, dirty = false, record = false, hasBase = false; float time = 0; int exit = -1, diff = 0, rev = 0;
    std::vector<tmr::Split> s; tmr::Run base; std::vector<tmr::Run> best;
} g_tm;
int g_recSel = -1;

void TimerRead() {
    TimerView& v = g_tm; std::lock_guard<std::mutex> lk(tmr::g_timer.m); const auto& s = tmr::g_timer;
    v.live = s.live; v.done = s.done; v.dirty = s.dirty; v.record = s.record; v.hasBase = s.hasBase; v.time = s.time; v.exit = s.exit; v.diff = s.diff; v.s = s.s; if (s.hasBase) v.base = s.base;
    if (v.rev != s.bestRev) { v.rev = s.bestRev; v.best = s.best; }
}
// Something to look at while it is being set up and no run is going on.
void TimerSample() {
    TimerView& v = g_tm; v.done = v.dirty = v.record = false; v.hasBase = true; v.exit = -1; v.time = 754.3f + std::fmod(g_time, 60.f);
    v.s = {{0, 171.2f}, {1, 402.8f}, {4, 688.1f}}; v.base = tmr::Run(); v.base.time = 861.4f; v.base.s = {{0, 169.4f}, {1, 410.3f}, {4, 692.6f}};
}
const char* DiffName(int d) { return d >= 0 && d < (int)std::size(kPvpLevels) ? kPvpLevels[d] : "Другая"; }

// Behind (+) or ahead (–) of the record: at the last thing that both runs have, or at the very end.
bool TimerGap(const TimerView& v, float& gap) {
    if (!v.hasBase) return false;
    if (v.done || v.time > v.base.time) { gap = v.time - v.base.time; return true; }       // slower than the record already
    for (size_t i = v.s.size(); i-- > 0;) if (const tmr::Split* b = v.base.At(v.s[i].step)) { gap = v.s[i].t - b->t; return true; }
    return false;
}

// ---------------------------------------------------------------- running numbers: every digit takes the same room, so nothing shakes
float DigitCell(ImFont* f, float fs) { float m = 0; for (char c = '0'; c <= '9'; ++c) { char b[2] = {c, 0}; m = std::max(m, f->CalcTextSizeA(fs, FLT_MAX, 0, b).x); } return m; }
float DigitsW(float cell, ImFont* f, float fs, const std::string& t) { float w = 0; for (char c : t) { char b[2] = {c, 0}; w += c >= '0' && c <= '9' ? cell : f->CalcTextSizeA(fs, FLT_MAX, 0, b).x; } return w; }
void Digits(ImDrawList* dl, ImFont* f, float fs, float cell, ImVec2 p, const std::string& t, ImU32 top, ImU32 bot) {
    const int v0 = dl->VtxBuffer.Size; float x = p.x;
    for (char c : t) { char b[2] = {c, 0}; const float cw = f->CalcTextSizeA(fs, FLT_MAX, 0, b).x, w = c >= '0' && c <= '9' ? cell : cw; dl->AddText(f, fs, ImVec2(x + (w - cw) * 0.5f, p.y), A(top), b); x += w; }
    if (top == bot) return;
    const float y0 = p.y + fs * 0.18f, inv = 1.f / (fs * 0.68f);
    for (int i = v0; i < dl->VtxBuffer.Size; ++i) { ImDrawVert& q = dl->VtxBuffer[i]; q.col = A(LerpCol(top, bot, std::clamp((q.pos.y - y0) * inv, 0.f, 1.f))); }
}
void DigitsGlow(ImDrawList* dl, ImFont* f, float fs, float cell, ImVec2 p, const std::string& t, ImU32 col, float power) {
    if (power <= 0.01f) return;
    for (int ring = 1; ring <= 2; ++ring) for (int i = 0; i < 8; ++i) { const float a = i * IM_PI / 4 + ring * 0.4f, r = fs * 0.055f * ring; const ImU32 g = WithAlpha(col, power * (ring == 1 ? 0.16f : 0.09f)); Digits(dl, f, fs, cell, ImVec2(p.x + std::cos(a) * r, p.y + std::sin(a) * r), t, g, g); }
}

std::string TimerLabel(const TimerView& v) {
    const std::string where = v.exit >= 0 && v.exit < nav::EX_Count ? nav::kExitNames[v.exit] : "";
    if (v.record) return "Новый рекорд · " + where;
    if (v.done) return (where.empty() ? "Побег" : where) + (v.dirty ? " · без рекорда" : "");
    return v.dirty ? "Забег · без рекорда" : "Забег";
}

void WidTimer(ImDrawList* dl, ImVec2 disp, bool sample) {
    TimerRead(); TimerView& v = g_tm; if (!v.live) { if (!sample) return; TimerSample(); }
    const Config& c = g_cfg; const Widget& w = c.wid[WG_Timer]; const float k = w.scale; const ImU32 col = WidCol(w);
    const bool neon = w.look == 1, plates = w.look == 2, ring = w.look == 3, line = w.look == 4, shade = !w.back;
    const float beat = v.record ? 0.5f + 0.5f * std::sin(g_time * 5) : 0.f, blink = v.done ? 1.f : 0.35f + 0.65f * std::fabs(std::sin(v.time * IM_PI * 0.5f));
    std::string big = tmr::Clock(v.time, c.tmDigits), ms; if (size_t q = big.find('.'); q != std::string::npos) { ms = big.substr(q); big.resize(q); }
    float gap = 0; const bool hasGap = TimerGap(v, gap); const std::string gp = hasGap ? tmr::Gap(gap, std::clamp(c.tmDigits, 1, 2)) : "", rec = v.hasBase ? "Рекорд " + tmr::Clock(v.base.time, c.tmDigits) : "Рекорда пока нет", label = TimerLabel(v);
    const ImU32 gc = GapCol(w, gap <= 0), dim = WidDim(w), top = c.tmGrad ? LerpCol(col, IM_COL32_WHITE, neon ? 0.85f : 0.55f) : col, dot = v.dirty ? dim : col;
    const float part = v.hasBase && v.base.time > 0 ? std::clamp(v.time / v.base.time, 0.f, 1.f) : std::fmod(v.time, 60.f) / 60.f, ss = F_Small->FontSize * k, glow = std::clamp(c.tmGlow * (neon ? 1.6f : 1.f) + beat * 0.5f, 0.f, 2.f);
    ImFont* f = (line ? 17 : ring ? 21 : 36) * k > 40 ? F_Huge : line || ring ? F_Title : F_Big; const float fs = (line ? 17 : ring ? 21 : plates ? 30 : 36) * S * k, ms_ = fs * (line ? 0.86f : 0.56f), cell = DigitCell(f, fs), mcell = DigitCell(f, ms_);
    const float msW = ms.empty() ? 0.f : DigitsW(mcell, f, ms_, ms) + 1.5f * S * k; const float msY = (fs - ms_) * (f->Ascent / f->FontSize);

    if (line) {                                            // one capsule
        const float pad = 13 * S * k, h = 34 * S * k, bw = DigitsW(cell, f, fs, big), gw = hasGap ? WSize(F_Small, ss, gp).x + 12 * S * k : 0.f;
        const ImVec2 size(pad * 2 + 14 * S * k + bw + msW + gw, h), a = WidPlace(WG_Timer, size, disp), b(a.x + size.x, a.y + h); WidBack(dl, a, b, w, h * 0.5f);
        const float y = a.y + (h - fs) * 0.5f; float x = a.x + pad; dl->AddCircleFilled(ImVec2(x + 3 * S * k, a.y + h * 0.5f), 3.5f * S * k, A(WithAlpha(dot, blink)), 16); x += 14 * S * k;
        DigitsGlow(dl, f, fs, cell, ImVec2(x, y), big, col, glow); Digits(dl, f, fs, cell, ImVec2(x, y), big, top, col); if (msW > 0) Digits(dl, f, ms_, mcell, ImVec2(x + bw + 1.5f * S * k, y + msY), ms, col, col);
        if (hasGap) WText(dl, F_Small, ss, ImVec2(b.x - pad - WSize(F_Small, ss, gp).x, a.y + (h - ss) * 0.5f), gc, gp, shade);
        return;
    }
    if (ring) {                                            // a dial: the way to the record, or the seconds while there is none
        const float D = 104 * S * k, r = D * 0.5f - 8 * S * k, tw = std::max({c.tmLabel ? WSize(F_Semi, F_Semi->FontSize * k, label).x : 0.f, c.tmBest ? WSize(F_Small, ss, rec).x : 0.f, hasGap ? WSize(F_Semi, F_Semi->FontSize * k, gp).x : 0.f}), side = tw > 0 ? tw + 18 * S * k : 0.f;
        const ImVec2 a = WidPlace(WG_Timer, ImVec2(D + side, D), disp), o(a.x + D * 0.5f, a.y + D * 0.5f); WidBack(dl, a, ImVec2(a.x + D + side, a.y + D), w, side > 0 ? 16 * S * k : D * 0.5f);
        dl->AddCircle(o, r, A(WithAlpha(col, 0.16f)), 64, 5 * S * k); const float a0 = -IM_PI * 0.5f, a1 = a0 + 2 * IM_PI * std::max(part, 0.004f);
        if (glow > 0.01f) { dl->PathArcTo(o, r, a0, a1, 64); dl->PathStroke(A(WithAlpha(col, 0.20f * std::min(glow, 1.f))), 0, 11 * S * k); }
        dl->PathArcTo(o, r, a0, a1, 64); dl->PathStroke(A(col), 0, 5 * S * k); dl->AddCircleFilled(ImVec2(o.x + std::cos(a1) * r, o.y + std::sin(a1) * r), 4.6f * S * k, A(top), 18);
        const float bw = DigitsW(cell, f, fs, big), fit = std::min(1.f, (r * 2 - 14 * S * k) / std::max(1.f, bw)), bs = fs * fit, bc = cell * fit; const ImVec2 q(o.x - bw * fit * 0.5f, o.y - bs * (ms.empty() ? 0.5f : 0.72f));
        DigitsGlow(dl, f, bs, bc, q, big, col, glow); Digits(dl, f, bs, bc, q, big, top, col); if (msW > 0) Digits(dl, f, ms_ * 1.1f, mcell * 1.1f, ImVec2(o.x - DigitsW(mcell, f, ms_, ms) * 0.55f, q.y + bs), ms, dim, dim);
        if (side <= 0) return;
        const float fb = F_Semi->FontSize * k, n = (c.tmLabel ? fb + 4 * S * k : 0.f) + (c.tmBest ? ss + 4 * S * k : 0.f) + (hasGap ? fb + 4 * S * k : 0.f); float y = o.y - n * 0.5f + 2 * S * k; const float x = a.x + D + 2 * S * k;
        if (c.tmLabel) { WText(dl, F_Semi, fb, ImVec2(x, y), v.dirty ? dim : C_TEXT, label, shade); y += fb + 4 * S * k; }
        if (c.tmBest) { WText(dl, F_Small, ss, ImVec2(x, y), dim, rec, shade); y += ss + 4 * S * k; }
        if (hasGap) WText(dl, F_Semi, fb, ImVec2(x, y), gc, gp, shade);
        return;
    }

    // ---- the board: name, numbers, bar, record, the last things done
    const int rows = std::min((int)v.s.size(), c.tmSplits); const float pad = 14 * S * k, pw = 7 * S * k, pg = 3 * S * k, rowH = 19 * S * k;
    float bw = DigitsW(cell, f, fs, big); if (plates) for (char q : big) bw += q == ':' ? pg * 2 : pw + pg;
    const bool foot = c.tmBest || hasGap; const float gw = hasGap ? WSize(F_Small, ss, gp).x : 0.f, fw = (c.tmBest ? WSize(F_Small, ss, rec).x : 0.f) + gw + (c.tmBest && hasGap ? 18 * S * k : 0.f), numH = plates ? fs + 9 * S * k : fs * 0.98f;
    const float W = std::max({bw + msW, c.tmLabel ? WSize(F_Small, ss, label).x + 14 * S * k : 0.f, foot ? fw : 0.f, rows ? 216 * S * k : 0.f}) + pad * 2;
    const float H = 9 * S * k + (c.tmLabel ? ss + 3 * S * k : 0.f) + numH + (c.tmBar ? 9 * S * k : 0.f) + (foot ? ss + 5 * S * k : 0.f) + (rows ? rows * rowH + 7 * S * k : 0.f) + 9 * S * k;
    const ImVec2 a = WidPlace(WG_Timer, ImVec2(W, H), disp), b(a.x + W, a.y + H); const float mid = (a.x + b.x) * 0.5f; WidBack(dl, a, b, w, 13 * S * k);
    if (v.record) dl->AddRect(a, b, A(WithAlpha(col, 0.35f + 0.65f * beat)), 13 * S * k * c.wdRound, 0, 2 * S);
    float y = a.y + 9 * S * k;
    if (c.tmLabel) { const float lw = WSize(F_Small, ss, label).x + 12 * S * k, x = mid - lw * 0.5f; dl->AddCircleFilled(ImVec2(x + 3 * S * k, y + ss * 0.52f), 3 * S * k, A(WithAlpha(dot, blink)), 14); WText(dl, F_Small, ss, ImVec2(x + 12 * S * k, y), v.record ? col : dim, label, shade); y += ss + 3 * S * k; }
    float x = mid - (bw + msW) * 0.5f;
    if (plates) {
        for (char q : big) {
            const std::string one(1, q); const bool num = q != ':'; const float cw = num ? cell + pw : DigitsW(cell, f, fs, one) + pg * 2; const ImVec2 t(x + (num ? pw * 0.5f : pg), y + 4 * S * k);
            if (num) { const ImVec2 p1(x, y), p2(x + cw, y + numH); GradientRect(dl, p1, p2, A(LerpCol(Col3(c.wmBgCol, 0.95f), WithAlpha(col, 0.95f), 0.34f)), A(LerpCol(Col3(c.wmBgCol, 0.95f), WithAlpha(col, 0.95f), 0.14f)), 6 * S * k); dl->AddRect(p1, p2, A(WithAlpha(col, 0.45f)), 6 * S * k, 0, 1 * S); }
            DigitsGlow(dl, f, fs, cell, t, one, col, glow); Digits(dl, f, fs, cell, t, one, num ? top : WithAlpha(col, 0.4f + 0.6f * blink), num ? col : WithAlpha(col, 0.4f + 0.6f * blink));
            if (num) dl->AddLine(ImVec2(x + 1, y + numH * 0.5f), ImVec2(x + cw - 1, y + numH * 0.5f), A(RGBA(0, 0, 0, 0.35f)), 1 * S);
            x += cw + (num ? pg : 0.f);
        }
    } else { DigitsGlow(dl, f, fs, cell, ImVec2(x, y), big, col, glow); if (shade) Digits(dl, f, fs, cell, ImVec2(x + 1.5f, y + 1.5f), big, RGBA(0, 0, 0, 0.7f), RGBA(0, 0, 0, 0.7f)); Digits(dl, f, fs, cell, ImVec2(x, y), big, top, col); x += bw; }
    if (msW > 0) { const ImVec2 q(x + 1.5f * S * k, y + (plates ? 4 * S * k : 0.f) + msY); if (neon) DigitsGlow(dl, f, ms_, mcell, q, ms, col, glow * 0.7f); Digits(dl, f, ms_, mcell, q, ms, neon ? top : WithAlpha(col, 0.85f), WithAlpha(col, 0.85f)); }
    y += numH;
    if (c.tmBar) {
        y += 4 * S * k; const ImVec2 u(a.x + pad, y), z(b.x - pad, y + 3.5f * S * k); dl->AddRectFilled(u, z, A(WithAlpha(col, 0.16f)), 2 * S * k); const float e = u.x + (z.x - u.x) * part; if (e - u.x > 1) dl->AddRectFilled(u, ImVec2(e, z.y), A(col), 2 * S * k);
        if (v.hasBase) for (auto& q : v.base.s) { const float t = u.x + (z.x - u.x) * std::clamp(q.t / v.base.time, 0.f, 1.f); dl->AddRectFilled(ImVec2(t - 0.8f * S, u.y - 1.5f * S), ImVec2(t + 0.8f * S, z.y + 1.5f * S), A(RGBA(255, 255, 255, 0.45f))); }      // where the record had something done
        y += 5 * S * k;
    }
    if (foot) { y += 2 * S * k; if (c.tmBest) WText(dl, F_Small, ss, ImVec2(hasGap ? a.x + pad : mid - WSize(F_Small, ss, rec).x * 0.5f, y), dim, rec, shade); if (hasGap) WText(dl, F_Small, ss, ImVec2(c.tmBest ? b.x - pad - gw : mid - gw * 0.5f, y), gc, gp, shade); y += ss + 3 * S * k; }
    if (rows) {
        y += 3 * S * k; dl->AddLine(ImVec2(a.x + pad, y), ImVec2(b.x - pad, y), A(WithAlpha(col, 0.22f)), 1 * S); y += 4 * S * k;
        for (size_t i = v.s.size() - rows; i < v.s.size(); ++i) {
            const auto& q = v.s[i]; const tmr::Split* o = v.hasBase ? v.base.At(q.step) : nullptr; const bool newest = i + 1 == v.s.size(); const std::string t = o ? tmr::Gap(q.t - o->t, 1) : tmr::Clock(q.t, 0); const float tw = WSize(F_Small, ss, t).x, ty = y + (rowH - ss) * 0.5f;
            WText(dl, F_Small, ss, ImVec2(a.x + pad, ty), newest ? C_TEXT : dim, WCut(F_Small, ss, q.step >= 0 && q.step < nav::kStepCount ? nav::kSteps[q.step].name : "", W - pad * 2 - tw - 10 * S * k), shade); WText(dl, F_Small, ss, ImVec2(b.x - pad - tw, ty), o ? GapCol(w, q.t <= o->t) : col, t, shade); y += rowH;
        }
    }
}

// ================================================================== settings: what only the timer has
void TimerRows() {
    Config& c = g_cfg; const int look = c.wid[WG_Timer].look;
    IntSliderRow("tmdg", "Знаков после секунд", &c.tmDigits, 0, 3);
    PctRow("tmgl", "Свечение цифр", &c.tmGlow, 0.f, 1.f);
    ToggleRow("tmgr", "Перелив цифр", nullptr, &c.tmGrad, true);
    if (look != 4) { ToggleRow("tmlb", "Подпись", nullptr, &c.tmLabel, true); ToggleRow("tmbs", "Рекорд", nullptr, &c.tmBest, true); }
    if (look < 3) { ToggleRow("tmbr", "Полоса до рекорда", nullptr, &c.tmBar, true); IntSliderRow("tmsp", "Последние дела побега", &c.tmSplits, 0, 6); }
    ToggleRow("tmhd", "Прятать таймер игры", "Время то же самое: наш таймер берёт его у игры", &c.tmHideGame, true);
}

void RecordsPage() {
    TimerRead(); const TimerView& v = g_tm; const Config& c = g_cfg; ImDrawList* dl = ImGui::GetWindowDrawList(); const float w = ImGui::GetContentRegionAvail().x;
    SectionLabel("ЛУЧШИЕ ЗАБЕГИ");
    if (v.best.empty()) Note("Рекордов пока нет: первый появится, как только вы сбежите.");
    for (size_t i = 0; i < v.best.size(); ++i) {
        const tmr::Run& r = v.best[i]; const bool open = g_recSel == r.exit * 100 + r.diff; const float h = RowH(52); const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushID(8800 + r.exit * 100 + r.diff);
        if (ImGui::InvisibleButton("##rec", ImVec2(w, h))) g_recSel = open ? -1 : r.exit * 100 + r.diff;
        const float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f); Card(dl, p, ImVec2(p.x + w, p.y + h), hv, open, 11.f);
        char when[32] = ""; time_t t = (time_t)r.when; tm l{}; if (localtime_s(&l, &t) == 0) strftime(when, sizeof when, " · %d.%m.%Y", &l);
        const std::string time = tmr::Clock(r.time, 2); const float tw = TextSize(F_Title, time.c_str()).x;
        TextFit(dl, F_Semi, ImVec2(p.x + 16 * S, p.y + 8 * S), C_TEXT, nav::kExitNames[r.exit], w - tw - 48 * S); TextFit(dl, F_Small, ImVec2(p.x + 16 * S, p.y + 29 * S), C_DIM, std::string(DiffName(r.diff)) + when, w - tw - 48 * S);
        Text(dl, F_Title, ImVec2(p.x + w - 16 * S - tw, p.y + (h - F_Title->FontSize) * 0.5f), Accent(), time.c_str()); ImGui::Dummy(ImVec2(w, RowGap() * 0.7f));
        if (open) {
            for (auto& q : r.s) { const ImVec2 u = ImGui::GetCursorScreenPos(); const std::string at = tmr::Clock(q.t, 1); const float aw = TextSize(F_Small, at.c_str()).x; TextFit(dl, F_Small, ImVec2(u.x + 18 * S, u.y + 3 * S), C_DIM, nav::kSteps[q.step].name, w - aw - 50 * S); Text(dl, F_Small, ImVec2(u.x + w - 18 * S - aw, u.y + 3 * S), C_TEXT, at.c_str()); ImGui::Dummy(ImVec2(w, 20 * S)); }
            const std::string id = "recdel" + std::to_string(g_recSel); const bool sure = Confirming(id);
            if (Button("recdel", sure ? "Точно удалить?" : "Удалить рекорд", ImVec2(180 * S, 34 * S), sure, F_Body) && ConfirmClick(id)) { ActionTimer(TA_Delete, r.exit, r.diff); g_recSel = -1; }
            ImGui::Dummy(ImVec2(w, 4 * S));
        }
        ImGui::PopID();
    }
    if (v.best.size() > 1 && Button("recall", Confirming("recall") ? "Нажмите ещё раз" : "Удалить все рекорды", ImVec2(210 * S, 36 * S), Confirming("recall"), F_Body) && ConfirmClick("recall")) { ActionTimer(TA_Clear); g_recSel = -1; }
    const std::string with = c.escExit > 0 && c.escExit - 1 < nav::EX_Stash ? std::string("рекордом выхода «") + nav::kExitNames[c.escExit - 1] + "»" : "самым быстрым рекордом";
    Note(("Рекорд свой у каждого выхода и каждой сложности. Сейчас забег сравнивается с " + with + ": выход выбирается во вкладке «Побег».").c_str());
    Note("Рекорд не засчитывается, если в забеге были God Mode, невидимость, заморозка, полёт, noclip, ускорение, скорость времени, телепорт, перемотка или выданный предмет.");
}
