// ZenClient - the "Updates" tab, the reminder and the screen of a required update.
// Included from ui.cpp inside its anonymous namespace.

void CloseGame() { if (HWND h = (HWND)ImGui::GetMainViewport()->PlatformHandleRaw) PostMessageW(h, WM_CLOSE, 0, 0); }

void ProgressBar(ImDrawList* dl, ImVec2 p, float w, float t) {
    float h = 8 * S, v = Anim("##updprog", std::clamp(t, 0.f, 1.f), 10.f);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), A(RGBA(48, 53, 64)), h * 0.5f);
    if (v > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + std::max(h, w * v), p.y + h), A(Accent()), h * 0.5f);
}

void TabUpdates() {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float w = ImGui::GetContentRegionAvail().x;
    UpInfo u = UpdateGet();
    bool busy = u.state == UpState::Checking || u.state == UpState::Downloading;
    SectionLabel("ВЕРСИЯ");
    {
        std::string title, sub;
        char b[160];
        switch (u.state) {
        case UpState::Idle:        title = "ZenClient " ZEN_VERSION; sub = "Обновления ещё не проверялись"; break;
        case UpState::Checking:    title = "Проверяю обновления…"; sub = "Установлена версия " ZEN_VERSION; break;
        case UpState::Latest:      title = "Установлена последняя версия"; sub = "ZenClient " ZEN_VERSION; break;
        case UpState::Available:   title = "Доступна версия " + u.version; snprintf(b, sizeof b, "Установлена %s  ·  до %.1f МБ", ZEN_VERSION, u.bytes / 1048576.0); sub = b; break;
        case UpState::Downloading: title = "Загружаю версию " + u.version; snprintf(b, sizeof b, "%.0f%%", u.progress * 100); sub = b; break;
        case UpState::Ready:       title = "Версия " + u.version + " установлена"; sub = "Заработает после перезапуска игры"; break;
        case UpState::Failed:      title = u.found ? "Не удалось обновиться до " + u.version : std::string("Проверить обновления не удалось"); sub = u.error; break;
        }
        bool bar = u.state == UpState::Downloading;
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = (bar ? 84 : 66) * S;
        ImU32 col = u.state == UpState::Failed ? RGBA(255, 186, 72) : u.state == UpState::Idle || u.state == UpState::Checking ? C_FAINT : Accent();
        Card(dl, p, ImVec2(p.x + w, p.y + h), 0.f, u.found && u.state != UpState::Failed);
        DrawIcon(dl, u.state == UpState::Failed ? IC_WARN : u.state == UpState::Latest || u.state == UpState::Ready ? IC_CHECK : IC_UPDATE, ImVec2(p.x + 30 * S, p.y + 33 * S), 11 * S, A(col));
        TextFit(dl, F_Title, ImVec2(p.x + 54 * S, p.y + 11 * S), C_TEXT, title, w - 68 * S);
        TextFit(dl, F_Small, ImVec2(p.x + 54 * S, p.y + 39 * S), C_DIM, sub, w - 68 * S);
        if (bar) ProgressBar(dl, ImVec2(p.x + 14 * S, p.y + 64 * S), w - 28 * S, u.progress);
        ImGui::Dummy(ImVec2(w, h + 4 * S));
    }
    if (u.state == UpState::Ready) {
        if (Button("updclose", "Закрыть игру, чтобы обновление заработало", ImVec2(w, 40 * S), true, F_Body)) CloseGame();
    } else if (u.found && !busy) {
        if (Button("updget", ((u.state == UpState::Failed ? "Повторить установку " : "Обновить до ") + u.version).c_str(), ImVec2(w, 40 * S), true, F_Body)) UpdateInstall();
    }
    float bw = (w - 8 * S) / 2;
    if (Button("updcheck", busy ? "Подождите…" : "Проверить обновления", ImVec2(bw, 36 * S), false, F_Body)) UpdateCheck();
    ImGui::SameLine(0, 8 * S);
    if (Button("updpage", "Страница на GitHub", ImVec2(bw, 36 * S), false, F_Body)) ShellExecuteW(nullptr, L"open", L"https://github.com/" ZEN_REPO "", nullptr, nullptr, SW_SHOWNORMAL);
    ImGui::Dummy(ImVec2(0, 6 * S));
    if (u.found && !u.notes.empty()) { SectionLabel(("ЧТО НОВОГО В " + u.version).c_str()); Note(u.notes.c_str(), true); }
    SectionLabel("КАК ЭТО РАБОТАЕТ");
    Note("ZenClient проверяет обновления при каждом запуске игры. Обычные обновления ставятся только по вашей кнопке, обязательные — сами. "
         "Настройки, конфиги, темы и сохранения игры не меняются.");
}

