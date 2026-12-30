// ZenClient - the tab "Друзья": the room, the friends of Steam, the chat; and what is seen of the friends in the game.
// Included from ui.cpp inside its anonymous namespace. The logic is in net.hpp, the game side in features_net.inl.

struct NetView {                             // a copy for this frame, so that nothing is drawn under the lock
    int steam = 0, access = 0, chatRev = -1, shared = 0; std::string why, me, code, inviteFrom;
    bool room = false, host = false, busy = false, run = false, inRun = false, starting = false, waits = false, able = true, differs = false, foes = false;
    net::Id roomId = 0, inviteRoom = 0; double clock = 0;
    std::vector<net::MemberView> members; std::vector<net::FriendView> friends; std::vector<net::ChatLine> chat; std::vector<net::Figure> figures; std::vector<net::PingView> pings;
    int rev = -1, size = 4; bool endless = false; net::Id meId = 0; std::map<net::Id, std::shared_ptr<const net::Picture>> pictures;
} g_nt;
int g_netPage = 0;                           // 0 the room, 1 the chat, 2 the look, 3 the window of the party, 4 the rules
char g_netCode[24] = "", g_netSay[340] = "", g_netFind[48] = "";
bool g_chatOpen = false, g_chatFocus = false;      // the line over the game

bool PartyWanted(); void PartyPage(); bool PartyChat(); bool PartyLists(); bool PartyLeft(); float PartyInset(bool left);      // beside the strip of the party the lines stand next to it, not under the buttons of the menu
void NetRead() {
    const bool party = PartyWanted();
    NetView& v = g_nt; std::lock_guard<std::mutex> lk(net::g_net.m); auto& s = net::g_net; s.wantFriends = party && PartyLists(); v.size = s.size; v.meId = s.meId; v.endless = s.endless;
    v.steam = s.steam; v.why = s.why; v.me = s.me; v.room = s.room; v.host = s.host; v.busy = s.busy; v.roomId = s.roomId; v.access = s.access; v.code = s.code; v.run = s.run; v.inRun = s.inRun; v.starting = s.starting; v.waits = s.waits; v.able = s.able;
    v.differs = s.differs; v.foes = s.foes; v.inviteRoom = s.inviteRoom; v.inviteFrom = s.inviteFrom; v.shared = s.shared; v.clock = s.clock; v.figures = s.figures; v.pings = s.pings;
    if (v.chatRev != s.chatRev) { v.chatRev = s.chatRev; v.chat = s.chat; }
    if (!g_open && !v.room && !party) v.rev = -1;
    else if (v.rev != s.rev) { v.rev = s.rev; v.members = s.members; v.friends = s.friends; v.pictures = s.pictures; }      // only when something is new
}
ImU32 NetCol(const uint8_t* c) { return RGBA(c[0], c[1], c[2]); }
const char* const kNetAccess[] = {"Друзья Steam", "По приглашению", "По коду"};

