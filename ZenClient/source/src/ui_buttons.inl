// ZenClient - editor of single elements of the custom menu and the user's own buttons.
// Included from ui_custom.inl, inside the anonymous namespace of ui.cpp.
#include "modes.hpp"

const char* TabTitle(int i);                 // ui.cpp, next to kTabs
int TabTotal();
void RunBind(int act, int vk);

const char* const kActNames[CA_Count] = {"Открыть вкладку", "Действие клиента", "Запустить режим", "Загрузить конфиг", "Просто надпись", "Линия"};
const char* const kStyleNames[] = {"Как у всех", "Карта", "Плоский", "Контур", "Пилюля", "Минимал", "Стекло", "Градиент", "Неон", "Линия", "Заливка", "Яркий градиент", "Яркий контур", "Яркий неон"};

CuiButton* FindButton(int id) { for (auto& b : g_cuiButtons) if (b.id == id) return &b; return nullptr; }
int ButtonOfKey(const std::string& key) { return key.rfind("btn", 0) == 0 ? atoi(key.c_str() + 3) : 0; }

// Actions a button can do: everything that has a key, except those that need the key held or are this menu itself.
const std::vector<int>& ButtonBinds() {
    static const std::vector<int> v = [] { std::vector<int> o; for (int i = 0; i < BA_Count; ++i) if (i != BA_Rewind) o.push_back(i); return o; }();
    return v;
}
int BindOfKey(const std::string& key) { for (int i : ButtonBinds()) if (key == kBinds[i].key) return i; return -1; }

std::string ButtonDefaultName(const CuiButton& b) {
    switch (b.act) {
    case CA_Tab: return TabTitle(std::clamp(b.arg, 0, TabTotal() - 1));
    case CA_Bind: { int i = BindOfKey(b.text); return i < 0 ? "Выберите действие" : kBinds[i].name; }
    case CA_Mode: return b.arg >= 0 && b.arg < GM_Count ? kGameModes[b.arg].name : "Режима больше нет";
    case CA_Config: return b.text.empty() ? "Выберите конфиг" : b.text;
    case CA_Line: return "Линия";
    default: return "Надпись";
    }
}
std::string ButtonName(const CuiButton& b) { return b.label.empty() ? ButtonDefaultName(b) : b.label; }
bool ButtonHere(const CuiButton& b, bool pause) { return b.where == 2 || b.where == (pause ? 1 : 0); }

// Pressed in the menu; done after everything is drawn, as a config replaces the buttons themselves.
void RunButton(int id) {
    const CuiButton* p = FindButton(id);
    if (!p) return;
    const CuiButton b = *p;
    LOG("own button: %d '%s'", b.act, b.act == CA_Bind || b.act == CA_Config ? b.text.c_str() : std::to_string(b.arg).c_str());
    switch (b.act) {
    case CA_Tab: g_cfg.tab = std::clamp(b.arg, 0, TabTotal() - 1); UiSetMenuOpen(true); break;
    case CA_Bind: if (int i = BindOfKey(b.text); i >= 0) RunBind(i, 0); else Toast("У этой кнопки не выбрано действие", TK_Warning); break;
    case CA_Mode: if (b.arg < 0 || b.arg >= GM_Count) Toast("Этого режима больше нет: выберите для кнопки другой", TK_Warning); else { g_cfg.pvpMode = b.arg; ConfigMarkDirty(); ActionPvp(true, b.arg); } break;
    case CA_Config: {
        std::string err;
        if (b.text.empty()) Toast("У этой кнопки не выбран конфиг", TK_Warning, TC_Configs);
        else if (ProfileLoad(b.text, &err)) Toast("Конфиг «" + b.text + "» загружен", TK_Success, TC_Configs);
        else Toast(err, TK_Error, TC_Configs);
        break;
    }
    default: break;
    }
}

