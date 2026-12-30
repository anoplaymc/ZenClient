// ZenClient - tabs: the search for things, the routes, the training, the overlay; and what they draw over the game.
// Included from ui.cpp inside its anonymous namespace. The logic is in guide.hpp, the game side in features_guide.inl.

std::vector<guide::Route> g_routes;          // configs\world\routes.txt
bool g_routesLoaded = false;
int g_routeSub = 0, g_routeSel = -1, g_routeAdd = 0, g_overSub = 0;
bool g_routeEdit = false, g_routeKeep = false;      // the chosen route has changed: tell the game
char g_routeText[161] = "", g_pickFind[48] = "", g_findText[48] = "";
int g_findCat = -1;
std::string g_pickOpen;                      // which list of items is open

std::string RoutesPath() { return world::Dir() + "routes.txt"; }
int RouteIndex() { for (int i = 0; i < (int)g_routes.size(); ++i) if (g_routes[i].name == g_cfg.routeName) return i; return -1; }
void RoutesChanged(bool keep) { if (!guide::RoutesSave(RoutesPath(), g_routes)) Toast("Не удалось записать маршруты на диск", TK_Error, TC_Game); g_routeEdit = true; g_routeKeep = keep; }
std::string FreeRouteName(const std::string& want) {
    auto used = [](const std::string& n) { return std::any_of(g_routes.begin(), g_routes.end(), [&](auto& r) { return r.name == n; }); };
    std::string n = want.empty() ? "Маршрут" : want;
    if (!used(n)) return n;
    for (int i = 2;; ++i) if (std::string t = n + " " + std::to_string(i); !used(t)) return t;
}
bool RouteAdd(guide::Route r) {
    if ((int)g_routes.size() >= guide::kMaxRoutes) { Toast("Маршрутов уже 40: удалите лишние", TK_Warning, TC_Game); return false; }
    r.name = FreeRouteName(r.name);
    g_cfg.routeName = r.name; ConfigMarkDirty();
    g_routes.push_back(std::move(r));
    g_routeSel = -1;
    RoutesChanged(false);
    return true;
}
bool StepAdd(const guide::Step& s) {
    int k = RouteIndex();
    if (k < 0) { guide::Route r; r.name = "Мой маршрут"; if (!RouteAdd(r)) return false; k = RouteIndex(); }
    if ((int)g_routes[k].steps.size() >= guide::kMaxSteps) { Toast("В маршруте уже 60 шагов", TK_Warning, TC_Game); return false; }
    g_routes[k].steps.push_back(s);
    RoutesChanged(true);
    return true;
}
guide::Step ItemStep(int item) { guide::Step s; s.kind = guide::SK_Item; s.item = kGameItems[item].key; return s; }

// The game side always has the chosen route and what a run begins with.
void GuideSync() {
    if (!g_routesLoaded) {
        g_routesLoaded = true;
        std::string text;
        if (ReadFileU8(RoutesPath(), text)) g_routes = guide::RoutesParse(text);
    }
    static std::string sent = "\n";
    if (sent != g_cfg.routeName || g_routeEdit) {
        int k = RouteIndex();
        ActionRoute(k < 0 ? guide::Route() : g_routes[k], sent == g_cfg.routeName && g_routeKeep);
        sent = g_cfg.routeName; g_routeEdit = false;
    }
    static std::string kitWas = "\n";
    std::string now = std::to_string(g_cfg.kitOn) + std::to_string(g_cfg.kitDay) + g_cfg.kitItem + "\n" + g_cfg.kitMark;
    if (now != kitWas) { kitWas = now; ActionKit({g_cfg.kitOn, g_cfg.kitDay, guide::ItemOfKey(g_cfg.kitItem), g_cfg.kitMark}); }
}

ImU32 GuideCol() { return g_cfg.guideAccent ? Accent() : Col3(g_cfg.guideCol); }
std::string FloorText(float dy) { return dy > 2.f ? "выше" : dy < -2.f ? "ниже" : ""; }
std::string DistText(float d, float dy) { char b[48]; std::string f = FloorText(dy); snprintf(b, sizeof b, "%.0f м%s%s", d, f.empty() ? "" : " · ", f.c_str()); return b; }

// Several buttons side by side over the whole width; returns the pressed one.
int ButtonLine(const char* id, std::initializer_list<const char*> names, int primary = -1) {
    float w = ImGui::GetContentRegionAvail().x, gap = 8 * S;
    int n = (int)names.size(), cols = std::clamp((int)((w + gap) / (150 * S + gap)), 1, n), k = 0, hit = -1;
    float cw = (w - gap * (cols - 1)) / cols, h = 36 * S;
    ImVec2 p = ImGui::GetCursorScreenPos();
    for (const char* t : names) {
        char b[24]; snprintf(b, sizeof b, "%s%d", id, k);
        ImGui::SetCursorScreenPos(ImVec2(p.x + (k % cols) * (cw + gap), p.y + (k / cols) * (h + gap)));
        if (Button(b, t, ImVec2(cw, h), k == primary, TextSize(F_Body, t).x < cw - 12 * S ? F_Body : F_Small)) hit = k;
        ++k;
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + ((n + cols - 1) / cols) * (h + gap)));
    ImGui::Dummy(ImVec2(w, 2 * S));
    return hit;
}

// All the items with a search; returns the clicked one.
int ItemGrid(const char* id, const std::string& chosen) {
    static const std::vector<std::string> folded = [] { std::vector<std::string> v; for (auto& d : kGameItems) v.push_back(FoldCase(d.name) + "\n" + FoldCase(d.en)); return v; }();
    ImGui::PushID(id);
    float w = ImGui::GetContentRegionAvail().x, gap = 6 * S;
    InputField("##pf", "Найти предмет", g_pickFind, sizeof g_pickFind, w, 36 * S);
    ImGui::Dummy(ImVec2(0, 2 * S));
    const std::string find = FoldCase(g_pickFind);
    const int cols = std::clamp((int)((w + gap) / (212 * S)), 1, 4);
    const ImVec2 cell((w - gap * (cols - 1)) / cols, 34 * S), p = ImGui::GetCursorScreenPos();
    int n = 0, hit = -1;
    for (int i = 0; i < kGameItemCount; ++i) {
        if (!find.empty() && folded[i].find(find) == std::string::npos) continue;
        ImGui::SetCursorScreenPos(ImVec2(p.x + (n % cols) * (cell.x + gap), p.y + (n / cols) * (cell.y + gap)));
        if (ItemCell(i, cell, chosen == kGameItems[i].key, true)) hit = i;
        ++n;
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + (n + cols - 1) / cols * (cell.y + gap)));
    ImGui::Dummy(ImVec2(w, 4 * S));
    if (!n) Note("Такого предмета нет.");
    return hit;
}
// A setting that holds an item: its name, a button that opens the list, a cross.
void ItemRow(const char* id, const char* title, std::string* key) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x, h = RowH(46), pad = 14 * S, bw = 34 * S, vw = std::clamp(w * 0.5f, 110 * S, 260 * S);
    ImVec2 p = ImGui::GetCursorScreenPos();
    int i = guide::ItemOfKey(*key);
    const bool open = g_pickOpen == id;
    Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, open, 11.f);
    ImGui::PushID(id);
    float x = p.x + w - 8 * S - vw;
    ImGui::SetCursorScreenPos(ImVec2(x, p.y + 6 * S));
    if (Button("pick", open ? "Закрыть" : i < 0 ? "Выбрать" : kGameItems[i].name, ImVec2(i < 0 ? vw : vw - bw - 6 * S, h - 12 * S), i >= 0 && !open, F_Small)) { g_pickOpen = open ? "" : id; g_pickFind[0] = 0; }
    if (i >= 0) {
        ImVec2 xp(p.x + w - 8 * S - bw, p.y + 6 * S);
        ImGui::SetCursorScreenPos(xp);
        if (Button("none", "", ImVec2(bw, h - 12 * S), false)) { key->clear(); ConfigMarkDirty(); }
        DrawIcon(dl, IC_CROSS, ImVec2(xp.x + bw * 0.5f, xp.y + (h - 12 * S) * 0.5f), 9 * S, A(C_DIM));
    }
    ImGui::PopID();
    TextFit(dl, F_Body, ImVec2(p.x + pad, p.y + (h - F_Body->FontSize) * 0.5f), C_TEXT, title, x - p.x - pad - 8 * S);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
    ImGui::Dummy(ImVec2(w, RowGap()));
    if (open) if (int k = ItemGrid(id, *key); k >= 0) { *key = kGameItems[k].key; g_pickOpen.clear(); ConfigMarkDirty(); }
}

