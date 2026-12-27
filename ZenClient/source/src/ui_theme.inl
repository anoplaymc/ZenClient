// ZenClient - the "Тема" tab: ready themes, colours, the window, its elements, blur and the list of tabs.
// Included from ui.cpp inside its anonymous namespace.

int g_themeSub = 0;         // open section of the tab

void AccentPicker() {
    SectionLabel("АКЦЕНТНЫЙ ЦВЕТ");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    struct Preset { const char* n; float c[3]; };
    static const Preset presets[] = {
        {"Мята", {0.27f, 0.87f, 0.55f}}, {"Океан", {0.23f, 0.62f, 1.f}}, {"Фиалка", {0.61f, 0.42f, 1.f}},
        {"Роза", {1.f, 0.36f, 0.54f}}, {"Закат", {1.f, 0.54f, 0.24f}}, {"Золото", {1.f, 0.78f, 0.24f}},
        {"Лёд", {0.36f, 0.88f, 0.90f}}, {"Графит", {0.86f, 0.87f, 0.90f}}};
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float h = 92 * S;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(CardCol()), CardR(1));
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(Edge()), CardR(1));
    float step = (w - 28 * S) / 9.f, r = std::min(15 * S, step * 0.42f);
    for (int i = 0; i < 9; ++i) {
        ImVec2 c(p.x + 14 * S + step * (i + 0.5f), p.y + 34 * S);
        ImGui::SetCursorScreenPos(ImVec2(c.x - r, c.y - r));
        char id[16]; snprintf(id, sizeof id, "sw%d", i);
        bool clicked = ImGui::InvisibleButton(id, ImVec2(r * 2, r * 2));
        bool hov = ImGui::IsItemHovered();
        float ht = Anim(ImHashStr(id), hov ? 1.f : 0.f, 16.f);
        if (i < 8) {
            const Preset& pr = presets[i];
            bool sel = std::fabs(pr.c[0] - g_cfg.accent[0]) < 0.01f && std::fabs(pr.c[1] - g_cfg.accent[1]) < 0.01f && std::fabs(pr.c[2] - g_cfg.accent[2]) < 0.01f;
            float st = Anim(ImHashStr(id) + 1, sel ? 1.f : 0.f, 14.f);
            ImU32 col = ImGui::ColorConvertFloat4ToU32(ImVec4(pr.c[0], pr.c[1], pr.c[2], 1));
            dl->AddCircleFilled(c, r * (0.86f + 0.08f * ht), A(col), 32);
            if (st > 0.01f) dl->AddCircle(c, r + 4 * S, A(WithAlpha(col, st)), 32, 2 * S);
            if (st > 0.5f) DrawIcon(dl, IC_CHECK, c, 8 * S, A(pr.c[0] * 0.3f + pr.c[1] * 0.59f + pr.c[2] * 0.11f > 0.6f ? RGBA(10, 12, 16) : RGBA(255, 255, 255)));
            ImVec2 ns = TextSize(F_Small, pr.n);
            if (ns.x < step - 2 * S || sel) Text(dl, F_Small, ImVec2(std::max(p.x + 8 * S, c.x - ns.x * 0.5f), c.y + r + 8 * S), sel ? C_TEXT : C_DIM, pr.n);
            if (clicked) { memcpy(g_cfg.accent, pr.c, sizeof pr.c); ConfigMarkDirty(); }
        } else {
            // custom colour: rainbow ring
            for (int k = 0; k < 24; ++k) {
                float a0 = k * IM_PI * 2 / 24, a1 = (k + 1) * IM_PI * 2 / 24;
                ImVec4 hc; ImGui::ColorConvertHSVtoRGB(k / 24.f, 0.7f, 1.f, hc.x, hc.y, hc.z); hc.w = 1;
                dl->PathArcTo(c, r * (0.72f + 0.08f * ht), a0, a1, 3);
                dl->PathStroke(A(ImGui::ColorConvertFloat4ToU32(hc)), 0, 5 * S);
            }
            dl->AddCircleFilled(c, r * 0.42f, A(Accent()), 24);
            ImVec2 ns = TextSize(F_Small, "Свой");
            Text(dl, F_Small, ImVec2(c.x - ns.x * 0.5f, c.y + r + 8 * S), C_DIM, "Свой");
            if (clicked) ImGui::OpenPopup("##accentpick");
        }
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * S, 14 * S));
    if (ImGui::BeginPopup("##accentpick")) {
        ImGui::PushFont(F_Semi);
        ImGui::TextUnformatted("Свой акцентный цвет");
        ImGui::PopFont();
        ImGui::SetNextItemWidth(230 * S);
        if (ImGui::ColorPicker3("##pick", g_cfg.accent, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoAlpha))
            ConfigMarkDirty();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + 10 * S));
}

