// ZenClient - the tab with the items: search, categories and a grid; a click puts the item into the hands.
// Included from ui.cpp inside its anonymous namespace.

char g_itemFind[48] = "";
int g_itemCat = -1;         // -1: all

// Small letters for the search; Cyrillic and Latin, "ё" counts as "е".
std::string FoldCase(const char* s) {
    std::string o;
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
        unsigned char c = *p, d = p[1];
        if (c >= 'A' && c <= 'Z') o += (char)(c + 32);
        else if (c == 0xD0 && d == 0x81) { o += "\xD0\xB5"; ++p; }                                  // Ё
        else if (c == 0xD1 && d == 0x91) { o += "\xD0\xB5"; ++p; }                                  // ё
        else if (c == 0xD0 && d >= 0x90 && d <= 0x9F) { o += (char)0xD0; o += (char)(d + 0x20); ++p; }   // А-П
        else if (c == 0xD0 && d >= 0xA0 && d <= 0xAF) { o += (char)0xD1; o += (char)(d - 0x20); ++p; }   // Р-Я
        else o += (char)c;
    }
    size_t a = o.find_first_not_of(' '), b = o.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : o.substr(a, b - a + 1);
}

bool ItemCell(int i, ImVec2 size, bool held, bool usable) {
    const GameItemDef& d = kGameItems[i];
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(), b(p.x + size.x, p.y + size.y);
    char id[16]; snprintf(id, sizeof id, "it%d", i);
    ImGui::PushID(id);
    bool pressed = ImGui::InvisibleButton("##b", size);
    float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f), on = Anim(ImGui::GetID("on"), held ? 1.f : 0.f, 12.f);
    ImGui::PopID();
    float r = 9 * S, a = usable ? 1.f : 0.5f;
    dl->AddRectFilled(p, b, A(LerpCol(LerpCol(RGBA(26, 29, 37), RGBA(38, 43, 53), hv), AccentMix(0.f), on * 0.22f)), r);
    dl->AddRect(p, b, A(LerpCol(LerpCol(RGBA(255, 255, 255, 0.05f), Accent(0.45f), hv), Accent(0.9f), on)), r);
    ImU32 mark = Col3(g_cfg.espCatCol[std::clamp(d.cat, 0, (int)IT_Count - 1)]);
    dl->AddCircleFilled(ImVec2(p.x + 14 * S, p.y + size.y * 0.5f), 3.5f * S, A(WithAlpha(mark, a)), 12);
    float right = 10 * S;
    if (on > 0.5f) {
        DrawIcon(dl, IC_CHECK, ImVec2(b.x - 16 * S, p.y + size.y * 0.5f), 6 * S, A(Accent()));
        right = 28 * S;
    }
    TextFit(dl, F_Body, ImVec2(p.x + 26 * S, p.y + (size.y - F_Body->FontSize) * 0.5f), WithAlpha(C_TEXT, a), d.name, size.x - 26 * S - right);
    return pressed;
}

void TabItems() {
    bool inGame; int held;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame; held = g_snap.held; }
    float w = ImGui::GetContentRegionAvail().x;
    if (!inGame) Note("Начните забег: предметы можно брать только в игре.", true);
    InputField("##itfind", "Поиск: ключ, молоток, key…", g_itemFind, sizeof g_itemFind, w, 38 * S);
    ImGui::Dummy(ImVec2(0, 2 * S));
    // ---- categories, as many rows as they need
    ImVec2 p = ImGui::GetCursorScreenPos();
    float x = 0, y = 0, ch = 30 * S, gap = 6 * S;
    for (int c = -1; c < IT_Count; ++c) {
        const char* name = c < 0 ? "Все" : kItemCats[c];
        float cw = TextSize(F_Small, name).x + 24 * S;
        if (x > 0 && x + cw > w) { x = 0; y += ch + gap; }
        char id[16]; snprintf(id, sizeof id, "itc%d", c + 1);
        ImGui::SetCursorScreenPos(ImVec2(p.x + x, p.y + y));
        if (Button(id, name, ImVec2(cw, ch), g_itemCat == c, F_Small)) g_itemCat = c;
        x += cw + gap;
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + y + ch));
    ImGui::Dummy(ImVec2(w, 8 * S));
    // ---- the grid
    const std::string find = FoldCase(g_itemFind);
    static const std::vector<std::string> folded = [] { std::vector<std::string> v; for (auto& d : kGameItems) v.push_back(FoldCase(d.name) + "\n" + FoldCase(d.en)); return v; }();
    int cols = std::clamp((int)((w + gap) / (190 * S)), 1, 4), n = 0;
    ImVec2 g = ImGui::GetCursorScreenPos(), size((w - gap * (cols - 1)) / cols, 38 * S);
    for (int i = 0; i < kGameItemCount; ++i) {
        if ((g_itemCat >= 0 && kGameItems[i].cat != g_itemCat) || (!find.empty() && folded[i].find(find) == std::string::npos)) continue;
        ImGui::SetCursorScreenPos(ImVec2(g.x + (n % cols) * (size.x + gap), g.y + (n / cols) * (size.y + gap)));
        if (ItemCell(i, size, held == i, inGame)) ActionGiveItem(i);
        ++n;
    }
    ImGui::SetCursorScreenPos(ImVec2(g.x, g.y + (n + cols - 1) / cols * (size.y + gap)));
    ImGui::Dummy(ImVec2(w, 4 * S));
    if (!n) Note("Ничего не найдено. Измените запрос или выберите «Все».");
    Note("Предмет сразу окажется в руках, а то, что вы держали, упадёт рядом. Оружие выдаётся заряженным; нажмите на него ещё раз, чтобы перезарядить.");
}