int AddButton(int where) {
    if ((int)g_cuiButtons.size() >= kMaxButtons) { Toast("Больше " + std::to_string(kMaxButtons) + " кнопок добавить нельзя", TK_Warning); return 0; }
    CuiButton b;
    b.id = CuiButtonNewId(); b.where = where; b.arg = 0;
    g_cuiButtons.push_back(b);
    ConfigMarkDirty();
    return b.id;
}
void RemoveButton(int id) {
    g_cuiButtons.erase(std::remove_if(g_cuiButtons.begin(), g_cuiButtons.end(), [&](const CuiButton& b) { return b.id == id; }), g_cuiButtons.end());
    g_cuiRules.erase(CuiButtonKey(id));
    ConfigMarkDirty();
}

// What the button does.
void ButtonRows(CuiButton& b) {
    Config& c = g_cfg; (void)c;
    if (ChoiceRow("bact", "Что делает", &b.act, kActNames, CA_Count)) { b.arg = 0; b.text.clear(); }
    if (b.act == CA_Tab) {
        std::vector<const char*> n;
        for (int i = 0; i < TabTotal(); ++i) n.push_back(TabTitle(i));
        b.arg = std::clamp(b.arg, 0, TabTotal() - 1);
        ChoiceRow("btab", "Вкладка ZenClient", &b.arg, n.data(), (int)n.size());
    } else if (b.act == CA_Bind) {
        auto& all = ButtonBinds();
        std::vector<const char*> n{"Не выбрано"};
        int cur = 0;
        for (size_t i = 0; i < all.size(); ++i) { n.push_back(kBinds[all[i]].name); if (b.text == kBinds[all[i]].key) cur = (int)i + 1; }
        if (ChoiceRow("bbind", "Действие", &cur, n.data(), (int)n.size())) b.text = cur ? kBinds[all[cur - 1]].key : "";
    } else if (b.act == CA_Mode) {
        const char* n[GM_Count];
        for (int i = 0; i < GM_Count; ++i) n[i] = kGameModes[i].name;
        b.arg = std::clamp(b.arg, 0, GM_Count - 1);
        ChoiceRow("bmode", "Режим", &b.arg, n, GM_Count);
    } else if (b.act == CA_Config) {
        static std::vector<std::string> names; static float at = -100.f;       // the folder is not read every frame
        if (g_time - at > 2.f || g_time < at) { names.clear(); for (auto& p : ProfileList()) if (p.error.empty()) names.push_back(p.name); at = g_time; }
        std::vector<const char*> n{b.text.empty() || std::find(names.begin(), names.end(), b.text) != names.end() ? "Не выбран" : b.text.c_str()};
        int cur = 0;
        for (size_t i = 0; i < names.size(); ++i) { n.push_back(names[i].c_str()); if (names[i] == b.text) cur = (int)i + 1; }
        if (ChoiceRow("bcfg", "Конфиг", &cur, n.data(), (int)n.size())) b.text = cur ? names[cur - 1] : "";
    }
    SegRow("bwh", "Где видна", &b.where, {"Главное меню", "ESC-меню", "Везде"});
}

// A slider that is used only while its switch is on; off = the value `none`.
void OwnSlider(const char* id, const char* title, float* v, float none, float def, float lo, float hi, const char* fmt) {
    bool on = *v != none;
    ImGui::PushID(id);
    if (ToggleRow("on", title, nullptr, &on, true)) *v = on ? def : none;
    if (on) SliderRow("val", title, v, lo, hi, fmt);
    ImGui::PopID();
}
void TriRow(const char* id, const char* title, int* v) { SegRow(id, title, v, {"Как у всех", "Нет", "Да"}, -1); }