void ThemeColors() {
    Config& c = g_cfg;
    AccentPicker();
    ToggleRow("rbw", "Радуга", "Акцентный цвет плавно меняется сам", &c.accentRainbow);
    if (BeginExpand("##rbwsub", c.accentRainbow, 62 * S)) {
        SliderRow("rbs", "Скорость смены", &c.accentRainbowSpeed, 0.1f, 5.f, "x%.1f");
        EndExpand();
    }
    SectionLabel("ФОН МЕНЮ");
    SegRow("mfl", "Заливка", &c.menuFill, {"Один цвет", "Градиент"});
    ColorRow("mbg", "Цвет фона", c.menuBg);
    if (c.menuFill == 1) {
        ColorRow("mbg2", "Второй цвет", c.menuBg2);
        SliderRow("mfa", "Угол градиента", &c.menuFillAngle, 0.f, 360.f, "%.0f°");
    }
    SegRow("mpt", "Узор", &c.menuPattern, {"Нет", "Точки", "Сетка", "Диагонали"});
    if (c.menuPattern) PctRow("mpa", "Заметность узора", &c.menuPatternA, 0.f, 0.3f);
    SectionLabel("ТЕКСТ");
    ColorRow("mtx", "Основной текст", c.menuText);
    ColorRow("mtx2", "Пояснения и подписи", c.menuText2);
    static const char* fonts[kMenuFontCount];
    for (int i = 0; i < kMenuFontCount; ++i) fonts[i] = kMenuFonts[i].name;
    ChoiceRow("mfn", "Шрифт", &c.menuFont, fonts, kMenuFontCount);
}

void ThemeWindow() {
    Config& c = g_cfg;
    SectionLabel("ВИД МЕНЮ");
    int look = c.menuStyle == 3;                                   // the ids are 2 and 3
    if (SegRow("mstyle", "Вид", &look, {"Вкладки сверху", "Панель сбоку"})) c.menuStyle = look ? 3 : 2;
    if (c.menuStyle == 3) {
        ToggleRow("msr", "Вкладки справа", nullptr, &c.menuSideRight, true);
        ToggleRow("mgc", "Названия групп", nullptr, &c.menuGroupCaps, true);
    } else {
        SegRow("mrows", "Ряды вкладок", &c.menuRows, {"Группы и вкладки", "Все вкладки сразу"});
        SegRow("mtl", "Вид вкладок", &c.menuTabLook, {"Плитки", "Линии", "Заливка"});
        SliderRow("mth", "Высота вкладок", &c.menuTabH, 30.f, 50.f, "%.0f px");
    }
    SegRow("mdeco", "Украшение", &c.menuDecor, {"Нет", "Новый год", "Хэллоуин", "Сакура", "Матрица", "Космос"});
    if (c.menuDecor) PctRow("mdecok", "Сколько украшений", &c.menuDecorK, 0.2f, 2.f);
    SectionLabel("РАЗМЕРЫ");
    {
        float pct = c.menuScale * 100.f;
        if (SliderRow("msc", "Масштаб интерфейса ZenClient", &pct, 70.f, 150.f, "%.0f%%")) c.menuScale = std::round(pct / 5.f) * 0.05f;
    }
    SliderRow("mw", "Ширина окна", &c.menuW, 640.f, 1300.f, "%.0f px");
    SliderRow("mh", "Высота окна", &c.menuH, 440.f, 950.f, "%.0f px");
    if (c.menuStyle == 3) SliderRow("ms", "Ширина боковой панели", &c.menuSide, 150.f, 300.f, "%.0f px");
    SliderRow("mr", "Скругление углов окна", &c.menuRadius, 0.f, 32.f, "%.0f px");
    SectionLabel("КРАЯ И ФОН");
    PctRow("op", "Непрозрачность меню", &c.opacity, 0.6f, 1.f);
    if (Glass(c.blurMenu)) Note("Сейчас включён блюр: прозрачность окна задаёт «Плотность стекла» в разделе «Блюр».");
    SegRow("mol", "Контур окна", &c.menuOutline, {"Тонкий", "Акцентный", "Нет"});
    PctRow("msh", "Тень окна", &c.menuShadow, 0.f, 2.f);
    PctRow("mdim", "Затемнение игры под меню", &c.menuDim, 0.f, 0.9f);
    ToggleRow("mgl", "Светящаяся линия сверху", nullptr, &c.menuGlow, true);
    ToggleRow("mst", "Статус игры в меню", nullptr, &c.menuStatus, true);
    ImGui::Dummy(ImVec2(0, 4 * S));
    SectionLabel("АНИМАЦИИ");
    ToggleRow("anim", "Анимации", "Плавные переходы, появления и переключатели", &c.animations);
    if (BeginExpand("##animsub", c.animations, 62 * S)) {
        SliderRow("as", "Скорость анимаций", &c.animSpeed, 0.4f, 2.5f, "x%.1f");
        EndExpand();
    }
    SegRow("man", "Открытие меню", &c.menuAnim, {"Подъём", "Сдвиг", "Плавно", "Без анимации"});
    if (Button("mcenter", "Вернуть окно в центр", ImVec2(210 * S, 36 * S), false, F_Body)) g_menuPos = ImVec2(-1, -1);
    ImGui::Dummy(ImVec2(0, 6 * S));
}