// ================================================================== search
void TabFind() {
    std::vector<guide::Thing> things; guide::Target tg; bool live;
    { std::lock_guard<std::mutex> lk(guide::g_guide.m); things = guide::g_guide.things; tg = guide::g_guide.target; live = guide::g_guide.live; }
    float w = ImGui::GetContentRegionAvail().x;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (!live) Note("Начните забег: здесь появится список всего, что лежит на уровне, с расстоянием до каждого предмета.", true);
    InputField("##fdtext", "Поиск: молоток, ключ, key…", g_findText, sizeof g_findText, w, 38 * S);
    ImGui::Dummy(ImVec2(0, 2 * S));
    ImVec2 p = ImGui::GetCursorScreenPos();
    float x = 0, y = 0, ch = 30 * S, gap = 6 * S;
    for (int c = -1; c < IT_Count; ++c) {
        const char* name = c < 0 ? "Все" : kItemCats[c];
        float cw = TextSize(F_Small, name).x + 24 * S;
        if (x > 0 && x + cw > w) { x = 0; y += ch + gap; }
        char id[16]; snprintf(id, sizeof id, "fdc%d", c + 1);
        ImGui::SetCursorScreenPos(ImVec2(p.x + x, p.y + y));
        if (Button(id, name, ImVec2(cw, ch), g_findCat == c, F_Small)) g_findCat = c;
        x += cw + gap;
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + y + ch));
    ImGui::Dummy(ImVec2(w, 8 * S));
    if (tg.manual) {
        std::string t = "Проводник ведёт к предмету «" + tg.name + "»" + (tg.missing ? ", но сейчас его не видно на уровне." : ".");
        Note(t.c_str(), true);
        if (Button("fdoff", "Больше не вести", ImVec2(190 * S, 36 * S), false, F_Body)) ActionGuide(GA_FindOff);
        ImGui::Dummy(ImVec2(0, 4 * S));
    }
    if (!live) return;
    const std::string find = FoldCase(g_findText);
    int shown = 0;
    float floor; { std::lock_guard<std::mutex> lk(world::g_world.m); floor = world::g_world.me.y; }
    for (size_t k = 0; k < things.size(); ++k) {
        auto& t = things[k];
        if (g_findCat >= 0 && t.cat != g_findCat) continue;
        const std::string name = t.item >= 0 ? kGameItems[t.item].name : t.label;
        if (!find.empty() && FoldCase((name + "\n" + t.label).c_str()).find(find) == std::string::npos) continue;
        ++shown;
        const float h = 48 * S, bw = 104 * S, aw = 34 * S, pad = 12 * S;
        const bool aimed = tg.manual && tg.name == name;
        ImVec2 q = ImGui::GetCursorScreenPos();
        ImGui::PushID(5000 + (int)k);
        ImGui::SetNextItemAllowOverlap();
        const bool lead = ImGui::InvisibleButton("##lead", ImVec2(w, h));
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        Card(dl, q, ImVec2(q.x + w, q.y + h), hv, aimed, 11.f);
        dl->AddCircleFilled(ImVec2(q.x + 18 * S, q.y + h * 0.5f), 4.5f * S, A(Col3(g_cfg.espCatCol[std::clamp(t.cat, 0, (int)IT_Count - 1)])), 12);
        TextFit(dl, F_Semi, ImVec2(q.x + 32 * S, q.y + 7 * S), aimed ? Accent() : C_TEXT, name, w - bw - aw - 62 * S);
        TextFit(dl, F_Small, ImVec2(q.x + 32 * S, q.y + 27 * S), C_DIM, DistText(t.dist, t.p.y - floor), w - bw - aw - 62 * S);
        ImGui::SetCursorScreenPos(ImVec2(q.x + w - pad - bw, q.y + 8 * S));
        const bool jump = Button("go", "Перенести", ImVec2(bw, h - 16 * S), false, F_Small);
        ImGui::SetCursorScreenPos(ImVec2(q.x + w - pad - bw - 6 * S - aw, q.y + 8 * S));
        const bool add = t.item >= 0 && Button("add", "+", ImVec2(aw, h - 16 * S), false);
        ImGui::PopID();
        if (jump) ActionWorld(WA_Goto, t.p.x, t.p.y, t.p.z);
        else if (add) { if (StepAdd(ItemStep(t.item))) Toast("В маршрут «" + g_cfg.routeName + "»: " + name, TK_Success, TC_Game); }
        else if (lead) ActionGuide(aimed ? GA_FindOff : GA_Find, t.item, t.item < 0 ? t.label : std::string());
        ImGui::SetCursorScreenPos(ImVec2(q.x, q.y + h));
        ImGui::Dummy(ImVec2(w, 2 * S));
    }
    if (!shown) Note(things.empty() ? "Список собирается: это занимает до трёх секунд." : "Ничего не нашлось.");
    Note("Нажмите на строку — проводник приведёт к предмету. «Перенести» ставит вас рядом, если вы уже ходили там. «+» добавляет предмет в маршрут. Спрятанное в закрытых ящиках игра может не показывать.");
}