// Runs every frame: the reminder about a new version and the screen of a required one.
float g_gateAnim = 0.f;
bool g_gateSkipped = false;      // "play without the update" after a failed download, until the next launch
bool g_updReminded = false;      // once per launch
void DrawUpdates(ImVec2 disp) {
    static UpInfo u;
    static float next = 0.f;
    if (g_time >= next || g_updateGate) { u = UpdateGet(); next = g_time + 0.25f; }
    bool inGame;
    { std::lock_guard<std::mutex> lk(g_snap.mtx); inGame = g_snap.inGame; }
    if (!g_updReminded && !g_disclaimerOpen && u.found && (!u.required || inGame)) {
        g_updReminded = true;
        std::string text = u.required ? "Вышло обязательное обновление " + u.version + ". Оно откроется в главном меню"
                                      : "Доступно обновление " + u.version + ". Нажмите " + MenuKeyName() + " и откройте «Обновления»";
        Toast(text, TK_Info, TC_Updates);
        std::lock_guard<std::mutex> lk(g_toastMtx);
        if (!g_toasts.empty() && g_toasts.back().text == text) g_toasts.back().life = std::max(g_toasts.back().life, 9.f);
    }
    // never in the middle of a run
    bool want = u.required && u.found && !g_gateSkipped && !inGame && !g_disclaimerOpen;
    if (want && !g_updateGate) UiSetMenuOpen(false);
    g_updateGate = want;
    g_gateAnim = Approach(g_gateAnim, want ? 1.f : 0.f, 9.f);
    if (g_gateAnim <= 0.002f) return;
    float e = EaseOut(g_gateAnim);
    g_alpha = e;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(disp);
    if (want) ImGui::SetNextWindowFocus();
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    ImGuiWindowFlags fl = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
    if (!want) fl |= ImGuiWindowFlags_NoInputs;
    ImGui::Begin("##updgate", nullptr, fl);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, 0), disp, A(RGBA(3, 4, 6, 0.80f)));
    float w = std::min(560 * S, disp.x - 32 * S), pad = 32 * S, iw = w - pad * 2;
    float nh = u.notes.empty() ? 0.f : std::min(WrappedHeight(F_Body, u.notes.c_str(), iw - 28 * S), 170 * S) + 24 * S;
    float h = 214 * S + (nh > 0 ? nh + 16 * S : 0.f);
    ImVec2 a((disp.x - w) * 0.5f, (disp.y - h) * 0.5f + (1 - e) * 20 * S), b(a.x + w, a.y + h);
    Shadow(dl, a, b, 20 * S, 24 * S, 0.8f);
    dl->AddRectFilled(a, b, A(RGBA(15, 17, 22)), 20 * S);
    dl->AddRect(a, b, A(Accent(0.45f)), 20 * S, 0, 1.5f * S);
    bool failed = u.state == UpState::Failed, ready = u.state == UpState::Ready;
    float x = a.x + pad, y = a.y + 28 * S;
    dl->AddCircleFilled(ImVec2(x + 20 * S, y + 20 * S), 20 * S, A(Accent(0.16f)), 32);
    DrawIcon(dl, failed ? IC_WARN : ready ? IC_CHECK : IC_UPDATE, ImVec2(x + 20 * S, y + 20 * S), 11 * S, A(failed ? RGBA(255, 186, 72) : Accent()));
    TextFit(dl, F_Title, ImVec2(x + 54 * S, y - 2 * S), C_TEXT, "Обязательное обновление " + u.version, iw - 54 * S);
    TextFit(dl, F_Small, ImVec2(x + 54 * S, y + 26 * S), C_DIM, "Установлена версия " ZEN_VERSION, iw - 54 * S);
    y += 58 * S;
    if (nh > 0) {
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + iw, y + nh), A(RGBA(255, 255, 255, 0.04f)), 11 * S);
        dl->PushClipRect(ImVec2(x, y), ImVec2(x + iw, y + nh - 6 * S), true);
        TextWrapped(dl, F_Body, ImVec2(x + 14 * S, y + 12 * S), RGBA(206, 210, 220), u.notes.c_str(), iw - 28 * S);
        dl->PopClipRect();
        y += nh + 16 * S;
    }
    TextFit(dl, F_Body, ImVec2(x, y), failed ? RGBA(255, 186, 72) : C_TEXT,
            failed ? u.error : std::string(ready ? "Установлено. Закройте игру и запустите её снова" : "Загружаю и проверяю файлы…"), iw);
    ImVec2 bp(x, b.y - 28 * S - 46 * S), half((iw - 8 * S) / 2, 46 * S);
    if (failed) {
        ImGui::SetCursorScreenPos(bp);
        if (Button("gateretry", "Повторить", half, true)) UpdateInstall();
        ImGui::SetCursorScreenPos(ImVec2(bp.x + half.x + 8 * S, bp.y));
        if (Button("gateskip", "Играть без обновления", half, false, F_Body)) g_gateSkipped = true;
    } else if (ready) {
        ImGui::SetCursorScreenPos(bp);
        if (Button("gateclose", "Закрыть игру", ImVec2(iw, 46 * S), true)) CloseGame();
    } else ProgressBar(dl, ImVec2(x, y + 34 * S), iw, u.progress);
    ImGui::End();
    ImGui::PopStyleColor();
    g_alpha = 1.f;
}