void ThemeElements() {
    Config& c = g_cfg;
    SectionLabel("КАРТОЧКИ");
    ColorRow("mcc", "Цвет карточек", c.menuCard);
    PctRow("mca", "Непрозрачность карточек", &c.menuCardA);
    SliderRow("mcr", "Скругление карточек и кнопок", &c.menuCardRadius, 0.f, 22.f, "%.0f px");
    PctRow("mcb", "Рамка карточек", &c.menuCardBorder, 0.f, 5.f);
    SectionLabel("ПЛОТНОСТЬ");
    PctRow("mrh", "Высота строк", &c.menuRow, 0.85f, 1.4f);
    SliderRow("mgp", "Отступ между строками", &c.menuGap, 0.f, 20.f, "%.0f px");
    SectionLabel("ПЕРЕКЛЮЧАТЕЛИ И ПОЛЗУНКИ");
    SegRow("msw", "Переключатели", &c.menuSwitch, {"Обычные", "Квадратные", "Галочки", "Лампочки"});
    SegRow("msl", "Ползунки", &c.menuSlider, {"С кружком", "Полоса", "С риской"});
    static bool sampleOn = true; static float sample = 0.6f;
    ToggleRow("smp", "Пример переключателя", nullptr, &sampleOn);
    PctRow("smp2", "Пример ползунка", &sample);
    SectionLabel("ЧТО ПОКАЗЫВАТЬ");
    ToggleRow("mds", "Описания под переключателями", nullptr, &c.menuDesc, true);
    ToggleRow("mic", "Значки вкладок", nullptr, &c.menuIcons, true);
    ImGui::Dummy(ImVec2(0, 6 * S));
}

void ThemeBlur() {
    Config& c = g_cfg;
    SectionLabel("БЛЮР  ·  МАТОВОЕ СТЕКЛО");
    ToggleRow("blr", "Блюр", "Игра под панелями размывается, как за матовым стеклом", &c.blurOn);
    if (c.blurOn && !BlurReady()) Note("Видеокарта не дала включить размытие: панели остаются обычными.");
    if (!c.blurOn) return;
    PctRow("blp", "Сила размытия", &c.blurPower);
    PctRow("blt", "Плотность стекла", &c.blurTint);
    PctRow("bls", "Насыщенность под стеклом", &c.blurSat, 0.f, 2.f);
    SectionLabel("ГДЕ ПРИМЕНЯТЬ");
    ToggleRow("bl1", "Окно ZenClient", nullptr, &c.blurMenu, true);
    ToggleRow("bl2", "Меню игры: фон «Стекло» и всплывашки", nullptr, &c.blurCui, true);
    ToggleRow("bl3", "Уведомления", nullptr, &c.blurToast, true);
    ToggleRow("bl4", "Водяной знак, панель и радар", nullptr, &c.blurHud, true);
    ToggleRow("bl5", "Вся игра за открытым меню", nullptr, &c.blurBack, true);
    ImGui::Dummy(ImVec2(0, 4 * S));
    SectionLabel("ГОТОВЫЕ СОЧЕТАНИЯ");
    static const struct { const char* n; float p, t, s; } pre[] = {{"Лёгкий", 0.25f, 0.70f, 1.1f}, {"Матовый", 0.65f, 0.50f, 1.2f}, {"Жидкий", 0.85f, 0.22f, 1.5f}};
    float w = ImGui::GetContentRegionAvail().x, bw = (w - 16 * S) / 3;
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine(0, 8 * S);
        char id[8]; snprintf(id, sizeof id, "blx%d", i);
        if (Button(id, pre[i].n, ImVec2(bw, 36 * S), false, F_Body)) { ThemePushUndo(); c.blurPower = pre[i].p; c.blurTint = pre[i].t; c.blurSat = pre[i].s; ConfigMarkDirty(); }
    }
    ImGui::Dummy(ImVec2(0, 8 * S));
}