// ================================================================== route
void RouteSteps() {
    Config& c = g_cfg;
    int cur; bool live; std::vector<guide::Thing> things;
    { std::lock_guard<std::mutex> lk(guide::g_guide.m); cur = guide::g_guide.cur; live = guide::g_guide.live; if (live) things = guide::g_guide.things; }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x;
    ToggleRow("rton", "Вести по маршруту", "Панель на экране и проводник к текущему шагу", &c.routeOn);
    int k = RouteIndex();
    if (!g_routes.empty()) {
        std::vector<const char*> names; for (auto& r : g_routes) names.push_back(r.name.c_str());
        int v = std::max(0, k);
        if (k < 0) names.insert(names.begin(), "не выбран");
        if (ChoiceRow("rtsel", "Маршрут", &v, names.data(), (int)names.size())) { int to = k < 0 ? v - 1 : v; if (to >= 0) { c.routeName = g_routes[to].name; ConfigMarkDirty(); } g_routeSel = -1; }
    } else Note("Маршрут — это список шагов: взять предмет, прийти на место, что-то сделать. Клиент показывает текущий шаг, ведёт к нему стрелкой и сам переходит к следующему.", true);
    k = RouteIndex();
    if (k >= 0) {
        std::string name = g_routes[k].name;
        if (TextRow("rtname", "Название", &name, "название")) {
            name = guide::Clean(name, 60);
            if (!name.empty() && name != c.routeName) { std::string free = FreeRouteName(name); g_routes[k].name = c.routeName = free; RoutesChanged(true); }
        }
    }
    switch (ButtonLine("rtb", {"Новый", "Копировать текст", "Вставить из буфера", Confirming("rtdel") ? "Точно удалить?" : "Удалить"})) {
    case 0: RouteAdd({"Маршрут", {}}); break;
    case 1: if (k >= 0) { ImGui::SetClipboardText(guide::RouteText(g_routes[k]).c_str()); Toast("Маршрут скопирован: его можно отправить другу", TK_Success, TC_Game); } break;
    case 2: {
        const char* clip = ImGui::GetClipboardText();
        auto got = guide::RoutesParse(clip ? std::string(clip).substr(0, 200000) : "");
        if (got.empty()) Toast("В буфере обмена нет маршрута", TK_Warning, TC_Game);
        else { for (auto& r : got) if (!RouteAdd(r)) break; Toast("Маршрут добавлен: " + c.routeName, TK_Success, TC_Game); }
        break;
    }
    case 3: if (k >= 0 && ConfirmClick("rtdel")) { g_routes.erase(g_routes.begin() + k); c.routeName = g_routes.empty() ? "" : g_routes[std::max(0, k - 1)].name; ConfigMarkDirty(); g_routeSel = -1; RoutesChanged(false); } break;
    }
    SectionLabel("ГОТОВЫЕ НАБОРЫ");
    int tpl = ButtonLine("rtt", {"Главная дверь", "Машина", "Дробовик", "Всё, что лежит"});
    if (tpl >= 0 && tpl < guide::TemplateCount()) RouteAdd(guide::Template(tpl));
    if (tpl == 3) {
        guide::Route r; r.name = "Всё, что лежит";
        for (auto& t : things) if (t.item >= 0 && (int)r.steps.size() < guide::kMaxSteps && std::none_of(r.steps.begin(), r.steps.end(), [&](auto& s) { return s.item == kGameItems[t.item].key; })) r.steps.push_back(ItemStep(t.item));
        if (r.steps.empty()) Toast("Работает во время забега: собирает предметы, которые лежат на уровне", TK_Info, TC_Game); else RouteAdd(r);
    }
    k = RouteIndex();
    if (k < 0) { Note("Наборы составлены по обычной Granny. Порядок и состав поменяйте под свою версию и сложность."); return; }

    // ---- the steps
    SectionLabel("ШАГИ");
    guide::Route& r = g_routes[k];
    const int n = (int)r.steps.size();
    cur = std::min(cur, n);
    if (live && n) switch (ButtonLine("rtgo", {"← Назад", "Дальше →", "Сначала"})) {
        case 0: ActionGuide(GA_Prev); break;
        case 1: ActionGuide(GA_Next); break;
        case 2: ActionGuide(GA_Jump, 0); break;
    }
    if (!n) Note("Шагов пока нет: добавьте их ниже.");
    int from = -1, to = -1, drop = -1;
    if (g_routeSel >= n) g_routeSel = -1;
    for (int i = 0; i < n; ++i) {
        guide::Step& s = r.steps[i];
        const bool now = live && i == cur, done = live && i < cur, sel = i == g_routeSel;
        const std::string name = guide::StepName(s), sub = s.kind == guide::SK_Item ? s.text : s.kind == guide::SK_Place ? "Место" : "Заметка";
        const float h = sub.empty() ? 40 * S : 50 * S;
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushID(6000 + i);
        if (ImGui::InvisibleButton("##step", ImVec2(w, h))) g_routeSel = sel ? -1 : i;
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        Card(dl, p, ImVec2(p.x + w, p.y + h), hv, now || sel, 11.f);
        char num[8]; snprintf(num, sizeof num, "%d", i + 1);
        ImVec2 o(p.x + 24 * S, p.y + h * 0.5f), ts = TextSize(F_Small, num);
        dl->AddCircleFilled(o, 12 * S, A(now ? Accent() : RGBA(255, 255, 255, 0.07f)), 24);
        if (done) DrawIcon(dl, IC_CHECK, o, 6 * S, A(Accent()));
        else Text(dl, F_Small, ImVec2(o.x - ts.x * 0.5f, o.y - ts.y * 0.5f), now ? OnAccent() : C_DIM, num);
        TextFit(dl, F_Semi, ImVec2(p.x + 46 * S, sub.empty() ? p.y + (h - F_Semi->FontSize) * 0.5f : p.y + 8 * S), done ? C_DIM : C_TEXT, name, w - 60 * S);
        if (!sub.empty()) TextFit(dl, F_Small, ImVec2(p.x + 46 * S, p.y + 28 * S), C_DIM, sub, w - 60 * S);
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
        ImGui::Dummy(ImVec2(w, 0));
        if (sel) {
            if (TextRow("txt", s.kind == guide::SK_Item ? "Пояснение" : "Текст", &s.text, "например: в шкафу наверху")) { s.text = guide::Clean(s.text, 160); if (s.kind == guide::SK_Note && s.text.empty()) s.text = "Заметка"; RoutesChanged(true); }
            switch (ButtonLine("sb", {"Сделать текущим", "Выше", "Ниже", "Удалить шаг"})) {
            case 0: ActionGuide(GA_Jump, i); break;
            case 1: if (i > 0) { from = i; to = i - 1; } break;
            case 2: if (i + 1 < n) { from = i; to = i + 1; } break;
            case 3: drop = i; break;
            }
        }
        ImGui::PopID();
    }
    if (from >= 0) { std::swap(r.steps[from], r.steps[to]); g_routeSel = to; RoutesChanged(true); }
    if (drop >= 0) { r.steps.erase(r.steps.begin() + drop); g_routeSel = -1; RoutesChanged(true); }
    if (n > 2 && live && Button("rtsort", "Кратчайший путь", ImVec2(200 * S, 36 * S), false, F_Body)) {
        // only the steps whose place is known now change their places among themselves
        std::vector<int> at; std::vector<world::P3> ps;
        for (int i = cur; i < (int)r.steps.size(); ++i) {
            if (r.steps[i].kind == guide::SK_Place) { at.push_back(i); ps.push_back(r.steps[i].p); }
            else if (r.steps[i].kind == guide::SK_Item) for (auto& t : things) if (t.item >= 0 && r.steps[i].item == kGameItems[t.item].key) { at.push_back(i); ps.push_back(t.p); break; }
        }
        world::P3 me; { std::lock_guard<std::mutex> lk(world::g_world.m); me = world::g_world.me; }
        std::vector<guide::Step> was = r.steps;
        auto o = guide::ShortWay(me, ps);
        for (size_t i = 0; i < o.size(); ++i) r.steps[at[i]] = was[at[o[i]]];
        RoutesChanged(true); g_routeSel = -1;
        Toast("Шаги упорядочены по расстоянию: " + std::to_string(o.size()), TK_Success, TC_Game);
    }
    ImGui::Dummy(ImVec2(0, 4 * S));

    // ---- a new step
    SectionLabel("ДОБАВИТЬ ШАГ");
    SegRow("rtadd", nullptr, &g_routeAdd, {"Предмет", "Место", "Заметка"});
    if (g_routeAdd == 0) { if (int i = ItemGrid("rtitems", ""); i >= 0) StepAdd(ItemStep(i)); return; }
    InputField("##rttext", g_routeAdd == 1 ? "Название места: выход, сейф…" : "Что сделать: открыть сейф, выключить ток…", g_routeText, sizeof g_routeText, w, 38 * S);
    ImGui::Dummy(ImVec2(0, 4 * S));
    auto add = [&](int kind, const std::string& text, world::P3 at) { guide::Step s; s.kind = kind; s.text = guide::Clean(text, 160); s.p = at; if (StepAdd(s)) g_routeText[0] = 0; };
    if (g_routeAdd == 2) {
        if (Button("rtnote", "Добавить заметку", ImVec2(200 * S, 36 * S), true, F_Body)) { if (guide::Clean(g_routeText, 160).empty()) Toast("Сначала напишите текст заметки", TK_Info, TC_Game); else add(guide::SK_Note, g_routeText, {}); }
        return;
    }
    world::P3 me; bool there; std::vector<world::Mark> marks;
    { std::lock_guard<std::mutex> lk(world::g_world.m); me = world::g_world.me; there = world::g_world.live; marks = world::g_world.marks; }
    if (Button("rthere", "Место, где я стою", ImVec2(200 * S, 36 * S), true, F_Body)) { if (there) add(guide::SK_Place, g_routeText, me); else Toast("Работает только во время забега", TK_Info, TC_Game); }
    ImGui::Dummy(ImVec2(0, 4 * S));
    if (!marks.empty()) SectionLabel("ИЛИ МЕТКА С КАРТЫ");
    for (size_t i = 0; i < marks.size(); ++i) {
        ImGui::PushID(6500 + (int)i);
        if (Button("mk", marks[i].name.c_str(), ImVec2(w, 34 * S), false, F_Body)) add(guide::SK_Place, g_routeText[0] ? g_routeText : marks[i].name, marks[i].p);
        ImGui::PopID();
    }
}