int g_ruleSub = 0;                           // part of the editor
// Everything that can be changed about one element. Drawn in the popup over the game's menu and in the settings tab.
void RuleRows(CuiElemRule& r, UiKind kind, const std::string& orig, int button) {
    CuiButton* own = button ? FindButton(button) : nullptr;
    const bool isBtn = kind == UiKind::Button, deco = own && own->act >= CA_Text;
    CuiLook& l = r.look;
    if (!isBtn && g_ruleSub == 3) g_ruleSub = 0;
    if (isBtn) SegRow("rsub", nullptr, &g_ruleSub, {"Главное", "Вид", "Цвета", own ? "Действие" : "Нажатие"});
    else SegRow("rsub", nullptr, &g_ruleSub, {"Главное", "Вид", "Цвета"});
    switch (g_ruleSub) {
    case 0:
        SegRow("pl", "Где показывать", &r.place, {"Авто", "Список", "Внизу", "Всплывашка", "Скрыть"});
        if (own) TextRow("lb", "Название", &own->label, ButtonDefaultName(*own).c_str());
        else TextRow("lb", "Своё название", &r.label, orig.c_str());
        if (isBtn && !deco) TextRow("sb", "Вторая строка", &l.sub, "мелкий текст под названием");
        IntSliderRow("ord", "Порядок (меньше — выше)", &r.order, -10, 10);
        ToggleRow("wd", "Во всю ширину (для сетки)", nullptr, &r.wide, true);
        if (!deco) ToggleRow("acc", "Выделить акцентом", nullptr, &r.accent, true);
        break;
    case 1: {
        if (!deco) {
            int st = l.style + 1;
            if (ChoiceRow("sty", "Стиль", &st, kStyleNames, isBtn ? 14 : 10)) l.style = st - 1;
            SegRow("edg", "Контур", &l.edge, {"Как у всех", "Убрать", "Свой"});
            if (l.edge == 2) SliderRow("edw", "Толщина контура", &l.edgeW, 0.5f, 8.f, "%.1f px");
            OwnSlider("rad", "Своё скругление", &l.radius, -1.f, 12.f, 0.f, 55.f, "%.0f px");
        }
        if (!deco) OwnSlider("hgt", "Своя высота", &l.height, 0.f, 56.f, 24.f, 160.f, "%.0f px");
        PctRow("wid", "Ширина", &l.width, 0.2f, 1.f);
        if (l.width < 0.995f) SegRow("sid", "Сторона", &l.side, {"Слева", "По центру", "Справа"});
        if (!own || own->act != CA_Line) {
            PctRow("txt", "Размер текста", &l.text, 0.6f, 2.f);
            SegRow("aln", "Текст", &l.align, {"Как у всех", "Слева", "По центру", "Справа"}, -1);
        }
        if (isBtn && !deco) ChoiceRow("icn", "Значок", &l.icon, kLookIconNames, kLookIconCount);
        SliderRow("gap", "Отступ сверху", &l.gap, 0.f, 80.f, "%.0f px");
        break;
    }
    case 2:
        if (!deco) OwnColorRow("cf", "Фон", &l.fillOn, l.fill);
        if (!own || own->act != CA_Line) OwnColorRow("ct", "Текст", &l.textOn, l.textCol);
        if (deco ? own->act == CA_Line : true) {
            bool was = l.edgeOn;
            OwnColorRow("ce", deco ? "Линия" : "Контур", &l.edgeOn, l.edgeCol);
            if (!deco && !was && l.edgeOn) l.edge = 2;                      // a colour of the outline means the own outline
        }
        if (!deco) OwnColorRow("ca", "Акцент (под курсором, полоска, стрелка)", &l.accOn, l.acc);
        ImGui::Dummy(ImVec2(0, 4 * S));
        PctRow("alp", "Непрозрачность", &l.alpha, 0.1f, 1.f);
        if (!deco) {
            TriRow("glo", "Свечение", &l.glow);
            TriRow("shd", "Тень", &l.shadow);
            if (isBtn) TriRow("arw", "Стрелка справа", &l.arrow);
            TriRow("bar", "Полоска слева", &l.bar);
        }
        break;
    default:
        if (own) { ButtonRows(*own); break; }
        ToggleRow("nat", "Открывать в интерфейсе игры", "После нажатия вид ZenClient выключится, а когда вы выйдете с открытого экрана, включится обратно сам", &r.native);
        ToggleRow("nah", "Показывать подсказку", "Короткое сообщение о том, что сейчас открыт экран игры. Общая настройка для всех кнопок", &g_cfg.cuiNativeHint);
        BindRow(BA_Native);
        break;
    }
}