// ================================================================== over the game
const char* NetState(const net::Figure& f) { return f.flags & net::PF_Dead ? "пойман" : f.flags & net::PF_Hidden ? "прячется" : f.flags & net::PF_Paused ? "на паузе" : nullptr; }
void DrawSilhouette(ImDrawList* dl, const net::Figure& f, ImU32 col) {
    const float tall = (f.flags & net::PF_Crouch ? 1.25f : 1.78f) * f.k; ImVec2 a, b;
    WRing(dl, Up(f.p, 0.03f), 0.32f * f.k * g_cfg.netWide, A(WithAlpha(col, 0.8f)), 1.6f * S, 22);
    if (!WPoint(Up(f.p, 0.03f), a) || !WPoint(Up(f.p, tall), b)) return;
    const float h = a.y - b.y, x = (a.x + b.x) * 0.5f, hr = h * 0.085f, w = h * 0.155f * g_cfg.netWide, sy = b.y + hr * 2.5f;
    if (h < 4 * S || h > g_eye.y * 3) return;
    SoftSpot(dl, ImVec2(x, (a.y + b.y) * 0.5f), h * 0.42f, h * 0.62f, A(WithAlpha(col, 0.18f)));
    dl->AddCircleFilled(ImVec2(x, b.y + hr), hr, A(WithAlpha(col, 0.9f)), 24);
    dl->PathLineTo(ImVec2(x - w * 0.62f, a.y)); dl->PathLineTo(ImVec2(x - w, sy + hr * 1.6f));
    dl->PathArcTo(ImVec2(x - w + hr * 1.3f, sy + hr * 1.3f), hr * 1.3f, IM_PI, IM_PI * 1.5f, 8); dl->PathArcTo(ImVec2(x + w - hr * 1.3f, sy + hr * 1.3f), hr * 1.3f, IM_PI * 1.5f, IM_PI * 2, 8);
    dl->PathLineTo(ImVec2(x + w * 0.62f, a.y)); dl->PathFillConvex(A(WithAlpha(col, 0.65f)));
}
// At the edge of the screen: where to turn to see the place.
void EdgeArrow(ImDrawList* dl, P3 to, ImU32 col, const std::string& name) {
    const P3 v = g_nv.cam.View(to); float x = v.x, y = -v.y;
    if (v.z > 0.1f && std::fabs(v.x / v.z) < g_nv.cam.tx && std::fabs(v.y / v.z) < g_nv.cam.ty) return;
    if (std::hypot(x, y) < 0.01f) x = 1;
    if (v.z <= 0.1f) y = std::max(std::fabs(y), std::fabs(x) * 0.35f);        // behind: at the bottom
    const float l = std::hypot(x, y), dx = x / l, dy = y / l, mx = g_eye.x * 0.5f - 46 * S, my = g_eye.y * 0.5f - 60 * S, k = std::min(mx / std::max(0.01f, std::fabs(dx)), my / std::max(0.01f, std::fabs(dy)));
    const ImVec2 c(g_eye.x * 0.5f + dx * k, g_eye.y * 0.5f + dy * k); const float r = 11 * S;
    ImVec2 q[3] = {{c.x + dx * r, c.y + dy * r}, {c.x - dx * r * 0.6f - dy * r * 0.8f, c.y - dy * r * 0.6f + dx * r * 0.8f}, {c.x - dx * r * 0.6f + dy * r * 0.8f, c.y - dy * r * 0.6f - dx * r * 0.8f}};
    dl->AddCircleFilled(c, r * 1.7f, A(RGBA(12, 14, 18, 0.55f)), 28); dl->AddTriangleFilled(q[0], q[1], q[2], A(col));
    const ImVec2 ts = TextSize(F_Small, name.c_str());
    Text(dl, F_Small, ImVec2(std::clamp(c.x - ts.x * 0.5f, 8 * S, g_eye.x - ts.x - 8 * S), c.y + (dy > 0.5f ? -r * 1.9f - ts.y : r * 1.9f)), col, name.c_str());
}
void DrawFriends(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg; g_eye = disp;
    static float vis = 0.f; const bool on = g_nt.room && g_nt.inRun && g_nv.live && g_nv.run && g_nv.cam.ok && !g_open && !c.cleanScreen && !g_disclaimerOpen;
    vis = Approach(vis, on ? 1.f : 0.f, 12.f);
    if (vis <= 0.01f || !g_nv.cam.ok) return;
    const float sa = g_alpha; g_alpha = vis;
    for (auto& f : g_nt.figures) {
        const ImU32 col = NetCol(f.look.col), tag = c.netTagOwn ? col : Accent(); const float d = world::Dist(f.p, g_nv.me); const char* st = NetState(f);
        if (!f.solid && c.netFigure < 2 && !(f.flags & (net::PF_Hidden | net::PF_Dead))) { g_alpha = vis * std::clamp((d - 0.5f) / 1.2f, 0.15f, 1.f); DrawSilhouette(dl, f, col); g_alpha = vis; }
        ImVec2 at;
        if (c.netTag && d <= c.netTagFar && WPoint(Up(f.p, (f.flags & net::PF_Crouch ? 1.55f : 2.08f) * f.k), at)) {
            std::string t = f.name;
            if (c.netTagDist) t += " · " + Metres(d);
            if (c.netTagState && st) t += std::string(" · ") + st;
            WTag(dl, at, t, tag, c.netTagScale, true);
            if (c.netTagItem && f.held >= 0 && f.held < kGameItemCount) WTag(dl, ImVec2(at.x, at.y + (F_Small->FontSize + 17 * S) * c.netTagScale), kGameItems[f.held].name, WithAlpha(tag, 0.8f), c.netTagScale * 0.9f, false);
        }
        if (c.netArrow) EdgeArrow(dl, Up(f.p, f.k), tag, f.name);
    }
    for (auto& p : g_nt.pings) {
        const float left = (float)(p.until - g_nt.clock), k = std::fmod(g_time * 0.9f, 1.f); if (left <= 0) continue;
        g_alpha = vis * std::min(1.f, left); const ImU32 col = NetCol(p.col); ImVec2 at;
        WRing(dl, Up(p.p, 0.04f), 0.18f, A(col), 2 * S, 20); WRing(dl, Up(p.p, 0.04f), 0.18f + 0.5f * k, A(WithAlpha(col, 1 - k)), 1.6f * S, 24);
        if (c.netPingBeam) WBeam(dl, p.p, 1.9f, A(col), 3.5f * S);
        if (WPoint(Up(p.p, 0.45f), at)) { DrawIcon(dl, IC_FLAG, ImVec2(at.x, at.y), 9 * S, A(col)); WTag(dl, ImVec2(at.x, at.y - 14 * S), p.name + " · " + Metres(world::Dist(p.p, g_nv.me)), col, 0.95f, false); }
        if (c.netArrow) EdgeArrow(dl, Up(p.p, 0.4f), col, p.name);
        g_alpha = vis;
    }
    g_alpha = sa;
}