void TabRoute() {
    Config& c = g_cfg;
    SegRow("rtsub", nullptr, &g_routeSub, {"Шаги", "Проводник", "Панель", "Поведение"});
    if (g_routeSub == 0) { RouteSteps(); return; }
    if (g_routeSub == 1) {
        ToggleRow("gdon", "Проводник", "Показывает, где цель: шаг маршрута или предмет из «Поиска»", &c.guideOn);
        SegRow("gdst", "Вид", &c.guideStyle, {"Метка и стрелка", "Только стрелка", "Только метка"});
        ToggleRow("gdnm", "Название цели", nullptr, &c.guideName, true);
        ToggleRow("gdds", "Расстояние и этаж", nullptr, &c.guideDist, true);
        ToggleRow("gdln", "Линия к цели", nullptr, &c.guideLine, true);
        ToggleRow("gdac", "Цветом акцента", nullptr, &c.guideAccent, true);
        if (!c.guideAccent) ColorRow("gdcl", "Цвет", c.guideCol);
        PctRow("gdsz", "Размер", &c.guideSize, 0.6f, 2.f);
        PctRow("gdal", "Непрозрачность", &c.guideAlpha, 0.2f, 1.f);
        PctRow("gdrg", "Стрелка от центра экрана", &c.guideRing, 0.06f, 0.42f);
        SectionLabel("КЛАВИША"); BindRow(BA_Guide);
    } else if (g_routeSub == 2) {
        ToggleRow("rpon", "Панель маршрута", "Текущий и следующие шаги в углу экрана", &c.routePanel);
        SegRow("rpps", "Угол", &c.routePos, {"Слева вверху", "Справа вверху", "Слева внизу", "Справа внизу"});
        { float v = (float)c.routeNext; if (SliderRow("rpnx", "Сколько шагов показывать дальше", &v, 0.f, 8.f, "%.0f")) c.routeNext = (int)std::lround(v); }
        ToggleRow("rptx", "Пояснения к шагам", nullptr, &c.routeTexts, true);
        ToggleRow("rpct", "Название и счётчик шагов", nullptr, &c.routeCount, true);
        PctRow("rpsc", "Размер", &c.routeScale, 0.7f, 1.8f);
        PctRow("rpal", "Плотность фона", &c.routeAlpha);
        SliderRow("rpoy", "Отступ от края", &c.routeOffY, 0.f, 600.f, "%.0f px");
    } else {
        ToggleRow("rtau", "Переходить самому", "Предмет в руках или вы на месте — шаг выполнен", &c.routeAuto);
        if (c.routeAuto) {
            ToggleRow("rtea", "Засчитывать взятое заранее", "Предмет, который вы брали раньше его очереди, не понадобится искать снова", &c.routeEarly);
            SliderRow("rtrc", "Место достигнуто за", &c.routeReach, 1.f, 6.f, "%.1f м");
        }
        ToggleRow("rttl", "Сообщать о каждом шаге", nullptr, &c.routeTell);
        SectionLabel("КЛАВИШИ"); BindRow(BA_StepNext); BindRow(BA_StepBack);
        Note("Заметки переключаются только клавишей или кнопкой: клиент не знает, сделали ли вы то, что в них написано.");
    }
}

// ================================================================== training
void TabTrain() {
    Config& c = g_cfg;
    bool has[3], live; int item[3];
    { std::lock_guard<std::mutex> lk(guide::g_guide.m); live = guide::g_guide.live; for (int i = 0; i < 3; ++i) { has[i] = guide::g_guide.moment[i]; item[i] = guide::g_guide.momentItem[i]; } }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x;
    SectionLabel("МОМЕНТЫ");
    Note("Сохраните сложное место и повторяйте его сколько угодно: момент помнит, где стоите вы и враги и что у вас в руках. Двери, замки и использованные предметы он не возвращает.");
    for (int i = 0; i < 3; ++i) {
        const float h = 52 * S, bw = 96 * S, pad = 10 * S;
        ImVec2 p = ImGui::GetCursorScreenPos();
        const bool on = c.momentSlot == i;
        ImGui::PushID(7000 + i);
        ImGui::SetNextItemAllowOverlap();
        const bool pick = ImGui::InvisibleButton("##slot", ImVec2(w, h));
        float hv = Anim(ImGui::GetID("hv"), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
        Card(dl, p, ImVec2(p.x + w, p.y + h), hv, on, 11.f);
        ImGui::SetCursorScreenPos(ImVec2(p.x + w - pad - bw, p.y + 9 * S));
        const bool load = Button("load", "Вернуться", ImVec2(bw, h - 18 * S), has[i], F_Small);
        ImGui::SetCursorScreenPos(ImVec2(p.x + w - pad - 2 * bw - 6 * S, p.y + 9 * S));
        const bool save = Button("save", "Сохранить", ImVec2(bw, h - 18 * S), false, F_Small);
        ImGui::PopID();
        std::string t = "Момент " + std::to_string(i + 1), s = !has[i] ? "пусто" : item[i] >= 0 && item[i] < kGameItemCount ? std::string("в руках: ") + kGameItems[item[i]].name : "руки пустые";
        TextFit(dl, F_Semi, ImVec2(p.x + 16 * S, p.y + 9 * S), on ? Accent() : C_TEXT, on ? t + "  ·  на клавишах" : t, w - 2 * bw - 50 * S);
        TextFit(dl, F_Small, ImVec2(p.x + 16 * S, p.y + 30 * S), C_DIM, s, w - 2 * bw - 50 * S);
        if (load) ActionGuide(GA_MomentLoad, i); else if (save) ActionGuide(GA_MomentSave, i); else if (pick) { c.momentSlot = i; ConfigMarkDirty(); }
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h));
        ImGui::Dummy(ImVec2(w, 2 * S));
    }
    ToggleRow("mofo", "Возвращать врагов", nullptr, &c.momentFoes, true);
    ToggleRow("moit", "Возвращать предмет в руки", nullptr, &c.momentItem, true);
    BindRow(BA_MomentSave); BindRow(BA_MomentLoad);

    SectionLabel("КОГДА ВАС ПОЙМАЛИ");
    SegRow("caac", nullptr, &c.caughtAct, {"Как в игре", "Restart Run сразу", "К моменту"});
    if (c.caughtAct == 2) Note("Игра начнёт следующий день, и как только вы сможете ходить, клиент перенесёт вас в выбранный момент.");

    SectionLabel("БЫСТРЫЕ ПРЕДМЕТЫ");
    for (int i = 0; i < kSlots; ++i) {
        char id[8], name[40]; snprintf(id, sizeof id, "slot%d", i);
        int vk = c.binds[BA_Slot1 + i];
        snprintf(name, sizeof name, "%d  ·  %s", i + 1, vk ? KeyName(vk).c_str() : "без клавиши");
        ItemRow(id, name, &c.slotItem[i]);
        if (!c.slotItem[i].empty() || vk) BindRow(BA_Slot1 + i);
    }

    SectionLabel("СТАРТ ЗАБЕГА");
    ToggleRow("kton", "Начинать по-своему", "Как только персонаж встал, клиент сам выдаст предмет и перенесёт на метку", &c.kitOn);
    if (c.kitOn) {
        ItemRow("ktit", "Предмет в руки", &c.kitItem);
        std::vector<world::Mark> marks;
        { std::lock_guard<std::mutex> lk(world::g_world.m); marks = world::g_world.marks; }
        std::vector<std::string> names{"Не переносить"}; int v = 0;
        for (auto& m : marks) { names.push_back(m.name); if (m.name == c.kitMark) v = (int)names.size() - 1; }
        if (!c.kitMark.empty() && !v) { names.push_back(c.kitMark); v = (int)names.size() - 1; }
        std::vector<const char*> ptr; for (auto& s : names) ptr.push_back(s.c_str());
        if (ChoiceRow("ktmk", "Метка", &v, ptr.data(), (int)ptr.size())) { c.kitMark = v ? names[v] : ""; ConfigMarkDirty(); }
        ToggleRow("ktdy", "И на каждый новый день", nullptr, &c.kitDay, true);
        if (marks.empty()) Note("Метки ставятся на вкладке «Карта» во время забега.");
    }
    if (!live) Note("Моменты и предметы работают во время забега. В режимах игры старт и действие после поимки отключены.");
}