std::string RuleWhat(const CuiElemRule& r) {
    std::string o = PlaceName(r.place);
    if (!r.label.empty()) o += "  ·  «" + r.label + "»";
    if (r.native) o += "  ·  интерфейс игры";
    if (r.order) o += "  ·  порядок " + std::to_string(r.order);
    if (r.accent) o += "  ·  акцент";
    if (r.wide) o += "  ·  широкая";
    if (!(r.look == CuiLook())) o += "  ·  свой вид";
    return o;
}

// One row with a name, a state and the editor under it. Returns true when the button on the right was confirmed.
bool RuleCard(const std::string& key, const std::string& name, const std::string& what, bool canDelete, bool canOpen = true, const char* drop = "Сбросить") {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, h = 50 * S, bw = canDelete ? 100 * S : 0.f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    const bool open = g_ruleOpen == key;
    bool hov = false, del = false;
    if (canOpen) {
        if (ImGui::InvisibleButton("##rule", ImVec2(w - bw, h))) { g_ruleOpen = open ? "" : key; g_ruleSub = 0; }
        hov = ImGui::IsItemHovered();
    }
    float hv = Anim(ImGui::GetID("hv"), hov || open ? 1.f : 0.f, 16.f);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(CardCol(hv)), CardR());
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(open ? Accent(0.6f) : Edge()), CardR());
    dl->PushClipRect(p, ImVec2(p.x + w - bw - 8 * S, p.y + h), true);
    Text(dl, F_Semi, ImVec2(p.x + 14 * S, p.y + 7 * S), C_TEXT, name.c_str());
    Text(dl, F_Small, ImVec2(p.x + 14 * S, p.y + 27 * S), C_DIM, what.c_str());
    dl->PopClipRect();
    if (canDelete) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + w - bw, p.y + 10 * S));
        std::string id = "x" + key;
        if (Button("del", Confirming(id) ? "Точно?" : drop, ImVec2(90 * S, 30 * S), Confirming(id), F_Small) && ConfirmClick(id)) del = true;
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
    ImGui::Dummy(ImVec2(w, 6 * S));
    return del;
}
void DropEmptyRules() {
    for (auto it = g_cuiRules.begin(); it != g_cuiRules.end();)
        if (it->first != g_ruleOpen && it->first != g_editKey && RuleIsDefault(it->second)) it = g_cuiRules.erase(it); else ++it;
}