// ---- the chat over the game
void ChatClose() { if (g_chatOpen) { g_chatOpen = false; g_menuOpen = false; } }
void ChatToggle() {
    if (!g_nt.room) { Toast("Чат работает в комнате: соберите её во вкладке «Друзья»", TK_Info, TC_Game); return; }
    bool play; { std::lock_guard<std::mutex> lk(g_snap.mtx); play = g_snap.inGame && !g_snap.inPause; }
    if (!play) { Toast("Чат по клавише открывается во время забега, в меню он есть во вкладке «Друзья»", TK_Info, TC_Game); return; }
    g_chatOpen = g_chatFocus = true; g_netSay[0] = 0; g_menuOpen = true;      // the player stands still, the game does not hear the keys
}
void ChatLines(ImDrawList* dl, ImVec2 a, float w, float bottom, int rows, float k, bool all, bool fromTop) {
    const float fs = F_Body->FontSize * k, life = g_cfg.netChatTime; float y = bottom; int shown = 0;
    std::vector<const net::ChatLine*> v;
    for (size_t i = g_nt.chat.size(); i-- > 0 && shown < rows;) { const auto& l = g_nt.chat[i]; if (!all && g_nt.clock - l.at > life) break; if (l.sys && !all) continue; v.push_back(&l); ++shown; }
    if (fromTop) { y = a.y; std::reverse(v.begin(), v.end()); }
    for (const auto* l : v) {
        const float fade = all ? 1.f : std::clamp((float)(life - (g_nt.clock - l->at)), 0.f, 1.f), sa = g_alpha; const std::string head = l->sys ? "" : l->name + ": ";
        const float hw = head.empty() ? 0 : F_Semi->CalcTextSizeA(fs, FLT_MAX, 0, head.c_str()).x, tw = std::max(40 * S, w - 18 * S); ImVec2 ts = F_Body->CalcTextSizeA(fs, FLT_MAX, std::max(60 * S, tw - hw), l->text.c_str());
        const float h = std::max(fs, ts.y) + 9 * S * k; if (!fromTop) y -= h + 4 * S;
        g_alpha = sa * fade * g_cfg.netChatAlpha;
        if (g_cfg.netChatBack) dl->AddRectFilled(ImVec2(a.x, y), ImVec2(a.x + std::min(w, hw + ts.x + 18 * S), y + h), A(RGBA(12, 14, 18, 0.72f)), 7 * S);
        const ImVec2 p(a.x + 9 * S, y + 4.5f * S * k); g_alpha = sa * fade;
        for (int s = g_cfg.netChatBack ? 0 : 1; s >= 0; --s) {
            const ImVec2 o(p.x + s * S, p.y + s * S);
            if (hw) dl->AddText(F_Semi, fs, o, A(s ? RGBA(0, 0, 0, 0.8f) : NetCol(l->col)), head.c_str());
            dl->AddText(F_Body, fs, ImVec2(o.x + hw, o.y), A(s ? RGBA(0, 0, 0, 0.8f) : l->sys ? C_DIM : C_TEXT), l->text.c_str(), nullptr, std::max(60 * S, tw - hw));
        }
        g_alpha = sa; if (fromTop) y += h + 4 * S;
    }
}
void DrawChat(ImVec2 disp) {
    const Config& c = g_cfg;
    if (g_chatOpen && (g_open || !g_nt.room || !g_menuOpen)) { g_chatOpen = false; if (!g_open) g_menuOpen = false; }
    if (!g_nt.room || g_open || g_disclaimerOpen || (!g_chatOpen && (!c.netChatOn || c.cleanScreen || PartyChat()))) return;
    const float w = 420 * S * c.netChatScale, side = PartyInset(false) + PartyInset(true), x = (side > 0.f ? !PartyLeft() : (c.netChatPos & 2) != 0) ? disp.x - w - 22 * S - side : 22 * S + side; const bool top = c.netChatPos & 1;
    const float line = 40 * S, edge = top ? 70 * S : disp.y - 150 * S, sa = g_alpha; g_alpha = 1.f;
    ChatLines(ImGui::GetBackgroundDrawList(), ImVec2(x, edge + (top ? line + 8 * S : 0)), w, edge, c.netChatRows, c.netChatScale, g_chatOpen, top);
    if (g_chatOpen) {
        ImGui::SetNextWindowPos(ImVec2(x, edge)); ImGui::SetNextWindowSize(ImVec2(w, line)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::Begin("##netchat", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
        if (g_chatFocus) { ImGui::SetKeyboardFocusHere(); g_chatFocus = false; }
        const bool enter = InputField("##netline", "Сообщение. Enter — отправить, Esc — закрыть", g_netSay, sizeof g_netSay, w, 38 * S);
        ImGui::End(); ImGui::PopStyleVar();
        if (enter) { ActionNet(NT_Chat, 0, g_netSay); g_netSay[0] = 0; ChatClose(); }
    }
    g_alpha = sa;
}

// ================================================================== the tab
// A row with a coloured dot, two lines and up to two buttons. Returns the button that was pressed.
int NetRow(const char* id, ImU32 dot, const std::string& name, const std::string& sub, const char* one, const char* two, bool strong, bool active) {
    ImDrawList* dl = ImGui::GetWindowDrawList(); const float w = ImGui::GetContentRegionAvail().x, h = 54 * S, bh = 34 * S; const ImVec2 p = ImGui::GetCursorScreenPos(); int hit = 0;
    Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, active, 11.f);
    dl->AddCircleFilled(ImVec2(p.x + 20 * S, p.y + h * 0.5f), 5 * S, A(dot), 20);
    float x = p.x + w - 10 * S; ImGui::PushID(id);
    for (int i = 1; i >= 0; --i) {
        const char* t = i ? two : one; if (!t) continue;
        const float bw = TextSize(F_Body, t).x + 26 * S; x -= bw;
        ImGui::SetCursorScreenPos(ImVec2(x, p.y + (h - bh) * 0.5f)); if (Button(i ? "b" : "a", t, ImVec2(bw, bh), strong && !i, F_Body)) hit = i + 1;
        x -= 8 * S;
    }
    ImGui::PopID();
    const float tw = x - p.x - 40 * S;
    TextFit(dl, F_Semi, ImVec2(p.x + 36 * S, sub.empty() ? p.y + (h - F_Semi->FontSize) * 0.5f : p.y + 9 * S), C_TEXT, name, tw); if (!sub.empty()) TextFit(dl, F_Small, ImVec2(p.x + 36 * S, p.y + 31 * S), C_DIM, sub, tw);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h)); ImGui::Dummy(ImVec2(w, RowGap()));
    return hit;
}
void InviteRow() {
    if (!g_nt.inviteRoom || g_nt.inviteRoom == g_nt.roomId) return;
    const int hit = NetRow("inv", Accent(), g_nt.inviteFrom.empty() ? "Вас зовут играть" : g_nt.inviteFrom + " зовёт играть", "Приглашение в комнату", "Войти", "Не сейчас", true, true);
    if (hit == 1) ActionNet(NT_Join, g_nt.inviteRoom); else if (hit == 2) ActionNet(NT_Refuse);
}
void FriendRows() {
    const float w = ImGui::GetContentRegionAvail().x;
    SectionLabel("ДРУЗЬЯ STEAM");
    if (g_nt.friends.empty()) { Note("Список пуст. Добавьте друга в самом Steam: он появится здесь сам. Отдельный аккаунт ZenClient не нужен."); return; }
    if (g_nt.friends.size() > 8) { InputField("##ntfind", "Поиск по имени", g_netFind, sizeof g_netFind, w, 36 * S); ImGui::Dummy(ImVec2(w, 2 * S)); }
    const std::string find = FoldCase(g_netFind); int off = 0, shown = 0;
    for (auto& f : g_nt.friends) {
        if (!find.empty() && FoldCase(f.name.c_str()).find(find) == std::string::npos) continue;
        if (!f.state && find.empty()) { ++off; continue; }
        if (++shown > 60) break;
        const bool here = g_nt.room && std::any_of(g_nt.members.begin(), g_nt.members.end(), [&](auto& m) { return m.id == f.id; });
        const bool join = f.room && f.room != g_nt.roomId; const char* st = here ? "В вашей комнате" : f.room ? "В комнате ZenClient" : f.zen ? "В игре с ZenClient" : f.here ? "Играет в Granny Legacy, ZenClient не виден" : f.state == 1 ? "В сети" : f.state == 2 ? "Отошёл" : "Не в сети";
        char id[32]; snprintf(id, sizeof id, "fr%llx", (unsigned long long)f.id);
        const int hit = NetRow(id, f.here ? Accent() : f.state == 1 ? RGBA(96, 170, 255) : WithAlpha(C_DIM, f.state ? 0.9f : 0.45f), f.name, st, join ? "Войти" : g_nt.room && !here && f.state ? "Пригласить" : nullptr, join && g_nt.room && !here ? "Пригласить" : nullptr, join, here);
        if (hit == 1 && join) ActionNet(NT_Join, f.room); else if (hit) ActionNet(NT_Invite, f.id);
    }
    if (off) Note(("Не в сети: " + std::to_string(off) + ". Их видно через поиск.").c_str());
}
void RoomPage() {
    Config& c = g_cfg; const float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    if (!g_nt.room) {
        SectionLabel("НОВАЯ КОМНАТА");
        SegRow("ntacc", "Кто может войти", &c.netAccess, {"Друзья", "По приглашению", "По коду"});
        SegRow("ntsize", "Сколько игроков", &c.netSize, {"2", "3", "4"}, 2);
        if (Button("ntnew", g_nt.busy ? "Подождите…" : "Открыть комнату", ImVec2(w, 44 * S), true) && !g_nt.busy) ActionNet(NT_Create);
        ImGui::Dummy(ImVec2(w, 4 * S));
        SectionLabel("ВОЙТИ ПО КОДУ");
        const bool enter = InputField("##ntcode", "Код из 8 знаков, например 7K2M-9QXA", g_netCode, sizeof g_netCode, w - 128 * S, 38 * S); ImGui::SameLine(0, gap);
        if ((Button("ntjoin", "Войти", ImVec2(120 * S, 38 * S), false) || enter) && g_netCode[0] && !g_nt.busy) ActionNet(NT_Code, 0, g_netCode);
        ImGui::Dummy(ImVec2(w, 2 * S));
        FriendRows();
        Note("Нужно, чтобы у обоих была Granny Legacy в Steam и одинаковая версия ZenClient, а игра уже была запущена через лаунчер ZenClient.");
        return;
    }
    // ---- what to do now
    const bool solo = g_nt.members.size() < 2;
    if (!g_nt.able) Note("Общий забег не работает с этой версией игры: доступны только комната и чат.", true);
    else if (g_nt.starting) Note("Загружается общий дом…", true);
    else if (g_nt.host && !g_nt.inRun) { if (Button("ntgo", "Начать вместе", ImVec2(w, 46 * S), true)) ActionNet(NT_Start); ImGui::Dummy(ImVec2(w, 2 * S)); Note(solo ? "Пока вы одни. Друзья, которые войдут позже, попадут в тот же забег." : "Дом, сложность и враги берутся из настроек вашего главного меню, у друзей загрузится то же самое."); }
    else if (!g_nt.host && g_nt.run && !g_nt.inRun) { if (Button("ntgo", "Войти в забег", ImVec2(w, 46 * S), true)) ActionNet(NT_Start); ImGui::Dummy(ImVec2(w, 4 * S)); }
    else if (!g_nt.host && !g_nt.run) Note("Ждём хоста: забег начинает он.");
    if (g_nt.differs) Note("Предметы у вас лежат не там, где у друзей. Пусть хост начнёт забег заново.", true);
    SectionLabel("В КОМНАТЕ");
    for (auto& m : g_nt.members) {
        std::string t;
        auto add = [&](const std::string& s) { t += (t.empty() ? "" : " · ") + s; };
        if (m.host) add("хост");
        if (!m.hello) add("подключается…"); else if (!m.fits) add("другая версия ZenClient" + (m.version.empty() ? "" : ": " + m.version));
        else if (m.inRun) { add(m.day > 0 ? "в доме, день " + std::to_string(m.day) : "в доме"); if (m.flags & net::PF_Dead) add("пойман"); else if (m.flags & net::PF_Hidden) add("прячется"); if (m.held >= 0 && m.held < kGameItemCount) add(kGameItems[m.held].name); if (m.dist >= 0) add(Metres(m.dist)); }
        else add(m.ready ? "в другом забеге" : "в меню");
        if (!m.me && m.ping >= 0) add(std::to_string(m.ping) + " мс");
        char id[32]; snprintf(id, sizeof id, "mb%llx", (unsigned long long)m.id);
        NetRow(id, NetCol(m.look.col), m.me ? m.name + " (вы)" : m.name, t, nullptr, nullptr, false, m.me);
    }
    const float bw = (w - gap * 2) / 3; const bool sure = Confirming("ntleave");
    if (Button("ntov", "Пригласить", ImVec2(bw, 38 * S), false, F_Body)) ActionNet(NT_Overlay);
    ImGui::SameLine(0, gap);
    if (Button("ntcopy", ("Код: " + g_nt.code).c_str(), ImVec2(bw, 38 * S), false, F_Body)) { ImGui::SetClipboardText(g_nt.code.c_str()); Toast("Код скопирован: " + g_nt.code, TK_Success, TC_Game); }
    ImGui::SameLine(0, gap);
    if (Button("ntout", sure ? "Точно выйти?" : "Выйти", ImVec2(bw, 38 * S), sure, F_Body) && ConfirmClick("ntleave")) ActionNet(NT_Leave);
    ImGui::Dummy(ImVec2(w, 2 * S));
    if (g_nt.access != 2) Note("По коду войдут только те, кого пускает Steam: ваши друзья или приглашённые.");
    FriendRows();
}
void ChatPage() {
    Config& c = g_cfg; const float w = ImGui::GetContentRegionAvail().x, h = 250 * S; ImDrawList* dl = ImGui::GetWindowDrawList();
    if (g_nt.room) {
        const ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + w, p.y + h);
        Card(dl, p, b, 0.f, false, 11.f); dl->PushClipRect(ImVec2(p.x, p.y + 4 * S), b, true);
        if (g_nt.chat.empty()) Text(dl, F_Small, ImVec2(p.x + 16 * S, p.y + 14 * S), C_DIM, "Здесь появятся сообщения и события комнаты");
        ChatLines(dl, ImVec2(p.x + 10 * S, p.y), w - 20 * S, b.y - 4 * S, 14, 1.f, true, false); dl->PopClipRect();
        ImGui::Dummy(ImVec2(w, h)); ImGui::Dummy(ImVec2(w, 4 * S));
        const bool enter = InputField("##ntsay", "Сообщение", g_netSay, sizeof g_netSay, w - 148 * S, 38 * S); ImGui::SameLine(0, 8 * S);
        if ((Button("ntsend", "Отправить", ImVec2(140 * S, 38 * S), true, F_Body) || enter) && g_netSay[0]) { ActionNet(NT_Chat, 0, g_netSay); g_netSay[0] = 0; ImGui::SetKeyboardFocusHere(-1); }
        ImGui::Dummy(ImVec2(w, 2 * S));
    } else Note("Чат появится, когда вы откроете комнату или войдёте в неё.");
    SectionLabel("ЧАТ ПОВЕРХ ИГРЫ");
    ToggleRow("ncon", "Показывать сообщения", "Во время забега, несколько секунд", &c.netChatOn);
    if (c.netChatOn) {
        static const char* const kPos[] = {"Слева снизу", "Слева сверху", "Справа снизу", "Справа сверху"};
        ChoiceRow("ncps", "Место", &c.netChatPos, kPos, 4);
        SliderRow("nctm", "Сколько видно", &c.netChatTime, 3.f, 30.f, "%.0f с"); IntSliderRow("ncrw", "Строк", &c.netChatRows, 2, 12);
        PctRow("ncsc", "Размер", &c.netChatScale, 0.7f, 1.8f); ToggleRow("ncbk", "Подложка", nullptr, &c.netChatBack, true);
        if (c.netChatBack) PctRow("ncal", "Плотность подложки", &c.netChatAlpha, 0.1f, 1.f);
    }
    SectionLabel("КЛАВИШИ"); BindRow(BA_NetChat); BindRow(BA_NetPing);
}
void LookPage() {
    Config& c = g_cfg;
    SectionLabel("КАК ВАС ВИДЯТ ДРУЗЬЯ");
    static const char* const kHats[] = {"Без шапки", "Цилиндр", "Колпак", "Корона", "Нимб"};
    ChoiceRow("nlht", "Головной убор", &c.netHat, kHats, 5);
    ToggleRow("nlac", "Цвет акцента темы", nullptr, &c.netAccent, true);
    if (!c.netAccent) ColorRow("nlcl", "Ваш цвет", c.netCol);
    SectionLabel("КАК ВЫ ВИДИТЕ ДРУЗЕЙ");
    SegRow("nlfg", "Фигура", &c.netFigure, {"В доме", "Поверх стен", "Только имя"});
    if (c.netFigure < 2) { PctRow("nlrt", "Рост", &c.netTall, 0.6f, 1.4f); PctRow("nlwd", "Ширина", &c.netWide, 0.6f, 1.8f); }
    if (c.netFigure == 0) PctRow("nlgl", "Свечение в темноте", &c.netGlow, 0.f, 1.f);
    ToggleRow("nltg", "Имя над головой", nullptr, &c.netTag);
    if (c.netTag) {
        ToggleRow("nlto", "Цветом игрока", nullptr, &c.netTagOwn, true); ToggleRow("nltd", "Расстояние", nullptr, &c.netTagDist, true); ToggleRow("nlti", "Предмет в руках", nullptr, &c.netTagItem, true); ToggleRow("nlts", "Состояние: прячется, пойман, на паузе", nullptr, &c.netTagState, true);
        PctRow("nltk", "Размер имени", &c.netTagScale, 0.7f, 1.8f); SliderRow("nltf", "Видно с", &c.netTagFar, 5.f, 120.f, "%.0f м");
    }
    ToggleRow("nlar", "Стрелки у края экрана", "Где друг или метка, если их не видно", &c.netArrow);
    SectionLabel("МЕТКИ");
    SliderRow("nlpt", "Сколько держится метка", &c.netPingTime, 3.f, 30.f, "%.0f с"); ToggleRow("nlpb", "Столб света", nullptr, &c.netPingBeam, true);
    BindRow(BA_NetPing);
}
void RulesPage() {
    Config& c = g_cfg;
    SectionLabel("ЧТО ОБЩЕЕ В ДОМЕ");
    if (g_nt.room && !g_nt.host) Note("Правила задаёт хост. Эти настройки сработают, когда комнату откроете вы.");
    ToggleRow("nrdy", "Бесконечные дни", "Последний день не наступает: сколько бы вас ни ловили, забег продолжается. Только в общем забеге", &c.netDays);
    ToggleRow("nrdr", "Двери и ящики", "Открыл один — открыто у всех", &c.netDoors);
    ToggleRow("nrit", "Предметы", "Взятое исчезает у остальных, брошенное появляется", &c.netItems);
    ToggleRow("nrpz", "Замки и механизмы", "Главная дверь, машина, робот, логово паучихи, лифт, сауна", &c.netPuzzles);
    ToggleRow("nrfo", "Гренни, Дед и паучиха", "Видят всех одинаково: держатся того, за кем гонятся, иначе ближайшего", &c.netFoes);
    ToggleRow("nres", "Побег на всех", "Сбежал один — сбежали все, кто в доме", &c.netEscape);
    Note("Изменения вступят в силу со следующего забега.");
    SectionLabel("ПОВЕДЕНИЕ");
    ToggleRow("nrau", "Сразу входить в забег хоста", "Хост начал или перезапустил забег — у вас загружается тот же дом", &c.netAuto);
    ToggleRow("nriv", "Сообщать о приглашениях", nullptr, &c.netInvites, true); ToggleRow("nrts", "Сообщать о событиях комнаты", nullptr, &c.netToasts, true);
    SectionLabel("ЧЕГО В ОБЩЕМ ДОМЕ ПОКА НЕТ");
    Note("Слендрина, ворона, крысы, робот и паутина у каждого свои. Дни тоже у каждого свои: пойманный просыпается, остальные продолжают. Ловушки, которые вы ставите, друзья не видят. Режимы с Дедом остаются для одного.");
}
void TabNet() {
    std::string big, small, right;
    if (g_nt.steam != net::SS_Ready) { big = "Steam не подключён"; small = g_nt.why.empty() ? "Игра ещё не ответила" : g_nt.why; }
    else if (!g_nt.room) { big = g_nt.busy ? "Открываю комнату…" : "Вы не в комнате"; small = "В Steam вы " + (g_nt.me.empty() ? std::string("без имени") : g_nt.me); }
    else { big = g_nt.inRun ? "Играете вместе" : "Комната открыта"; small = std::string(kNetAccess[std::clamp(g_nt.access, 0, 2)]) + (g_nt.host ? " · вы хост" : "") + (g_nt.endless ? " · дни бесконечны" : "") + (g_nt.shared ? " · общих событий: " + std::to_string(g_nt.shared) : ""); right = std::to_string(g_nt.members.size()); }
    NavHead(big, small, right, g_nt.room);
    InviteRow();
    SegRow("ntpg", nullptr, &g_netPage, {"Комната", "Чат", "Вид", "Окно", "Правила"});
    if (g_netPage == 0) { if (g_nt.steam == net::SS_Ready) RoomPage(); else Note("Комнаты и друзья берутся из Steam. Запустите игру при включённом Steam: ZenClient подключится сам.", true); }
    else if (g_netPage == 1) ChatPage(); else if (g_netPage == 2) LookPage(); else if (g_netPage == 3) PartyPage(); else RulesPage();
}
// The first tab: the way to a friend in one press.
void HomeFriends() {
    if (g_nt.steam != net::SS_Ready) return;
    if (g_nt.inviteRoom && g_nt.inviteRoom != g_nt.roomId) { InviteRow(); return; }
    int zen = 0; for (auto& f : g_nt.friends) zen += f.zen;
    const std::string sub = g_nt.room ? (g_nt.inRun ? "Вы в одном доме" : g_nt.run ? "Забег идёт" : "Забег ещё не начат") : zen ? "Друзей с ZenClient в игре: " + std::to_string(zen) : "Комната на двоих, троих или четверых";
    const bool go = g_nt.room && !g_nt.inRun && (g_nt.host || g_nt.run) && g_nt.able && !g_nt.starting;
    const int hit = NetRow("home", g_nt.room ? Accent() : C_DIM, g_nt.room ? "Комната · " + std::to_string(g_nt.members.size()) : "Игра с друзьями", sub, go ? (g_nt.host ? "Начать вместе" : "Войти в забег") : "Открыть", go ? "Открыть" : nullptr, true, g_nt.room);
    if (hit == 1 && go) ActionNet(NT_Start); else if (hit) { g_cfg.tab = kTabNet; ConfigMarkDirty(); }
}
