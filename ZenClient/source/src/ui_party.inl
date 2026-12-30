// ZenClient - the party: a window beside the custom main menu with everything that is needed to play together.
// Included from ui.cpp inside its anonymous namespace after ui_net.inl. It has no logic of its own: the same actions as in the tab "Друзья".

float g_partyAnim = 0.f, g_partyH = 0.f, g_partyFixed = 300.f, g_partyInvite = -100.f; net::Id g_partyWho = 0;      // fixed: the height without the two lists; invite: "+" was pressed without a room
// The second look, a strip along the whole edge of the screen: faces only, under the mouse it opens to the full window.
float g_partyWide = 0.f, g_partyLeave = 0.f; bool g_partyBusy = false, g_partyLive = true;      // wide: 0 the strip, 1 open; busy: something is typed or held there; live: the controls stand still and may be pressed
bool PartyStrip() { return g_cfg.partyStyle == 1; }
bool PartyLeft() { return g_cfg.partySide == 2 || (g_cfg.partySide == 0 && g_cfg.cuiLayout == 1); }
float PU() { return S * g_cfg.partyScale; }
void PText(ImDrawList* dl, ImFont* f, ImVec2 p, ImU32 c, const std::string& t, float most = 1e9f, float k = 1.f) {
    const float fs = f->FontSize * g_cfg.partyScale * k; const char* end = nullptr; std::string cut = t;
    if (f->CalcTextSizeA(fs, FLT_MAX, 0, t.c_str()).x > most) { const float dots = f->CalcTextSizeA(fs, FLT_MAX, 0, "…").x; f->CalcTextSizeA(fs, std::max(1.f, most - dots), 0, t.c_str(), nullptr, &end); cut = std::string(t.c_str(), end ? end - t.c_str() : 0) + "…"; }
    dl->AddText(f, fs, p, A(c), cut.c_str());
}
ImVec2 PSize(ImFont* f, const std::string& t, float k = 1.f) { return f->CalcTextSizeA(f->FontSize * g_cfg.partyScale * k, FLT_MAX, 0, t.c_str()); }
void PMid(ImDrawList* dl, ImFont* f, ImVec2 c, ImU32 col, const std::string& t, float most, float k = 1.f) { const ImVec2 z = PSize(f, t, k); PText(dl, f, ImVec2(c.x - std::min(z.x, most) * 0.5f, c.y - z.y * 0.5f), col, t, most, k); }
float PRound(float k = 0.6f) { return g_cfg.partyRadius * k * S; }
// kind: 0 quiet, 1 the main one, 2 a warning, 3 it only tells something
bool PButton(const char* id, const std::string& t, ImVec2 a, ImVec2 z, int kind) {
    ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 b(a.x + z.x, a.y + z.y);
    ImGui::SetCursorScreenPos(a); const bool hit = ImGui::InvisibleButton(id, z) && kind != 3 && g_partyLive, hot = ImGui::IsItemHovered() && kind != 3;
    const float hv = Anim(ImGui::GetID(id), hot ? 1.f : 0.f), r = std::min(PRound(), z.y * 0.5f);
    if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (kind == 1) {
        if (hv > 0.01f) Shadow(dl, a, b, r, 12 * S, 0.5f * hv, Accent());
        dl->AddRectFilled(a, b, A(AccentMix(0.15f * hv)), r); PMid(dl, F_Semi, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), RGBA(8, 12, 10), t, z.x - 14 * S);
    } else {
        const ImU32 c = kind == 2 ? RGBA(240, 90, 90) : C_TEXT;
        dl->AddRectFilled(a, b, A(kind == 2 ? RGBA(240, 90, 90, 0.16f + 0.1f * hv) : RGBA(255, 255, 255, 0.06f + 0.07f * hv)), r);
        PMid(dl, F_Body, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), kind == 3 ? C_DIM : c, t, z.x - 12 * S);
    }
    return hit;
}
bool PInput(const char* id, const char* hint, char* buf, size_t size, ImVec2 a, ImVec2 z) {
    ImGui::SetCursorScreenPos(a); ImGui::PushFont(F_Body); ImGui::SetWindowFontScale(g_cfg.partyScale);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(1, 1, 1, 0.055f)); ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(1, 1, 1, 0.08f)); ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(1, 1, 1, 0.09f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, std::min(PRound(), z.y * 0.5f)); ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(11 * PU(), std::max(1.f, (z.y - ImGui::GetFontSize()) * 0.5f)));
    ImGui::SetNextItemWidth(z.x); const bool enter = ImGui::InputTextWithHint(id, hint, buf, size, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopStyleVar(2); ImGui::PopStyleColor(3); ImGui::SetWindowFontScale(1.f); ImGui::PopFont();
    return enter;
}
void PFace(ImDrawList* dl, net::Id id, const std::string& name, ImVec2 c, float r, ImU32 col, float al = 1.f) {
    ImTextureID tex = 0;
    if (g_cfg.partyPics) if (auto it = g_nt.pictures.find(id); it != g_nt.pictures.end()) tex = PictureOf(id, it->second);
    const ImVec2 a(c.x - r, c.y - r), b(c.x + r, c.y + r); const float rr = g_cfg.partyRound ? r : std::min(r, PRound(0.7f));
    if (tex) { dl->AddImageRounded(tex, a, b, ImVec2(0, 0), ImVec2(1, 1), A(RGBA(255, 255, 255, al)), rr); return; }
    dl->AddRectFilled(a, b, A(WithAlpha(col, 0.28f * al)), rr);
    size_t n = name.empty() ? 0 : 1; while (n < name.size() && ((unsigned char)name[n] & 0xC0) == 0x80) ++n;      // the first letter
    PMid(dl, F_Semi, c, WithAlpha(C_TEXT, al), name.substr(0, n), r * 2, r / (15 * PU()));
}
void PRing(ImDrawList* dl, ImVec2 c, float r, ImU32 col, float w) { if (g_cfg.partyRound) dl->AddCircle(c, r, col, 48, w); else dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, std::min(r, PRound(0.8f)), 0, w); }
void PCrown(ImDrawList* dl, ImVec2 c, float r) {
    const ImU32 g = A(RGBA(255, 205, 80)); const float y = c.y + r * 0.6f;
    dl->AddTriangleFilled(ImVec2(c.x - r, c.y - r * 0.5f), ImVec2(c.x - r, y), ImVec2(c.x + r * 0.15f, y), g); dl->AddTriangleFilled(ImVec2(c.x, c.y - r * 0.9f), ImVec2(c.x - r * 0.65f, y), ImVec2(c.x + r * 0.65f, y), g);
    dl->AddTriangleFilled(ImVec2(c.x + r, c.y - r * 0.5f), ImVec2(c.x - r * 0.15f, y), ImVec2(c.x + r, y), g);
}
const char* PartyState(const net::MemberView& m) {
    return !m.hello ? "подключается…" : !m.fits ? "другая версия" : m.inRun ? (m.flags & net::PF_Dead ? "пойман" : m.flags & net::PF_Hidden ? "прячется" : "в доме") : m.ready ? "в другом забеге" : m.host ? "хост" : "в меню";
}
bool PartyFriend(const net::FriendView& f) { return f.state != 0 && !std::any_of(g_nt.members.begin(), g_nt.members.end(), [&](auto& m) { return g_nt.room && m.id == f.id; }); }
// The panel is wanted now: asked before the state of the net is copied, so that the game side fetches the friends.
bool PartyWanted() {
    bool menu, pause; { std::lock_guard<std::mutex> lk(g_snap.mtx); pause = g_snap.inPause; menu = g_snap.inMainMenu && !g_snap.uiSuspended && !pause; }
    return g_cfg.partyOn && g_cfg.customUi && !g_open && !g_disclaimerOpen && !g_chatOpen && (menu || (pause && g_cfg.partyPause && g_nt.room));
}
bool PartyLists() { return PartyStrip() ? g_cfg.partyFriends : g_cfg.partyOpen && g_cfg.partyFriends; }      // the friends are shown
float PartyInset(bool left) { return PartyStrip() && PartyLeft() == left ? g_partyAnim * g_cfg.partyStripW * PU() : 0.f; }      // what the strip takes from that side
bool PartyChat() { return g_partyAnim > 0.3f && (PartyStrip() ? g_partyWide > 0.5f : g_cfg.partyOpen) && g_cfg.partyChat; }      // the same lines are in the window
// The folded strip: how many, the faces, free places, a call, the friends, whether one can start.
void PartyFaces(ImDrawList* dl, float cx, float H, float w, int size) {
    const Config& c = g_cfg; const float u = PU(), r = w * 0.29f, step = r * 2 + 13 * u; const bool online = g_nt.steam == net::SS_Ready;
    const int n = g_nt.room ? (int)g_nt.members.size() : 1; float y = 18 * u;
    PMid(dl, F_Small, ImVec2(cx, y + 6 * u), C_DIM, "ПАТИ", w - 6 * u); PMid(dl, F_Semi, ImVec2(cx, y + 25 * u), g_nt.room ? Accent() : C_TEXT, std::to_string(n) + "/" + std::to_string(size), w - 6 * u); y += 48 * u;
    if (!online) { PRing(dl, ImVec2(cx, y + r), r, A(RGBA(255, 180, 80, 0.7f)), 1.6f * u); PMid(dl, F_Semi, ImVec2(cx, y + r), RGBA(255, 180, 80), "!", r * 2); return; }
    const bool go = g_nt.room && g_nt.able && !g_nt.starting && !g_nt.inRun && (g_nt.host || g_nt.run); const float end = H - 16 * u - (go ? step : 0.f);
    if (g_nt.inviteRoom && g_nt.inviteRoom != g_nt.roomId) {
        const float k = 0.5f + 0.5f * std::sin(g_time * 4.f); const ImVec2 m(cx, y + r);
        dl->AddCircleFilled(m, r, A(Accent(0.16f + 0.2f * k)), 40); dl->AddCircle(m, r + 3 * u * k, A(Accent(1.f - 0.6f * k)), 40, 2 * u); PMid(dl, F_Semi, m, Accent(), "!", r * 2, 1.15f); y += step;
    }
    for (int i = 0; i < std::clamp(size, 2, net::kMostPlayers) && y + r * 2 <= end; ++i, y += step) {
        const ImVec2 m(cx, y + r); const net::MemberView* v = g_nt.room && i < n ? &g_nt.members[i] : nullptr;
        if (v || (!g_nt.room && i == 0)) {
            const ImU32 col = v ? NetCol(v->look.col) : Accent(); const float al = v && (!v->hello || !v->fits) ? 0.45f : 1.f;
            PFace(dl, v ? v->id : g_nt.meId, v ? v->name : g_nt.me, m, r, col, al); PRing(dl, m, r + 2.5f * u, A(WithAlpha(col, al)), 2 * u);
            if (v && v->host) { const ImVec2 q(m.x + r * 0.78f, m.y - r * 0.78f); dl->AddCircleFilled(q, 8 * u, A(RGBA(16, 18, 23)), 24); PCrown(dl, q, 4.4f * u); }
        } else {
            const ImU32 col = A(RGBA(255, 255, 255, 0.24f)); PRing(dl, m, r, col, 1.5f * u); dl->AddLine(ImVec2(m.x - 6 * u, m.y), ImVec2(m.x + 6 * u, m.y), col, 2 * u); dl->AddLine(ImVec2(m.x, m.y - 6 * u), ImVec2(m.x, m.y + 6 * u), col, 2 * u);
        }
    }
    if (c.partyFriends && c.partyStripPals) {
        int live = 0, i = 0; for (auto& f : g_nt.friends) live += PartyFriend(f);
        const float fr = r * 0.86f, fs = fr * 2 + 11 * u; const int fit = (int)((end - y - 14 * u) / fs);
        if (live && fit > 0) {
            dl->AddLine(ImVec2(cx - w * 0.22f, y + 3 * u), ImVec2(cx + w * 0.22f, y + 3 * u), A(RGBA(255, 255, 255, 0.14f)), std::max(1.f, S)); y += 14 * u;
            for (auto& f : g_nt.friends) {
                if (!PartyFriend(f)) continue;
                const ImVec2 m(cx, y + fr); if (i == fit - 1 && live > fit) { PMid(dl, F_Semi, m, C_DIM, "+" + std::to_string(live - i), w - 6 * u); break; }
                const ImU32 dot = f.here ? Accent() : f.state == 1 ? RGBA(96, 170, 255) : C_DIM; const ImVec2 q(m.x + fr * 0.72f, m.y + fr * 0.72f);
                PFace(dl, f.id, f.name, m, fr, dot, f.state == 1 || f.here ? 1.f : 0.6f); dl->AddCircleFilled(q, 5.5f * u, A(RGBA(16, 18, 23)), 16); dl->AddCircleFilled(q, 3.8f * u, A(dot), 16); y += fs; ++i;
            }
        }
    }
    if (go) { const ImVec2 m(cx, H - 16 * u - r); const float k = r * 0.36f; dl->AddCircleFilled(m, r, A(Accent()), 40); dl->AddTriangleFilled(ImVec2(m.x - k * 0.75f, m.y - k), ImVec2(m.x + k * 1.1f, m.y), ImVec2(m.x - k * 0.75f, m.y + k), A(OnAccent())); }
}
void DrawParty(ImVec2 disp) {
    Config& c = g_cfg; const bool want = PartyWanted() && !g_subPop.open && !g_morePop.open;
    g_partyAnim = Approach(g_partyAnim, want ? 1.f : 0.f, 10.f);
    if (g_partyInvite > 0 && g_nt.room) { if (g_time - g_partyInvite < 15 && g_nt.host) { if (g_partyWho) ActionNet(NT_Invite, g_partyWho); else ActionNet(NT_Overlay); } g_partyInvite = -100; }
    if (g_partyAnim <= 0.004f) { g_partyWide = 0.f; g_partyBusy = false; return; }
    AccentSwap own(c.cuiOwnAccent, c.cuiAccent);
    const bool strip = PartyStrip(), open = strip || c.partyOpen;
    const float sa = g_alpha, u = PU(), edge = strip ? 0.f : 26 * S, W = std::min(c.partyW * u, disp.x - 2 * edge), pad = 16 * u, w = W - pad * 2, gap = 8 * u; g_alpha = EaseOut(g_partyAnim);
    const bool left = PartyLeft(), online = g_nt.steam == net::SS_Ready;
    const float most = disp.y - edge * 2, H = strip ? disp.y : std::min(most, std::max(48 * u, g_partyH)), thin = std::min(c.partyStripW * u, W);
    if (strip) {
        const float now = thin + (W - thin) * EaseOut(g_partyWide); const ImVec2 q = ImGui::GetIO().MousePos;
        const bool over = q.y >= 0 && q.y < disp.y && (left ? q.x >= 0 && q.x < now : q.x >= disp.x - now && q.x < disp.x);
        g_partyLeave = over || g_partyBusy ? 0.f : g_partyLeave + g_dt;
        const bool wide = want && (c.partyPin || over || g_partyBusy || (g_partyWide > 0.f && g_partyLeave < c.partyStripStay));
        g_partyWide = c.animations ? Approach(g_partyWide, wide ? 1.f : 0.f, c.partyStripSpeed) : wide ? 1.f : 0.f; if (std::fabs(g_partyWide - (wide ? 1.f : 0.f)) < 0.004f) g_partyWide = wide ? 1.f : 0.f;
    }
    g_partyLive = !strip || g_partyWide > 0.75f; g_partyBusy = false;
    const float shown = strip ? thin + (W - thin) * EaseOut(g_partyWide) : W, x = (left ? edge : disp.x - shown - edge) + (1 - g_alpha) * 30 * S * (left ? -1 : 1), y = c.partyAlign == 0 ? edge : c.partyAlign == 1 ? (disp.y - H) * 0.5f : disp.y - edge - H;
    ImGui::SetNextWindowPos(ImVec2(x, y)); ImGui::SetNextWindowSize(ImVec2(shown, H));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1)); ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_alpha);
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollWithMouse;
    if (!want) fl |= ImGuiWindowFlags_NoInputs;
    ImGui::Begin("##party", nullptr, fl);
    ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 p(x, y), b(x + W, y + H), pb(x + shown, y + H); const float R = strip ? 0.f : c.partyRadius * S;
    const bool glass = Glass(c.blurCui); if (glass) BlurCapture(dl);
    Panel(dl, p, pb, PanelCol(c.partyAlpha), R, glass);
    if (strip) {
        if (c.partyEdge) { const float lx = left ? pb.x - S : p.x; dl->AddRectFilled(ImVec2(lx, y), ImVec2(lx + S, pb.y), A(LerpCol(RGBA(255, 255, 255, 0.09f), Accent(0.5f), g_partyWide))); }
        if (g_partyWide < 0.99f) { const float ga = g_alpha; g_alpha *= std::max(0.f, 1.f - g_partyWide * 2.2f); if (g_alpha > 0.004f) PartyFaces(dl, left ? x + thin * 0.5f : pb.x - thin * 0.5f, H, thin, g_nt.room ? std::max(g_nt.size, (int)g_nt.members.size()) : c.netSize); g_alpha = ga; }
        g_alpha *= std::clamp(g_partyWide * 1.6f - 0.6f, 0.f, 1.f);
        if (g_alpha <= 0.004f) { ImGui::End(); ImGui::PopStyleVar(3); g_alpha = sa; return; }
    }
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_alpha);
    if (c.partyEdge && !strip) dl->AddRect(p, b, A(RGBA(255, 255, 255, 0.09f)), R, 0, S);
    // ---- the head: a press folds the window
    float cy = y; const int size = g_nt.room ? std::max(g_nt.size, (int)g_nt.members.size()) : c.netSize, n = g_nt.room ? (int)g_nt.members.size() : 1;
    ImGui::SetCursorScreenPos(p); if (ImGui::InvisibleButton("##head", ImVec2(W, 48 * u)) && g_partyLive) { bool& on = strip ? c.partyPin : c.partyOpen; on = !on; ConfigMarkDirty(); }
    const float hv = Anim("partyhead", ImGui::IsItemHovered() ? 1.f : 0.f); if (hv > 0) ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(b.x, y + 48 * u), A(RGBA(255, 255, 255, 0.04f * hv)), R, open ? ImDrawFlags_RoundCornersTop : 0);
    PText(dl, F_Semi, ImVec2(x + pad, y + 15 * u), C_TEXT, "ПАТИ"); const float tx = x + pad + PSize(F_Semi, "ПАТИ").x + 10 * u;
    PText(dl, F_Body, ImVec2(tx, y + 15 * u), g_nt.room ? Accent() : C_DIM, std::to_string(n) + "/" + std::to_string(size));
    if (strip) {      // the pin: the strip stays open
        const std::string t = c.partyPin ? "закреплено" : "закрепить"; const ImVec2 z = PSize(F_Small, t), q(b.x - pad - 5 * u, y + 24 * u); const ImU32 col = c.partyPin ? Accent() : LerpCol(C_DIM, C_TEXT, hv);
        PText(dl, F_Small, ImVec2(q.x - 14 * u - z.x, q.y - z.y * 0.5f), col, t); if (c.partyPin) dl->AddCircleFilled(ImVec2(q.x, q.y - 4 * u), 5 * u, A(col), 20); else dl->AddCircle(ImVec2(q.x, q.y - 4 * u), 4.4f * u, A(col), 20, 1.6f * u); dl->AddLine(ImVec2(q.x, q.y + u), ImVec2(q.x, q.y + 9 * u), A(col), 1.8f * u);
    } else { const ImVec2 q(b.x - pad - 5 * u, y + 24 * u); const float d = c.partyOpen ? 1.f : -1.f; const ImVec2 v[3] = {{q.x - 6 * u, q.y + 3 * u * d}, {q.x, q.y - 3 * u * d}, {q.x + 6 * u, q.y + 3 * u * d}}; dl->AddPolyline(v, 3, A(LerpCol(C_DIM, C_TEXT, hv)), 0, 2 * u); }
    if (!open && g_nt.room) { float fx = b.x - pad - 34 * u; for (size_t i = g_nt.members.size(); i-- > 0; fx -= 30 * u) { auto& m = g_nt.members[i]; PFace(dl, m.id, m.name, ImVec2(fx, y + 24 * u), 12 * u, NetCol(m.look.col)); PRing(dl, ImVec2(fx, y + 24 * u), 13 * u, A(NetCol(m.look.col)), 1.5f * u); } }
    cy += 48 * u; float lists = 0;
    // ---- somebody calls: seen in the folded window too
    if (g_nt.inviteRoom && g_nt.inviteRoom != g_nt.roomId && online) {
        const float h = 84 * u, bw = (w - 24 * u - gap) * 0.5f; dl->AddRectFilled(ImVec2(x + pad, cy), ImVec2(x + pad + w, cy + h), A(Accent(0.13f)), PRound()); dl->AddRect(ImVec2(x + pad, cy), ImVec2(x + pad + w, cy + h), A(Accent(0.55f)), PRound());
        PText(dl, F_Semi, ImVec2(x + pad + 12 * u, cy + 10 * u), C_TEXT, (g_nt.inviteFrom.empty() ? std::string("Вас") : g_nt.inviteFrom) + (g_nt.inviteFrom.empty() ? " зовут играть" : " зовёт играть"), w - 24 * u);
        if (PButton("##iyes", "Войти", ImVec2(x + pad + 12 * u, cy + 40 * u), ImVec2(bw, 34 * u), 1)) ActionNet(NT_Join, g_nt.inviteRoom);
        if (PButton("##ino", "Не сейчас", ImVec2(x + pad + 12 * u + bw + gap, cy + 40 * u), ImVec2(bw, 34 * u), 0)) ActionNet(NT_Refuse);
        cy += h + gap;
    }
    auto note = [&](const std::string& t, ImU32 col) { const float fs = F_Small->FontSize * c.partyScale; const ImVec2 z = F_Small->CalcTextSizeA(fs, FLT_MAX, w, t.c_str()); dl->AddText(F_Small, fs, ImVec2(x + pad, cy), A(col), t.c_str(), nullptr, w); cy += z.y + gap; };
    if (open && !online) note("Steam не подключён. " + (g_nt.why.empty() ? std::string("Игра ещё не ответила.") : g_nt.why), C_DIM);
    if (open && online) {
        // ---- the places
        const int slots = std::clamp(size, 2, net::kMostPlayers); const float cw = w / slots, r = std::min(30 * u, cw * 0.36f);
        for (int i = 0; i < slots; ++i) {
            const ImVec2 m(x + pad + cw * (i + 0.5f), cy + r + 8 * u); const net::MemberView* v = g_nt.room && i < n ? &g_nt.members[i] : nullptr;
            if (v || (!g_nt.room && i == 0)) {
                const ImU32 col = v ? NetCol(v->look.col) : Accent(); const bool off = v && (!v->hello || !v->fits); const std::string name = v ? v->name : g_nt.me;
                PFace(dl, v ? v->id : g_nt.meId, name, m, r, col, off ? 0.45f : 1.f); PRing(dl, m, r + 3 * u, A(WithAlpha(col, off ? 0.4f : 1.f)), 2 * u);
                if (v && v->host) { const ImVec2 q(m.x + r * 0.78f, m.y - r * 0.78f); dl->AddCircleFilled(q, 9 * u, A(RGBA(16, 18, 23)), 24); PCrown(dl, q, 5 * u); }
                PMid(dl, F_Body, ImVec2(m.x, m.y + r + 17 * u), C_TEXT, name, cw - 4 * u, 0.92f);
                PMid(dl, F_Small, ImVec2(m.x, m.y + r + 35 * u), off ? RGBA(255, 180, 80) : C_DIM, !v ? "вы" : (!v->fits && v->hello && !v->version.empty() ? "версия " + v->version : std::string(PartyState(*v))) + (c.partyPing && !v->me && v->ping >= 0 ? " · " + std::to_string(v->ping) : ""), cw - 2 * u, 0.92f);
            } else {
                ImGui::PushID(i); ImGui::SetCursorScreenPos(ImVec2(m.x - r, m.y - r)); const bool hit = ImGui::InvisibleButton("##plus", ImVec2(r * 2, r * 2)), hot = ImGui::IsItemHovered(); const float k = Anim(ImGui::GetID("##plus"), hot ? 1.f : 0.f); ImGui::PopID();
                if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
                PRing(dl, m, r, A(LerpCol(RGBA(255, 255, 255, 0.22f), Accent(), k)), 1.6f * u); const ImU32 pc = A(LerpCol(C_DIM, Accent(), k));
                dl->AddLine(ImVec2(m.x - 8 * u, m.y), ImVec2(m.x + 8 * u, m.y), pc, 2 * u); dl->AddLine(ImVec2(m.x, m.y - 8 * u), ImVec2(m.x, m.y + 8 * u), pc, 2 * u);
                PMid(dl, F_Small, ImVec2(m.x, m.y + r + 17 * u), C_DIM, "Позвать", cw - 2 * u);
                if (hit && g_partyLive && !g_nt.busy) { if (g_nt.room) ActionNet(NT_Overlay); else { g_partyInvite = std::max(0.001f, g_time); g_partyWho = 0; ActionNet(NT_Create); } }
            }
        }
        cy += r * 2 + 58 * u;
        // ---- what to do now
        const ImVec2 at(x + pad, cy), z(w, 44 * u);
        if (!g_nt.room) {
            if (PButton("##new", g_nt.busy ? "Подождите…" : "Создать пати", at, z, g_nt.busy ? 3 : 1)) ActionNet(NT_Create);
            cy += z.y + gap;
            static const char* const kAcc[] = {"Друзья", "Инвайт", "По коду"}; const float nw = 30 * u, aw = (w - 3 * nw - 12 * u - 4 * 3 * u) / 3; float bx = x + pad;
            for (int i = 0; i < 6; ++i) { ImGui::PushID(i); const bool on = i < 3 ? c.netAccess == i : c.netSize == i - 1; const float bw = i < 3 ? aw : nw; if (i == 3) bx += 12 * u - 3 * u;
                if (PButton("##opt", i < 3 ? kAcc[i] : std::to_string(i - 1), ImVec2(bx, cy), ImVec2(bw, 30 * u), 0)) { (i < 3 ? c.netAccess : c.netSize) = i < 3 ? i : i - 1; ConfigMarkDirty(); }
                if (on) dl->AddRect(ImVec2(bx, cy), ImVec2(bx + bw, cy + 30 * u), A(Accent(0.85f)), std::min(PRound(), 15 * u), 0, 1.5f * S); bx += bw + 3 * u; ImGui::PopID(); }
            cy += 30 * u + gap;
            const float jw = 86 * u; const bool enter = PInput("##pcode", "Код комнаты", g_netCode, sizeof g_netCode, ImVec2(x + pad, cy), ImVec2(w - jw - gap, 36 * u));
            if ((PButton("##pjoin", "Войти", ImVec2(x + pad + w - jw, cy), ImVec2(jw, 36 * u), 0) || enter) && g_netCode[0] && !g_nt.busy) ActionNet(NT_Code, 0, g_netCode);
            cy += 36 * u + gap;
        } else {
            const bool go = g_nt.able && !g_nt.starting && !g_nt.inRun && (g_nt.host || g_nt.run);
            const char* t = !g_nt.able ? "Общий забег недоступен" : g_nt.starting ? "Загружается…" : g_nt.inRun ? "Вы играете вместе" : g_nt.host ? "Начать вместе" : g_nt.run ? "Войти в забег" : "Ждём хоста";
            if (PButton("##go", t, at, z, go ? 1 : 3)) ActionNet(NT_Start);
            cy += z.y + gap;
            const float bw = (w - gap) * 0.5f; const bool sure = Confirming("ptleave");
            if (PButton("##copy", g_nt.code, ImVec2(x + pad, cy), ImVec2(bw, 34 * u), 0)) { ImGui::SetClipboardText(g_nt.code.c_str()); Toast("Код скопирован: " + g_nt.code, TK_Success, TC_Game); }
            if (PButton("##leave", sure ? "Точно выйти?" : "Покинуть", ImVec2(x + pad + bw + gap, cy), ImVec2(bw, 34 * u), sure ? 2 : 0) && ConfirmClick("ptleave")) ActionNet(NT_Leave);
            cy += 34 * u + gap;
            if (g_nt.differs) note("Предметы у вас лежат не там, где у друзей. Пусть хост начнёт забег заново.", RGBA(255, 180, 80));
        }
        // ---- the two lists share what is left of the screen
        const float room = std::max(0.f, most - g_partyFixed); int live = 0; for (auto& f : g_nt.friends) live += PartyFriend(f);
        const bool talk = c.partyChat && g_nt.room; const float row = 46 * u, chatH = talk ? std::clamp(room * (strip && !c.partyFriends ? 1.f : 0.45f), 0.f, strip ? room : 150 * u) : 0.f, friendH = !c.partyFriends ? 0.f : strip ? std::max(0.f, room - chatH) : std::min(std::max(0.f, room - chatH), row * std::clamp(live, 1, c.partyRows));
        if (c.partyFriends) {
            PText(dl, F_Small, ImVec2(x + pad, cy + 2 * u), C_DIM, "ДРУЗЬЯ В СЕТИ · " + std::to_string(live)); cy += 24 * u;
            if (friendH > row * 0.8f) {
                ImGui::SetCursorScreenPos(ImVec2(x + pad, cy)); ImGui::BeginChild("##pfr", ImVec2(w, friendH), 0, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
                ImDrawList* fd = ImGui::GetWindowDrawList(); const ImVec2 o = ImGui::GetCursorScreenPos(); int i = 0;
                if (!live) PText(fd, F_Small, ImVec2(o.x, o.y + 12 * u), C_DIM, "Сейчас никого нет", w);
                for (auto& f : g_nt.friends) {
                    if (!PartyFriend(f)) continue;
                    const float fy = o.y + row * i++; if (fy > cy + friendH || fy + row < cy) continue;          // not on the screen
                    ImGui::PushID((int)(f.id ^ f.id >> 32)); const bool join = f.room && f.room != g_nt.roomId; const ImU32 dot = f.here ? Accent() : f.state == 1 ? RGBA(96, 170, 255) : C_DIM;
                    PFace(fd, f.id, f.name, ImVec2(o.x + 17 * u, fy + row * 0.5f), 16 * u, dot, f.state == 1 || f.here ? 1.f : 0.6f); fd->AddCircleFilled(ImVec2(o.x + 29 * u, fy + row * 0.5f + 12 * u), 5.5f * u, A(RGBA(16, 18, 23)), 16); fd->AddCircleFilled(ImVec2(o.x + 29 * u, fy + row * 0.5f + 12 * u), 3.8f * u, A(dot), 16);
                    const float bw = 92 * u;
                    if (PButton("##do", join ? "Войти" : "Позвать", ImVec2(o.x + w - bw, fy + 8 * u), ImVec2(bw, 30 * u), join ? 1 : 0)) { if (join) ActionNet(NT_Join, f.room); else if (g_nt.room) ActionNet(NT_Invite, f.id); else if (!g_nt.busy) { g_partyInvite = std::max(0.001f, g_time); g_partyWho = f.id; ActionNet(NT_Create); } }
                    const float tw = w - 44 * u - bw - 6 * u; PText(fd, F_Body, ImVec2(o.x + 42 * u, fy + 5 * u), C_TEXT, f.name, tw);
                    PText(fd, F_Small, ImVec2(o.x + 42 * u, fy + 25 * u), f.here ? Accent() : C_DIM, f.room ? "в пати ZenClient" : f.zen ? "в игре с ZenClient" : f.here ? "в Granny Legacy" : f.state == 1 ? "в сети" : "отошёл", tw);
                    ImGui::PopID();
                }
                ImGui::SetCursorScreenPos(ImVec2(o.x, o.y + row * std::max(1, i) - 1)); ImGui::Dummy(ImVec2(1, 1)); ImGui::EndChild(); cy += friendH; lists += friendH;
            }
            cy += gap;
        }
        if (talk) {
            if (chatH > 50 * u) {
                const ImVec2 q(x + pad, cy), e(x + pad + w, cy + chatH); dl->AddRectFilled(q, e, A(RGBA(0, 0, 0, 0.22f)), PRound()); dl->PushClipRect(q, e, true);
                if (g_nt.chat.empty()) PText(dl, F_Small, ImVec2(q.x + 12 * u, q.y + 10 * u), C_DIM, "Здесь появятся сообщения", w - 24 * u);
                ChatLines(dl, ImVec2(q.x + 6 * u, q.y), w - 12 * u, e.y - 4 * u, 12, c.partyScale * 0.92f, true, false); dl->PopClipRect(); cy += chatH + gap; lists += chatH + gap;
            }
            const float sw = 40 * u; const bool enter = PInput("##psay", "Сообщение", g_netSay, sizeof g_netSay, ImVec2(x + pad, cy), ImVec2(w - sw - gap, 36 * u));
            const bool send = PButton("##psend", "", ImVec2(x + pad + w - sw, cy), ImVec2(sw, 36 * u), 0); { const ImVec2 m(x + pad + w - sw * 0.5f, cy + 18 * u); dl->AddTriangleFilled(ImVec2(m.x - 6 * u, m.y - 7 * u), ImVec2(m.x + 8 * u, m.y), ImVec2(m.x - 6 * u, m.y + 7 * u), A(Accent())); }
            if ((send || enter) && g_netSay[0]) { ActionNet(NT_Chat, 0, g_netSay); g_netSay[0] = 0; }
            cy += 36 * u + gap;
        }
        cy += 6 * u;
        g_partyFixed = cy - y - lists;
    } else if (cy > y + 49 * u) cy += 6 * u;
    g_partyBusy = ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows) && ImGui::IsAnyItemActive();
    ImGui::PopStyleVar(); ImGui::End(); ImGui::PopStyleVar(3);
    const float full = std::min(most, cy - y); g_partyH = g_partyH < 1.f || std::fabs(full - g_partyH) < 1.f ? full : Approach(g_partyH, full, 18.f);
    g_alpha = sa;
}
// The page of settings in the tab "Друзья".
void PartyPage() {
    Config& c = g_cfg; SectionLabel("ОКНО ПАТИ В ГЛАВНОМ МЕНЮ");
    ToggleRow("ppon", "Показывать окно пати", "Рядом с кастомным интерфейсом: игроки, приглашения, друзья и чат", &c.partyOn);
    if (!c.customUi) Note("Окно видно вместе с кастомным интерфейсом. Сейчас он выключен.", true);
    if (!c.partyOn) return;
    ToggleRow("pppa", "И в меню паузы", "Когда вы в комнате", &c.partyPause);
    SegRow("ppst", "Стиль", &c.partyStyle, {"Окно", "Полоса"}); const bool strip = PartyStrip();
    if (strip) {
        Note("Полоса во всю высоту у края экрана. Наведите мышь, и она раскроется.");
        SectionLabel("ПОЛОСА");
        SliderRow("ppsw", "Ширина свёрнутой", &c.partyStripW, 52.f, 120.f, "%.0f"); SliderRow("ppss", "Скорость раскрытия", &c.partyStripSpeed, 4.f, 30.f, "%.0f"); SliderRow("ppsy", "Закрывать через, с", &c.partyStripStay, 0.f, 2.f, "%.1f");
        ToggleRow("pppn", "Всегда раскрыта", "То же, что нажать на заголовок полосы", &c.partyPin); if (c.partyFriends) ToggleRow("ppsf", "Друзья в свёрнутой полосе", nullptr, &c.partyStripPals, true);
    }
    SectionLabel("МЕСТО И РАЗМЕР");
    SegRow("ppsd", "Сторона", &c.partySide, {"Авто", "Справа", "Слева"}); if (!strip) SegRow("ppal", "По высоте", &c.partyAlign, {"Сверху", "По центру", "Снизу"});
    PctRow("ppsc", "Размер", &c.partyScale, 0.7f, 1.5f); SliderRow("ppwd", strip ? "Ширина раскрытой" : "Ширина", &c.partyW, 280.f, 480.f, "%.0f");
    SectionLabel("ВИД");
    PctRow("ppaf", "Плотность фона", &c.partyAlpha, 0.2f, 1.f); SliderRow("pprd", "Скругление", &c.partyRadius, 0.f, 28.f, "%.0f"); ToggleRow("pped", "Контур", nullptr, &c.partyEdge, true);
    ToggleRow("pppc", "Аватарки Steam", "Иначе первая буква имени", &c.partyPics); ToggleRow("ppro", "Круглые аватарки", nullptr, &c.partyRound, true);
    SectionLabel("ЧТО ВНУТРИ");
    ToggleRow("pppg", "Задержка связи", nullptr, &c.partyPing, true); ToggleRow("ppfr", "Друзья в сети", nullptr, &c.partyFriends, true);
    if (c.partyFriends && !strip) IntSliderRow("pprw", "Друзей видно сразу", &c.partyRows, 2, 10);
    ToggleRow("ppch", "Чат", nullptr, &c.partyChat, true);
}