// ================================================================== overlay: crosshair, keys, speed
void DrawCross(ImDrawList* dl, ImVec2 o) {
    const Config& c = g_cfg;
    const float r = std::round(c.crossSize * S), t = std::max(1.f, std::round(c.crossThick * S)), g = std::round(c.crossGap * S);
    ImU32 col = A(WithAlpha(c.crossAccent ? Accent() : Col3(c.crossCol), c.crossAlpha)), dark = A(RGBA(0, 0, 0, 0.75f * c.crossAlpha));
    o = ImVec2(std::floor(o.x), std::floor(o.y));
    auto bar = [&](float x0, float y0, float x1, float y1, bool out) { ImVec2 a(o.x + x0, o.y + y0), b(o.x + x1, o.y + y1); if (out) dl->AddRectFilled(ImVec2(a.x - 1, a.y - 1), ImVec2(b.x + 1, b.y + 1), dark); else dl->AddRectFilled(a, b, col); };
    const float h0 = -std::floor(t * 0.5f), h1 = h0 + t;
    for (int pass = c.crossOutline ? 0 : 1; pass < 2; ++pass) {
        const bool out = pass == 0; ImU32 k = out ? dark : col; const float tt = out ? t + 2 : t;
        switch (c.crossStyle) {
        case 0: case 3:
            bar(-g - r, h0, -g, h1, out); bar(g, h0, g + r, h1, out); bar(h0, g, h1, g + r, out);
            if (c.crossStyle == 0) bar(h0, -g - r, h1, -g, out);
            break;
        case 1: dl->AddCircleFilled(o, std::max(1.5f, r * 0.5f) + (out ? 1.f : 0.f), k, 24); break;
        case 2: dl->AddCircle(o, r + g, k, 48, tt); break;
        case 4: dl->AddRect(ImVec2(o.x - r - g, o.y - r - g), ImVec2(o.x + r + g, o.y + r + g), k, 0, 0, tt); break;
        case 5: for (int q = 0; q < 4; ++q) { float x = q & 1 ? 0.7071f : -0.7071f, y = q & 2 ? 0.7071f : -0.7071f; dl->AddLine(ImVec2(o.x + x * g, o.y + y * g), ImVec2(o.x + x * (g + r), o.y + y * (g + r)), k, tt); } break;
        }
        if (c.crossDot && c.crossStyle != 1) dl->AddCircleFilled(o, std::max(1.f, t * 0.6f) + (out ? 1.f : 0.f), k, 16);
    }
}

// Draws the keys with the top left corner at p (dl may be null: only the size).
ImVec2 DrawKeys(ImDrawList* dl, ImVec2 p, bool real) {
    const Config& c = g_cfg;
    const float k = 34 * S * c.keysScale, gap = 4 * S * c.keysScale;
    struct Key1 { int vk; const char* name; float x, y, w, h; };
    std::vector<Key1> v;
    static char own[16][2];
    float y = 0, wide = 3 * k + 2 * gap;
    if (c.keysMove) { v.push_back({'W', "W", k + gap, 0, k, k}); v.push_back({'A', "A", 0, k + gap, k, k}); v.push_back({'S', "S", k + gap, k + gap, k, k}); v.push_back({'D', "D", 2 * (k + gap), k + gap, k, k}); y = 2 * (k + gap); }
    const float half = (wide - gap) * 0.5f, low = k * 0.72f;
    if (c.keysExtra) {
        v.push_back({VK_SPACE, "Space", 0, y, wide, low}); y += low + gap;
        v.push_back({VK_SHIFT, "Shift", 0, y, half, low}); v.push_back({VK_CONTROL, "Ctrl", half + gap, y, half, low}); y += low + gap;
    }
    if (c.keysMouse) { v.push_back({VK_LBUTTON, "ЛКМ", 0, y, half, low}); v.push_back({VK_RBUTTON, "ПКМ", half + gap, y, half, low}); y += low + gap; }
    int n = 0;
    for (char ch : c.keysOwn) {
        if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')) || n >= 9) continue;
        own[n][0] = ch; own[n][1] = 0;
        v.push_back({ch, own[n], (n % 3) * (k + gap), y + (n / 3) * (k + gap), k, k}); ++n;
    }
    if (n) y += ((n + 2) / 3) * (k + gap);
    ImVec2 size(wide, std::max(0.f, y - gap));
    if (!dl) return size;
    for (auto& q : v) {
        const bool down = real ? (GetAsyncKeyState(q.vk) & 0x8000) != 0 : q.vk == 'W' || q.vk == VK_SHIFT;
        char id[16]; snprintf(id, sizeof id, "##ks%d%d", q.vk, real);
        float t = Anim(id, down ? 1.f : 0.f, 26.f);
        ImVec2 a(p.x + q.x, p.y + q.y), b(a.x + q.w, a.y + q.h);
        ImU32 mark = c.keysAccent ? Accent() : Col3(c.keysCol);
        float r = std::min(c.keysRad * S * c.keysScale, q.h * 0.5f);
        ImU32 ink = LerpCol(RGBA(225, 228, 234), IM_COL32_WHITE, t);
        if (c.keysLook == 0) {
            dl->AddRectFilled(a, b, A(WithAlpha(LerpCol(RGBA(10, 12, 16), mark, t), c.keysAlpha)), r);
            float luma = (0.3f * (mark & 255) + 0.59f * (mark >> 8 & 255) + 0.11f * (mark >> 16 & 255)) / 255.f;
            if (luma > 0.6f) ink = LerpCol(ink, RGBA(12, 14, 18), t);
        } else if (c.keysLook == 1) {
            dl->AddRectFilled(a, b, A(WithAlpha(mark, 0.35f * t * c.keysAlpha)), r);
            dl->AddRect(a, b, A(WithAlpha(LerpCol(RGBA(255, 255, 255, 0.55f), mark, t), c.keysAlpha)), r, 0, 1.6f * S);
        } else ink = LerpCol(RGBA(255, 255, 255, 0.35f), mark, t);
        float fs = std::min(F_Semi->FontSize * c.keysScale, q.h * 0.62f);
        ImVec2 ts = F_Semi->CalcTextSizeA(fs, FLT_MAX, 0, q.name);
        if (ts.x > q.w - 4 * S) { fs *= (q.w - 4 * S) / ts.x; ts = F_Semi->CalcTextSizeA(fs, FLT_MAX, 0, q.name); }
        ImVec2 at((a.x + b.x - ts.x) * 0.5f, (a.y + b.y - ts.y) * 0.5f);
        if (c.keysLook) dl->AddText(F_Semi, fs, ImVec2(at.x + 1, at.y + 1), A(RGBA(0, 0, 0, 0.6f * c.keysAlpha)), q.name);
        dl->AddText(F_Semi, fs, at, A(WithAlpha(ink, std::max(0.4f, c.keysAlpha))), q.name);
    }
    return size;
}