// Order and visibility of the tabs.
void ThemeTabs() {
    Config& c = g_cfg;
    std::vector<int> all;                        // the hidden ones keep their places too
    { int hide = c.menuHide; c.menuHide = 0; all = TabList(); c.menuHide = hide; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x, h = 44 * S, bw = 32 * S, gw = std::clamp(w * 0.24f, 90 * S, 150 * S);
    int from = -1, to = -1;
    for (int k = 0; k < (int)all.size(); ++k) {
        const int i = all[k], g = GroupOf(i);
        if (k == 0 || GroupOf(all[k - 1]) != g) SectionLabel(GroupName(g));
        bool on = i == kTabTheme || !(c.menuHide >> i & 1);
        ImVec2 p = ImGui::GetCursorScreenPos();
        Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, false, 11.f);
        DrawIcon(dl, kTabs[i].icon, ImVec2(p.x + 24 * S, p.y + h * 0.5f), 7 * S, A(on ? Accent() : C_FAINT));
        float x = p.x + w - 52 * S;
        const ImVec2 sp(x, p.y + (h - 22 * S) * 0.5f);
        x -= 12 * S + bw; const float xd = x;
        x -= 6 * S + bw; const float xu = x;
        x -= 6 * S + gw; const float xg = x;
        TextFit(dl, F_Semi, ImVec2(p.x + 42 * S, p.y + (h - F_Semi->FontSize) * 0.5f), on ? C_TEXT : C_FAINT, kTabs[i].name, xg - p.x - 50 * S);
        ImGui::PushID(3000 + i);
        ImGui::SetCursorScreenPos(ImVec2(xg, p.y + 6 * S));
        if (Button("grp", GroupName(g), ImVec2(gw, h - 12 * S), false, F_Small)) MoveToGroup(i, (g + 1) % kGroupCount);
        ImGui::SetCursorScreenPos(ImVec2(xu, p.y + 6 * S));
        if (Button("up", "↑", ImVec2(bw, h - 12 * S), false, F_Body) && k > 0 && GroupOf(all[k - 1]) == g) { from = k; to = k - 1; }
        ImGui::SetCursorScreenPos(ImVec2(xd, p.y + 6 * S));
        if (Button("dn", "↓", ImVec2(bw, h - 12 * S), false, F_Body) && k + 1 < (int)all.size() && GroupOf(all[k + 1]) == g) { from = k; to = k + 1; }
        if (i != kTabTheme) {
            ImGui::SetCursorScreenPos(sp);
            if (ImGui::InvisibleButton("##vis", ImVec2(40 * S, 22 * S))) { c.menuHide ^= 1 << i; ConfigMarkDirty(); }
            Switch(dl, sp, Anim(ImGui::GetID("t"), on ? 1.f : 0.f, 14.f), ImGui::IsItemHovered() ? 1.f : 0.f);
        }
        ImGui::PopID();
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
        ImGui::Dummy(ImVec2(w, 0));
    }
    if (from >= 0) {
        std::swap(all[from], all[to]);
        c.menuOrder.clear();
        for (int i : all) c.menuOrder += (c.menuOrder.empty() ? "" : ",") + std::to_string(i);
        ConfigMarkDirty();
    }
    SectionLabel("НАЗВАНИЯ ГРУПП");
    for (int g = 0; g < kGroupCount; ++g) {
        char id[8]; snprintf(id, sizeof id, "mgn%d", g);
        if (TextRow(id, kGroups[g].name, &c.menuGroupName[g], "как обычно")) c.menuGroupName[g] = guide::Clean(c.menuGroupName[g], 40);
    }
    ImGui::Dummy(ImVec2(0, 4 * S));
    if (Button("tabdef", "Как было", ImVec2(150 * S, 36 * S), false, F_Body)) { c.menuOrder.clear(); c.menuGroups.clear(); for (auto& n : c.menuGroupName) n.clear(); c.menuHide = 0; ConfigMarkDirty(); }
    ImGui::Dummy(ImVec2(0, 4 * S));
    Note("Кнопка с названием группы переносит вкладку в следующую группу. Вкладку «Тема» спрятать нельзя: через неё возвращаются остальные. Функции спрятанных вкладок продолжают работать.");
}

void TabTheme() {
    SegRow("thsub", nullptr, &g_themeSub, {"Темы", "Цвета", "Окно", "Элементы", "Блюр", "Вкладки"});
    switch (g_themeSub) {
    case 1: ThemeColors(); break;
    case 2: ThemeWindow(); break;
    case 3: ThemeElements(); break;
    case 4: ThemeBlur(); break;
    case 5: ThemeTabs(); break;
    default: ThemeSection(); return;
    }
    if (Button("resettheme", "Сбросить оформление", ImVec2(210 * S, 36 * S), false, F_Body)) {
        ThemeResetWindow();
        g_menuPos = ImVec2(-1, -1);
        Toast("Оформление окна ZenClient сброшено", TK_Info, TC_Themes);
    }
}