// ---- "Элементы": what is on the screen now and everything that has been changed
void ElementsPage() {
    Note("Нажмите на строку, чтобы изменить элемент: вид, цвета, контур, название, место. То же самое делает режим редактора прямо в меню игры.");
    std::vector<std::string> shown;
    std::string drop;
    auto row = [&](const std::string& key, const std::string& name, UiKind kind, bool changed) {
        shown.push_back(key);
        ImGui::PushID(key.c_str());
        auto it = g_cuiRules.find(key);
        if (RuleCard(key, name, it == g_cuiRules.end() ? "Как в настройках" : RuleWhat(it->second), changed)) drop = key;
        if (g_ruleOpen == key && drop != key) { CuiElemRule& r = g_cuiRules[key]; if (r.orig.empty()) r.orig = name; ImGui::Indent(14 * S); RuleRows(r, kind, name, 0); ImGui::Unindent(14 * S); ImGui::Dummy(ImVec2(0, 6 * S)); }
        ImGui::PopID();
    };
    auto isChanged = [](const std::string& key) { auto it = g_cuiRules.find(key); return it != g_cuiRules.end() && !RuleIsDefault(it->second); };
    if (g_cfg.customUi && !g_page.empty() && g_customAnim > 0.5f) {
        SectionLabel("СЕЙЧАС В МЕНЮ ИГРЫ");
        const std::vector<UiElem> page = g_page;
        for (auto& e : page) { std::string k = ElemKey(e); if (std::find(shown.begin(), shown.end(), k) == shown.end()) row(k, e.label.empty() ? "Без названия" : e.label, e.kind, isChanged(k)); }
    }
    std::vector<std::string> rest;
    for (auto& [k, r] : g_cuiRules) if (!ButtonOfKey(k) && std::find(shown.begin(), shown.end(), k) == shown.end()) rest.push_back(k);
    if (!rest.empty()) SectionLabel("ИЗМЕНЕНО НА ДРУГИХ ЭКРАНАХ");
    for (auto& k : rest) { std::string n = g_cuiRules[k].orig; row(k, n.empty() ? "Элемент" : n, UiKind::Button, true); }
    if (shown.empty() && g_cuiPages.empty()) SectionLabel("ОТКРОЙТЕ ГЛАВНОЕ МЕНЮ ИЛИ ESC-МЕНЮ С КАСТОМНЫМ ИНТЕРФЕЙСОМ");
    if (!drop.empty()) { g_cuiRules.erase(drop); if (g_ruleOpen == drop) g_ruleOpen.clear(); ConfigMarkDirty(); }
    if (!g_cuiPages.empty()) {
        SectionLabel("ЭКРАНЫ");
        static const char* modes[] = {"Списком", "Всплывашка", "Шторка", "Панель сбоку"};
        std::string page;
        for (auto& [k, r] : g_cuiPages) {
            ImGui::PushID(k.c_str());
            if (RuleCard("pg" + k, "Экран" + (r.title.empty() ? std::string() : ": " + r.title), r.mode < 0 ? "Как в настройках" : modes[std::clamp(r.mode, 0, 3)], true, false)) page = k;
            ImGui::PopID();
        }
        if (!page.empty()) { g_cuiPages.erase(page); ConfigMarkDirty(); }
    }
    DropEmptyRules();
    bool any = !g_cuiPages.empty();
    for (auto& [k, r] : g_cuiRules) any = any || (!ButtonOfKey(k) && !RuleIsDefault(r));
    if (any) {
        ImGui::Dummy(ImVec2(0, 4 * S));
        if (Button("clrrules", Confirming("clrrules") ? "Нажмите ещё раз" : "Вернуть всё как было", ImVec2(230 * S, 36 * S), Confirming("clrrules"), F_Body) && ConfirmClick("clrrules")) {
            for (auto it = g_cuiRules.begin(); it != g_cuiRules.end();) if (ButtonOfKey(it->first)) ++it; else it = g_cuiRules.erase(it);
            g_cuiPages.clear(); g_ruleOpen.clear(); ConfigMarkDirty(); Toast("Изменения элементов удалены", TK_Info);
        }
    }
}

// ---- "Свои кнопки"
void ButtonsPage() {
    Note("Кнопка появится на первом экране главного меню или ESC-меню. Она может открыть вкладку ZenClient, включить функцию, запустить режим или загрузить конфиг. Надписи и линии помогут разделить меню.");
    int drop = 0;
    for (size_t i = 0; i < g_cuiButtons.size(); ++i) {
        CuiButton& b = g_cuiButtons[i];
        static const char* where[] = {"главное меню", "ESC-меню", "оба меню"};
        const std::string key = CuiButtonKey(b.id);
        ImGui::PushID(b.id);
        if (RuleCard(key, ButtonName(b), std::string(kActNames[b.act]) + "  ·  " + where[b.where], true, true, "Удалить")) drop = b.id;
        if (g_ruleOpen == key && drop != b.id) { ImGui::Indent(14 * S); RuleRows(g_cuiRules[key], UiKind::Button, "", b.id); ImGui::Unindent(14 * S); ImGui::Dummy(ImVec2(0, 6 * S)); }
        ImGui::PopID();
    }
    if (drop) { RemoveButton(drop); g_ruleOpen.clear(); }
    DropEmptyRules();
    if (Button("btnew", "Добавить кнопку", ImVec2(230 * S, 40 * S), true, F_Semi)) if (int id = AddButton(0)) { g_ruleOpen = CuiButtonKey(id); g_ruleSub = 3; }
    if (!g_cfg.customUi) { ImGui::Dummy(ImVec2(0, 4 * S)); Note("Кастомный интерфейс выключен: кнопки видны только вместе с ним.", true); }
}