// The speed, centred at x, from y down; returns the height.
float DrawSpeed(ImDrawList* dl, float x, float y, float speed, float top) {
    const Config& c = g_cfg;
    static float shown = 0.f;
    shown = Approach(shown, speed, 14.f);
    ImU32 col = c.speedAccent ? Accent() : Col3(c.speedCol);
    const float k = c.speedScale, fs = F_Title->FontSize * k, ss = F_Small->FontSize * k;
    char b[32]; snprintf(b, sizeof b, "%.1f", shown);
    ImVec2 a = F_Title->CalcTextSizeA(fs, FLT_MAX, 0, b), u = F_Small->CalcTextSizeA(ss, FLT_MAX, 0, " м/с");
    float x0 = x - (a.x + u.x) * 0.5f, h = a.y;
    auto put = [&](ImFont* f, float size, ImVec2 p, ImU32 cc, const char* t) { dl->AddText(f, size, ImVec2(p.x + 1, p.y + 1), A(RGBA(0, 0, 0, 0.7f)), t); dl->AddText(f, size, p, A(cc), t); };
    put(F_Title, fs, ImVec2(x0, y), col, b);
    put(F_Small, ss, ImVec2(x0 + a.x, y + a.y - u.y - 1 * S), RGBA(215, 219, 227), " м/с");
    if (c.speedBar) {
        const float bw = 90 * S * k, by = y + h + 3 * S, bh = 3 * S * k, part = top > 0.1f ? std::clamp(shown / top, 0.f, 1.f) : 0.f;
        dl->AddRectFilled(ImVec2(x - bw * 0.5f, by), ImVec2(x + bw * 0.5f, by + bh), A(RGBA(0, 0, 0, 0.5f)), bh);
        if (part > 0.02f) dl->AddRectFilled(ImVec2(x - bw * 0.5f, by), ImVec2(x - bw * 0.5f + bw * part, by + bh), A(col), bh);
        h += 6 * S + bh;
    }
    if (c.speedTop) {
        snprintf(b, sizeof b, "макс. %.1f", top);
        ImVec2 m = F_Small->CalcTextSizeA(ss, FLT_MAX, 0, b);
        put(F_Small, ss, ImVec2(x - m.x * 0.5f, y + h + 2 * S), RGBA(190, 195, 205), b);
        h += m.y + 2 * S;
    }
    return h;
}

struct CrossLook { const char* name; int style; float size, thick, gap; bool dot, outline; };
const CrossLook kCrossLooks[] = {{"Классика", 0, 7, 2, 4, false, true}, {"Точка", 1, 4, 2, 0, false, true}, {"Кольцо", 2, 8, 2, 4, true, true}, {"Тонкий", 0, 10, 1, 6, false, false}, {"Снайпер", 0, 24, 1, 6, true, true}, {"Тактика", 3, 8, 2, 5, true, true}};

void TabOverlay() {
    Config& c = g_cfg;
    SegRow("ovsub", nullptr, &g_overSub, {"Прицел", "Клавиши", "Скорость"});
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 ks = DrawKeys(nullptr, p, false);
    const float h = g_overSub == 1 ? std::max(80 * S, ks.y + 28 * S) : g_overSub == 2 ? 70 * S + 40 * S * c.speedScale : 130 * S;
    dl->AddRectFilledMultiColor(p, ImVec2(p.x + w, p.y + h), A(RGBA(58, 50, 46)), A(RGBA(34, 38, 46)), A(RGBA(22, 24, 29)), A(RGBA(74, 62, 52)));
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), A(Edge()), 0.f);
    dl->PushClipRect(p, ImVec2(p.x + w, p.y + h), true);
    if (g_overSub == 0) DrawCross(dl, ImVec2(p.x + w * 0.5f, p.y + h * 0.5f));
    else if (g_overSub == 1) DrawKeys(dl, ImVec2(p.x + (w - ks.x) * 0.5f, p.y + (h - ks.y) * 0.5f), false);
    else DrawSpeed(dl, p.x + w * 0.5f, p.y + 18 * S, 4.2f + 1.2f * std::sin(g_time * 1.5f), 5.4f);
    dl->PopClipRect();
    ImGui::Dummy(ImVec2(w, h));
    ImGui::Dummy(ImVec2(w, 4 * S));
    if (g_overSub == 0) {
        ToggleRow("cron", "Свой прицел", "Точно в центре экрана: легче попадать по мелким предметам", &c.crossOn);
        SectionLabel("ГОТОВЫЕ ПРИЦЕЛЫ");
        int k = ButtonLine("crl", {kCrossLooks[0].name, kCrossLooks[1].name, kCrossLooks[2].name, kCrossLooks[3].name, kCrossLooks[4].name, kCrossLooks[5].name});
        if (k >= 0) { auto& l = kCrossLooks[k]; c.crossStyle = l.style; c.crossSize = l.size; c.crossThick = l.thick; c.crossGap = l.gap; c.crossDot = l.dot; c.crossOutline = l.outline; c.crossOn = true; ConfigMarkDirty(); }
        SectionLabel("СВОЙ ВИД");
        SegRow("crst", "Форма", &c.crossStyle, {"Крест", "Точка", "Круг", "Буква Т", "Квадрат", "Х"});
        SliderRow("crsz", "Размер", &c.crossSize, 1.f, 40.f, "%.0f px");
        SliderRow("crth", "Толщина", &c.crossThick, 1.f, 8.f, "%.0f px");
        SliderRow("crgp", "Просвет в середине", &c.crossGap, 0.f, 24.f, "%.0f px");
        ToggleRow("crdt", "Точка в центре", nullptr, &c.crossDot, true);
        ToggleRow("crol", "Тёмная обводка", nullptr, &c.crossOutline, true);
        ToggleRow("crac", "Цветом акцента", nullptr, &c.crossAccent, true);
        if (!c.crossAccent) ColorRow("crcl", "Цвет", c.crossCol);
        PctRow("cral", "Непрозрачность", &c.crossAlpha, 0.1f, 1.f);
        BindRow(BA_Crosshair);
    } else if (g_overSub == 1) {
        ToggleRow("kson", "Клавиши на экране", "Видно, что вы нажимаете: для записи и разбора забегов", &c.keysOn);
        ToggleRow("ksmv", "Движение: W A S D", nullptr, &c.keysMove, true);
        ToggleRow("ksex", "Space, Shift и Ctrl", nullptr, &c.keysExtra, true);
        ToggleRow("ksms", "Кнопки мыши", nullptr, &c.keysMouse, true);
        TextRow("ksow", "Ещё клавиши", &c.keysOwn, "например: EFC");
        SegRow("kslk", "Вид", &c.keysLook, {"Плашки", "Контуры", "Только буквы"});
        ToggleRow("ksac", "Нажатые цветом акцента", nullptr, &c.keysAccent, true);
        if (!c.keysAccent) ColorRow("kscl", "Цвет нажатых", c.keysCol);
        PctRow("kssc", "Размер", &c.keysScale, 0.6f, 2.f);
        PctRow("ksal", "Непрозрачность", &c.keysAlpha, 0.1f, 1.f);
        SliderRow("ksrd", "Скругление", &c.keysRad, 0.f, 20.f, "%.0f px");
        SegRow("ksps", "Угол", &c.keysPos, {"Слева вверху", "Справа вверху", "Слева внизу", "Справа внизу"});
        SliderRow("ksox", "Отступ сбоку", &c.keysOffX, 0.f, 1600.f, "%.0f px");
        SliderRow("ksoy", "Отступ сверху или снизу", &c.keysOffY, 0.f, 900.f, "%.0f px");
    } else {
        ToggleRow("spon", "Скорость на экране", "Настоящая скорость персонажа: видно, где вы теряете темп", &c.speedOn);
        SegRow("spps", "Место", &c.speedPos, {"Под прицелом", "Внизу экрана"});
        ToggleRow("sptp", "Наибольшая за забег", nullptr, &c.speedTop, true);
        ToggleRow("spbr", "Полоска", nullptr, &c.speedBar, true);
        ToggleRow("spac", "Цветом акцента", nullptr, &c.speedAccent, true);
        if (!c.speedAccent) ColorRow("spcl", "Цвет", c.speedCol);
        PctRow("spsc", "Размер", &c.speedScale, 0.6f, 2.5f);
        SliderRow("spof", "Отступ", &c.speedOff, 20.f, 400.f, "%.0f px");
        if (Button("sprs", "Сбросить наибольшую", ImVec2(220 * S, 36 * S), false, F_Body)) ActionGuide(GA_TopSpeed);
    }
}

// ================================================================== over the game
void DrawRoutePanel(ImDrawList* dl, ImVec2 disp, bool inGame) {
    const Config& c = g_cfg;
    const bool look = g_open && (g_cfg.tab == kTabRoute || g_hudEdit);                  // the tab shows it outside of a run too
    static float anim = 0.f;
    int k = RouteIndex(), cur;
    { std::lock_guard<std::mutex> lk(guide::g_guide.m); cur = guide::g_guide.cur; }
    const bool on = c.routeOn && c.routePanel && !c.cleanScreen && !MenuCovers() && k >= 0 && !g_routes[k].steps.empty() && (inGame || look);
    anim = Approach(anim, on ? 1.f : 0.f, 10.f);
    if (anim <= 0.002f || k < 0) return;
    const guide::Route& r = g_routes[k];
    const int n = (int)r.steps.size();
    cur = std::clamp(cur, 0, n);
    struct Line { std::string t; ImFont* f; ImU32 col; int num; float h; };
    std::vector<Line> ls;
    const float z = c.routeScale;
    if (c.routeCount) { char b[24]; snprintf(b, sizeof b, "  %d/%d", std::min(cur + 1, n), n); ls.push_back({r.name + b, F_Small, C_DIM, 0, 20 * S * z}); }
    if (cur >= n) ls.push_back({"Маршрут пройден", F_Semi, Accent(), 0, 26 * S * z});
    for (int i = cur; i < n && i <= cur + c.routeNext; ++i) {
        ls.push_back({guide::StepName(r.steps[i]), i == cur ? F_Semi : F_Small, i == cur ? C_TEXT : C_DIM, i + 1, (i == cur ? 28 : 21) * S * z});
        if (c.routeTexts && r.steps[i].kind == guide::SK_Item && !r.steps[i].text.empty()) ls.push_back({r.steps[i].text, F_Small, C_FAINT, -1, 18 * S * z});
    }
    const float pad = 12 * S * z, ind = 26 * S * z, most = std::min(340 * S * z, disp.x * 0.45f);
    float w = 170 * S * z, h = pad * 1.4f;
    for (auto& l : ls) { w = std::max(w, l.f->CalcTextSizeA(l.f->FontSize * z, FLT_MAX, 0, l.t.c_str()).x + pad * 2 + (l.num ? ind : 0)); h += l.h; }
    w = std::min(w, most);
    static float sw = 0.f, sh = 0.f;
    sw = sw <= 0 ? w : Approach(sw, w, 14.f); sh = sh <= 0 ? h : Approach(sh, h, 14.f);
    const bool left = c.routePos == 0 || c.routePos == 2;
    const float e = EaseOut(anim); float x, y;
    if (!Placed(PL_Route, ImVec2(sw, sh), disp, x, y)) { y = TakeEdge(CornerEdge(c.routePos), sh, disp.y, c.routeOffY * S); x = left ? 12 * S - (1 - e) * 30 * S : disp.x - 12 * S - sw + (1 - e) * 30 * S; }
    Boxed(WG_Count + PL_Route, ImVec2(x, y), ImVec2(x + sw, y + sh));
    const float sa = g_alpha;
    g_alpha = e;
    ImVec2 a(x, y), b(x + sw, y + sh);
    if (c.routeAlpha > 0.02f) {
        bool glass = OverGlass(dl, c.blurHud);
        Panel(dl, a, b, Col3(c.wmBgCol, c.routeAlpha), 10 * S * z, glass);
        dl->AddRect(a, b, A(RGBA(255, 255, 255, 0.07f * c.routeAlpha)), 10 * S * z);
    }
    dl->PushClipRect(a, b, true);
    float ly = a.y + pad * 0.7f;
    for (auto& l : ls) {
        const float fs = l.f->FontSize * z, tx = a.x + pad + (l.num ? ind : 0), ty = ly + (l.h - fs) * 0.5f;
        if (l.num > 0) {
            const bool now = l.num == cur + 1; char b2[8]; snprintf(b2, sizeof b2, "%d", l.num);
            const float ns = F_Small->FontSize * z * 0.92f; ImVec2 o(a.x + pad + 9 * S * z, ly + l.h * 0.5f), ts = F_Small->CalcTextSizeA(ns, FLT_MAX, 0, b2);
            if (now) dl->AddCircleFilled(o, 10 * S * z, A(Accent()), 24);
            dl->AddText(F_Small, ns, ImVec2(o.x - ts.x * 0.5f, o.y - ts.y * 0.5f), A(now ? OnAccent() : C_DIM), b2);
        }
        std::string t = l.t;
        const float room = b.x - pad - tx;
        if (l.f->CalcTextSizeA(fs, FLT_MAX, 0, t.c_str()).x > room + 1) { const char* cut = nullptr; l.f->CalcTextSizeA(fs, std::max(1.f, room - l.f->CalcTextSizeA(fs, FLT_MAX, 0, "…").x), 0, t.c_str(), nullptr, &cut); if (cut) t.resize(cut - t.c_str()); t += "…"; }
        if (c.routeAlpha < 0.35f) dl->AddText(l.f, fs, ImVec2(tx + 1, ty + 1), A(RGBA(0, 0, 0, 0.8f)), t.c_str());
        dl->AddText(l.f, fs, ImVec2(tx, ty), A(l.col), t.c_str());
        ly += l.h;
    }
    dl->PopClipRect();
    g_alpha = sa;
}

void DrawGuide(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg;
    guide::Target t; bool live, inGame;
    { std::lock_guard<std::mutex> lk(guide::g_guide.m); t = guide::g_guide.target; live = guide::g_guide.live; }
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame && !g_snap.inPause; }
    DrawRoutePanel(ImGui::GetForegroundDrawList(), disp, live && inGame);
    static float vis = 0.f;
    static guide::Target s;                                  // stays while it fades out
    const bool on = c.guideOn && live && inGame && !g_open && !c.cleanScreen && t.has;
    if (on) s = t;
    vis = Approach(vis, on ? 1.f : 0.f, 12.f);
    if (vis <= 0.01f) return;
    const float sa = g_alpha, z = c.guideSize, near1 = std::clamp((s.dist - 0.8f) / 1.2f, 0.25f, 1.f);        // does not hide the thing itself
    g_alpha = vis * c.guideAlpha * near1;
    ImU32 col = GuideCol();
    ImVec2 o(disp.x * 0.5f, disp.y * 0.5f), at(s.sx * disp.x, s.sy * disp.y);
    const float m = 40 * S;
    const bool seen = s.front && at.x > m && at.x < disp.x - m && at.y > m && at.y < disp.y - m;
    const bool mark = c.guideStyle != 1 && seen, arrow = c.guideStyle == 0 ? !seen : c.guideStyle == 1;
    ImVec2 text;
    if (seen && c.guideLine) dl->AddLine(ImVec2(o.x, disp.y), at, A(WithAlpha(col, 0.55f)), 1.6f * S * z);
    if (mark) {
        const float r = (9 + 1.5f * std::sin(g_time * 4)) * S * z;
        ImVec2 q[4] = {{at.x, at.y - r}, {at.x + r, at.y}, {at.x, at.y + r}, {at.x - r, at.y}};
        dl->AddConvexPolyFilled(q, 4, A(WithAlpha(col, 0.30f)));
        dl->AddPolyline(q, 4, A(RGBA(0, 0, 0, 0.6f)), ImDrawFlags_Closed, 4 * S * z);
        dl->AddPolyline(q, 4, A(col), ImDrawFlags_Closed, 2 * S * z);
        text = ImVec2(at.x, at.y + r + 6 * S);
    }
    if (arrow) {
        const float ang = std::atan2(-s.rz, s.rx), R = c.guideRing * disp.y, len = 17 * S * z, wd = 9 * S * z;
        const ImVec2 d(std::cos(ang), std::sin(ang)), k(o.x + d.x * R, o.y + d.y * R);
        auto at2 = [&](float along, float across) { return ImVec2(k.x + d.x * along - d.y * across, k.y + d.y * along + d.x * across); };
        const ImVec2 tip = at2(len, 0), l = at2(-len * 0.55f, wd), rr = at2(-len * 0.55f, -wd), in = at2(-len * 0.15f, 0);      // a dart: the direction is seen at once
        dl->AddTriangleFilled(tip, l, in, A(col));
        dl->AddTriangleFilled(tip, in, rr, A(col));
        const ImVec2 rim[4] = {tip, l, in, rr};
        dl->AddPolyline(rim, 4, A(RGBA(0, 0, 0, 0.6f)), ImDrawFlags_Closed, 1.5f * S);
        const float far1 = R + len + 26 * S * z;                // the name stands behind the tip
        text = ImVec2(o.x + d.x * (far1 + 34 * S * std::fabs(d.x)), o.y + d.y * far1 - 14 * S * z);
    }
    if (mark || arrow) {
        std::string lines[2] = {c.guideName ? s.name : "", c.guideDist ? DistText(s.dist, s.dy) : ""};
        for (int i = 0; i < 2; ++i) {
            if (lines[i].empty()) continue;
            ImFont* f = i ? F_Small : F_Semi; const float fs = f->FontSize * z; ImVec2 ts = f->CalcTextSizeA(fs, FLT_MAX, 0, lines[i].c_str());
            ImVec2 p(std::clamp(text.x - ts.x * 0.5f, 6 * S, std::max(6 * S, disp.x - ts.x - 6 * S)), text.y);
            dl->AddText(f, fs, ImVec2(p.x + 1, p.y + 1), A(RGBA(0, 0, 0, 0.85f)), lines[i].c_str());
            dl->AddText(f, fs, p, A(i ? RGBA(225, 228, 234) : IM_COL32_WHITE), lines[i].c_str());
            text.y += ts.y + 1 * S;
        }
    }
    g_alpha = sa;
}

void DrawOverlays(ImDrawList* dl, ImVec2 disp) {
    const Config& c = g_cfg;
    if (!c.crossOn && !c.keysOn && !c.speedOn) return;
    bool inGame, live; float speed, top;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame && !g_snap.inPause; }
    { std::lock_guard<std::mutex> lk(guide::g_guide.m); live = guide::g_guide.live; speed = guide::g_guide.speed; top = guide::g_guide.top; }
    if (!g_hudEdit && (!inGame || c.cleanScreen || g_open || g_disclaimerOpen)) return;
    const float sa = g_alpha;
    g_alpha = 1.f;
    if (c.crossOn && !g_hudEdit) DrawCross(dl, ImVec2(disp.x * 0.5f, disp.y * 0.5f));
    if (c.keysOn) {
        ImVec2 s = DrawKeys(nullptr, ImVec2(0, 0), true);
        if (s.y > 0) {
            const bool left = c.keysPos == 0 || c.keysPos == 2;
            float x, y;
            if (!Placed(PL_Keys, s, disp, x, y)) { y = TakeEdge(CornerEdge(c.keysPos), s.y, disp.y, c.keysOffY * S); x = 14 * S + c.keysOffX * S; if (!left) x = disp.x - x - s.x; }
            Boxed(WG_Count + PL_Keys, ImVec2(x, y), ImVec2(x + s.x, y + s.y));
            DrawKeys(dl, ImVec2(std::clamp(x, 0.f, std::max(0.f, disp.x - s.x)), std::clamp(y, 0.f, std::max(0.f, disp.y - s.y))), true);
        }
    }
    if (c.speedOn && (live || g_hudEdit)) {
        float h = F_Title->FontSize * c.speedScale * 2.2f, y = c.speedPos ? disp.y - c.speedOff * S - h : disp.y * 0.5f + c.speedOff * S;
        const float w = 130 * S * c.speedScale; float x = (disp.x - w) * 0.5f; y = std::clamp(y, 0.f, std::max(0.f, disp.y - h));
        Placed(PL_Speed, ImVec2(w, h), disp, x, y);
        Boxed(WG_Count + PL_Speed, ImVec2(x, y), ImVec2(x + w, y + h));
        DrawSpeed(dl, x + w * 0.5f, y, speed, top);
    }
    g_alpha = sa;
}
