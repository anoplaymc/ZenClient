#include "state.hpp"
#include "log.hpp"
#include "version.hpp"
#include "json.hpp"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <vector>
#include <cmath>
#include <climits>
#include <iterator>

Config g_cfg;
Snapshot g_snap;
std::string g_baseDir;
std::atomic<bool> g_menuOpen{false};
std::atomic<bool> g_ready{false};
std::atomic<bool> g_splashSkipped{false};
std::atomic<bool> g_overlayReady{false};
std::atomic<bool> g_disclaimerOpen{true};
std::atomic<unsigned long long> g_escPassUntil{0};
std::atomic<bool> g_escBackRequest{false};
std::atomic<bool> g_gameKeyWait{false};
std::atomic<bool> g_uiModal{false};
std::atomic<int> g_shotRequest{0};
std::string g_shotName;
std::map<std::string, CuiElemRule> g_cuiRules;
std::map<std::string, CuiPageRule> g_cuiPages;
std::vector<CuiButton> g_cuiButtons;

static std::mutex g_qMtx;
static std::vector<std::function<void()>> g_queue;

void PostMain(std::function<void()> fn) {
    std::lock_guard<std::mutex> lk(g_qMtx);
    g_queue.push_back(std::move(fn));
}

void RunMainQueue() {
    std::vector<std::function<void()>> q;
    { std::lock_guard<std::mutex> lk(g_qMtx); q.swap(g_queue); }
    for (auto& f : q) f();
}

// ---------------- key binds ----------------
const BindInfo kBinds[BA_Count] = {
    {"bind_restart", "Restart Run", "Сразу начинает забег заново, без ESC-меню", nullptr},
    {"bind_pause", "Пауза / продолжить", "Открывает и закрывает ESC-меню игры", nullptr},
    {"bind_to_menu", "Выйти в главное меню", "Quit Game из ESC-меню", nullptr},
    {"bind_god", "God Mode", nullptr, &Config::god},
    {"bind_invisible", "Невидимость", nullptr, &Config::invisible},
    {"bind_freeze", "Заморозка врагов", nullptr, &Config::freezeEnemies},
    {"bind_fly", "Полёт", nullptr, &Config::fly},
    {"bind_noclip", "Noclip", nullptr, &Config::noclip},
    {"bind_speed", "Ускорение", nullptr, &Config::speed},
    {"bind_fov", "Свой угол обзора", nullptr, &Config::fovOn},
    {"bind_time", "Скорость времени", nullptr, &Config::timeOn},
    {"bind_full_bright", "Full Bright", nullptr, &Config::fullBright},
    {"bind_hitboxes", "Хитбоксы", nullptr, &Config::hitboxes},
    {"bind_radar", "Радар", nullptr, &Config::radarOn},
    {"bind_hud", "Информационная панель", nullptr, &Config::hudOn},
    {"bind_clean", "Чистый экран", nullptr, &Config::cleanScreen},
    {"bind_rewind", "Перемотка назад", "Держите клавишу, чтобы вернуться по своему пути", nullptr},
    {"bind_mark", "Поставить метку", "Запоминает место, где вы стоите", nullptr},
    {"bind_return", "К последней метке", "Мгновенно возвращает на последнюю метку", nullptr},
    {"bind_step_next", "Следующий шаг маршрута", nullptr, nullptr},
    {"bind_step_back", "Предыдущий шаг маршрута", nullptr, nullptr},
    {"bind_guide", "Проводник к цели", nullptr, &Config::guideOn},
    {"bind_moment_save", "Сохранить момент", "Место, враги и предмет в руках", nullptr},
    {"bind_moment_load", "Вернуться к моменту", "К выбранному во вкладке «Тренировка»", nullptr},
    {"bind_crosshair", "Прицел", nullptr, &Config::crossOn},
    {"bind_navi", "Путь к цели на полу", nullptr, &Config::navOn},
    {"bind_hide_way", "Путь в укрытие", "Ведёт к ближайшему укрытию, второе нажатие отменяет", nullptr},
    {"bind_helper", "Помощник побега", nullptr, &Config::escHelp},
    {"bind_foe_ways", "Планы врагов", nullptr, &Config::foeWay},
    {"bind_ghost", "Призрак", nullptr, &Config::ghostOn},
    {"bind_ghost_start", "Призрак отсюда", "Продолжает с ближайшего к вам места записи", nullptr},
    {"bind_widgets", "Виджеты", "Прячет и возвращает все виджеты «Студии HUD»", nullptr},
    {"bind_timer", "Таймер забега", "Включает и выключает таймер ZenClient", nullptr},
    {"bind_native", "Интерфейс игры / ZenClient", "В главном меню и ESC-меню показывает оригинальный вид, второе нажатие возвращает", nullptr},
    {"bind_net_chat", "Чат с друзьями", "Строка для сообщения прямо во время забега", nullptr},
    {"bind_net_ping", "Метка для друзей", "Показывает всем в комнате место, на которое вы смотрите", nullptr},
    {"bind_slot1", "Быстрый предмет 1", nullptr, nullptr}, {"bind_slot2", "Быстрый предмет 2", nullptr, nullptr}, {"bind_slot3", "Быстрый предмет 3", nullptr, nullptr},
    {"bind_slot4", "Быстрый предмет 4", nullptr, nullptr}, {"bind_slot5", "Быстрый предмет 5", nullptr, nullptr}, {"bind_slot6", "Быстрый предмет 6", nullptr, nullptr},
};

bool KeyBindable(int vk) {
    if (vk < VK_MBUTTON || vk > 0xFE || vk == VK_CANCEL || vk == VK_ESCAPE || vk == VK_LWIN || vk == VK_RWIN) return false;
    if (vk >= VK_SHIFT && vk <= VK_MENU) return false;         // reported together with the left / right variants
    return !(vk >= VK_PROCESSKEY && vk <= VK_PACKET);
}

// Names do not depend on the keyboard layout (the same key is "R" with a Russian layout too).
std::string KeyName(int vk) {
    if (vk <= 0) return "—";
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, (char)vk);
    char b[24];
    if (vk >= VK_F1 && vk <= VK_F24) { snprintf(b, sizeof b, "F%d", vk - VK_F1 + 1); return b; }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) { snprintf(b, sizeof b, "Num %d", vk - VK_NUMPAD0); return b; }
    static const struct { int vk; const char* name; } names[] = {
        {VK_MBUTTON, "Колесо мыши"}, {VK_XBUTTON1, "Мышь 4"}, {VK_XBUTTON2, "Мышь 5"}, {VK_BACK, "Backspace"}, {VK_TAB, "Tab"},
        {VK_RETURN, "Enter"}, {VK_PAUSE, "Pause"}, {VK_CAPITAL, "Caps Lock"}, {VK_SPACE, "Пробел"}, {VK_PRIOR, "Page Up"}, {VK_NEXT, "Page Down"},
        {VK_END, "End"}, {VK_HOME, "Home"}, {VK_LEFT, "Стрелка влево"}, {VK_UP, "Стрелка вверх"}, {VK_RIGHT, "Стрелка вправо"}, {VK_DOWN, "Стрелка вниз"},
        {VK_SNAPSHOT, "Print Screen"}, {VK_INSERT, "Insert"}, {VK_DELETE, "Delete"}, {VK_APPS, "Меню"}, {VK_MULTIPLY, "Num *"}, {VK_ADD, "Num +"},
        {VK_SUBTRACT, "Num -"}, {VK_DECIMAL, "Num ."}, {VK_DIVIDE, "Num /"}, {VK_NUMLOCK, "Num Lock"}, {VK_SCROLL, "Scroll Lock"},
        {VK_LSHIFT, "Левый Shift"}, {VK_RSHIFT, "Правый Shift"}, {VK_LCONTROL, "Левый Ctrl"}, {VK_RCONTROL, "Правый Ctrl"}, {VK_LMENU, "Левый Alt"}, {VK_RMENU, "Правый Alt"},
        {VK_OEM_1, ";"}, {VK_OEM_PLUS, "="}, {VK_OEM_COMMA, ","}, {VK_OEM_MINUS, "-"}, {VK_OEM_PERIOD, "."}, {VK_OEM_2, "/"}, {VK_OEM_3, "`"},
        {VK_OEM_4, "["}, {VK_OEM_5, "\\"}, {VK_OEM_6, "]"}, {VK_OEM_7, "'"}, {VK_OEM_102, "\\ (доп.)"}};
    for (auto& n : names) if (n.vk == vk) return n.name;
    snprintf(b, sizeof b, "Клавиша %d", vk);
    return b;
}

// ---------------- config file ----------------
namespace {
// lo < hi: the value is clamped to that range when a file is loaded
struct Entry { const char* key; char type; void* ptr; float lo = 0.f, hi = 0.f; };
#define COL3(k, p) {k "_r", 'f', &(p)[0], 0.f, 1.f}, {k "_g", 'f', &(p)[1], 0.f, 1.f}, {k "_b", 'f', &(p)[2], 0.f, 1.f}
#define CUICOL(k, i) {"cui_c_" k "_on", 'b', &g_cfg.cuiColOn[i]}, COL3("cui_c_" k, g_cfg.cuiCol[i])
Entry g_entries[] = {
    {"watermark", 'b', &g_cfg.watermark},
    {"hitboxes", 'b', &g_cfg.hitboxes},
    {"hitboxes_npc", 'b', &g_cfg.hbNpc},
    {"hitboxes_items", 'b', &g_cfg.hbItems},
    {"hitboxes_labels", 'b', &g_cfg.hbLabels},
    {"full_bright", 'b', &g_cfg.fullBright},
    {"fb_no_fog", 'b', &g_cfg.fbNoFog},
    {"fb_strength", 'f', &g_cfg.fbStrength},
    {"god", 'b', &g_cfg.god},
    {"invisible", 'b', &g_cfg.invisible},
    {"freeze_enemies", 'b', &g_cfg.freezeEnemies},
    {"fly", 'b', &g_cfg.fly},
    {"noclip", 'b', &g_cfg.noclip},
    {"speed", 'b', &g_cfg.speed},
    {"speed_mul", 'f', &g_cfg.speedMul},
    {"fly_speed", 'f', &g_cfg.flySpeed},
    {"unlock_all", 'b', &g_cfg.unlockAll},
    {"custom_ui", 'b', &g_cfg.customUi},
    {"cui_pause", 'b', &g_cfg.cuiPause},
    {"cui_pause_title", 's', &g_cfg.cuiPauseTitle},
    {"accent_r", 'f', &g_cfg.accent[0]},
    {"accent_g", 'f', &g_cfg.accent[1]},
    {"accent_b", 'f', &g_cfg.accent[2]},
    {"opacity", 'f', &g_cfg.opacity},
    {"animations", 'b', &g_cfg.animations},
    {"anim_speed", 'f', &g_cfg.animSpeed},
    {"tab", 'i', &g_cfg.tab},
    {"profile", 's', &g_cfg.profile},
    // menu / watermark / esp / toasts / world
    {"menu_scale", 'f', &g_cfg.menuScale},
    {"menu_w", 'f', &g_cfg.menuW},
    {"menu_h", 'f', &g_cfg.menuH},
    {"menu_side", 'f', &g_cfg.menuSide},
    {"menu_radius", 'f', &g_cfg.menuRadius},
    {"menu_dim", 'f', &g_cfg.menuDim},
    {"menu_bg_r", 'f', &g_cfg.menuBg[0]},
    {"menu_bg_g", 'f', &g_cfg.menuBg[1]},
    {"menu_bg_b", 'f', &g_cfg.menuBg[2]},
    {"menu_anim", 'i', &g_cfg.menuAnim},
    {"menu_key", 'i', &g_cfg.menuKey},
    {"menu_status", 'b', &g_cfg.menuStatus},
    {"wm_pos", 'i', &g_cfg.wmPos},
    {"wm_style", 'i', &g_cfg.wmStyle},
    {"wm_name", 'b', &g_cfg.wmName},
    {"wm_fps", 'b', &g_cfg.wmFps},
    {"wm_time", 'b', &g_cfg.wmTime},
    {"wm_coins", 'b', &g_cfg.wmCoins},
    {"wm_status", 'b', &g_cfg.wmStatus},
    {"wm_dot", 'b', &g_cfg.wmDot},
    {"wm_day", 'b', &g_cfg.wmDay},
    {"wm_text", 's', &g_cfg.wmText},
    {"wm_scale", 'f', &g_cfg.wmScale},
    {"wm_alpha", 'f', &g_cfg.wmAlpha},
    {"esp_box", 'i', &g_cfg.espBox},
    {"esp_npc_r", 'f', &g_cfg.espNpcCol[0]},
    {"esp_npc_g", 'f', &g_cfg.espNpcCol[1]},
    {"esp_npc_b", 'f', &g_cfg.espNpcCol[2]},
    {"esp_item_accent", 'b', &g_cfg.espItemAccent},
    {"esp_item_r", 'f', &g_cfg.espItemCol[0]},
    {"esp_item_g", 'f', &g_cfg.espItemCol[1]},
    {"esp_item_b", 'f', &g_cfg.espItemCol[2]},
    {"esp_thick", 'f', &g_cfg.espThick},
    {"esp_fill", 'f', &g_cfg.espFill},
    {"esp_label_scale", 'f', &g_cfg.espLabelScale},
    {"esp_max_dist", 'f', &g_cfg.espMaxDist},
    {"esp_dist", 'b', &g_cfg.espDist},
    {"esp_tracers", 'b', &g_cfg.espTracers},
    {"toast_on", 'b', &g_cfg.toastOn},
    {"toast_pos", 'i', &g_cfg.toastPos},
    {"toast_time", 'f', &g_cfg.toastTime},
    {"fov_on", 'b', &g_cfg.fovOn},
    {"fov", 'f', &g_cfg.fov},
    {"time_on", 'b', &g_cfg.timeOn},
    {"time_scale", 'f', &g_cfg.timeScale},
    {"skip_intro", 'b', &g_cfg.skipIntro},
    {"skip_intro_new_day", 'b', &g_cfg.skipIntroNewDay},
    {"skip_loading", 'b', &g_cfg.skipLoading},
    // custom UI
    {"cui_subtab", 'i', &g_cfg.cuiSubTab},
    {"cui_layout", 'i', &g_cfg.cuiLayout},
    {"cui_panel_w", 'f', &g_cfg.cuiPanelW},
    {"cui_off_x", 'f', &g_cfg.cuiOffX},
    {"cui_off_y", 'f', &g_cfg.cuiOffY},
    {"cui_scale", 'f', &g_cfg.cuiScale},
    {"cui_columns", 'i', &g_cfg.cuiColumns},
    {"cui_bg", 'i', &g_cfg.cuiBg},
    {"cui_dim", 'f', &g_cfg.cuiDim},
    {"cui_panel_alpha", 'f', &g_cfg.cuiPanelAlpha},
    {"cui_panel_r", 'f', &g_cfg.cuiPanelCol[0]},
    {"cui_panel_g", 'f', &g_cfg.cuiPanelCol[1]},
    {"cui_panel_b", 'f', &g_cfg.cuiPanelCol[2]},
    {"cui_glow", 'f', &g_cfg.cuiGlow},
    {"cui_own_accent", 'b', &g_cfg.cuiOwnAccent},
    {"cui_accent_r", 'f', &g_cfg.cuiAccent[0]},
    {"cui_accent_g", 'f', &g_cfg.cuiAccent[1]},
    {"cui_accent_b", 'f', &g_cfg.cuiAccent[2]},
    {"cui_header", 'b', &g_cfg.cuiHeader},
    {"cui_tag", 'b', &g_cfg.cuiTag},
    {"cui_coins", 'b', &g_cfg.cuiCoins},
    {"cui_hint", 'b', &g_cfg.cuiHint},
    {"cui_back_btn", 'b', &g_cfg.cuiBackBtn},
    {"cui_header_align", 'i', &g_cfg.cuiHeaderAlign},
    {"cui_title_scale", 'f', &g_cfg.cuiTitleScale},
    {"cui_title1", 's', &g_cfg.cuiTitle1},
    {"cui_title2", 's', &g_cfg.cuiTitle2},
    {"cui_tag_text", 's', &g_cfg.cuiTagText},
    {"cui_btn_style", 'i', &g_cfg.cuiBtnStyle},
    {"cui_item_h", 'f', &g_cfg.cuiItemH},
    {"cui_gap", 'f', &g_cfg.cuiGap},
    {"cui_radius", 'f', &g_cfg.cuiRadius},
    {"cui_item_alpha", 'f', &g_cfg.cuiItemAlpha},
    {"cui_align", 'i', &g_cfg.cuiAlign},
    {"cui_arrows", 'b', &g_cfg.cuiArrows},
    {"cui_bar", 'b', &g_cfg.cuiBar},
    {"cui_hover_shift", 'b', &g_cfg.cuiHoverShift},
    {"cui_groups", 'b', &g_cfg.cuiGroups},
    {"cui_primary_place", 'i', &g_cfg.cuiPrimaryPlace},
    {"cui_primary_style", 'i', &g_cfg.cuiPrimaryStyle},
    {"cui_primary_h", 'f', &g_cfg.cuiPrimaryH},
    {"cui_pulse", 'b', &g_cfg.cuiPulse},
    {"cui_primary_edge", 'i', &g_cfg.cuiPrimaryEdge, 0, 2},
    {"cui_primary_edge_w", 'f', &g_cfg.cuiPrimaryEdgeW, 0.5f, 8.f},
    COL3("cui_primary_line", g_cfg.cuiPrimaryLine),
    {"cui_primary_glow", 'b', &g_cfg.cuiPrimaryGlow},
    {"cui_primary_align", 'i', &g_cfg.cuiPrimaryAlign, 0, 3},
    {"cui_primary_scale", 'f', &g_cfg.cuiPrimaryText, 0.6f, 1.8f},
    {"cui_primary_w", 'f', &g_cfg.cuiPrimaryW, 0.3f, 1.f},
    {"cui_primary_side", 'i', &g_cfg.cuiPrimarySide, 0, 2},
    {"cui_primary_own_r", 'b', &g_cfg.cuiPrimaryOwnR},
    {"cui_primary_radius", 'f', &g_cfg.cuiPrimaryRadius, 0.f, 55.f},
    {"cui_item_edge", 'b', &g_cfg.cuiItemEdge},
    {"cui_panel_edge", 'b', &g_cfg.cuiPanelEdge},
    {"cui_top_line", 'b', &g_cfg.cuiTopLine},
    {"cui_line", 'b', &g_cfg.cuiLine},
    {"cui_native_hint", 'b', &g_cfg.cuiNativeHint},
    {"cui_sub_mode", 'i', &g_cfg.cuiSubMode},
    {"cui_popup_anim", 'i', &g_cfg.cuiPopupAnim},
    {"cui_popup_w", 'f', &g_cfg.cuiPopupW},
    {"cui_popup_r", 'f', &g_cfg.cuiPopupR},
    {"cui_popup_dim", 'f', &g_cfg.cuiPopupDim},
    {"cui_popup_outside", 'b', &g_cfg.cuiPopupOutside},
    {"cui_popup_primary_in", 'b', &g_cfg.cuiPopupPrimaryIn},
    {"cui_auto_more", 'b', &g_cfg.cuiAutoMore},
    {"cui_more_label", 's', &g_cfg.cuiMoreLabel},
    {"cui_page_anim", 'i', &g_cfg.cuiPageAnim},
    {"cui_page_speed", 'f', &g_cfg.cuiPageSpeed},
    {"cui_stagger", 'b', &g_cfg.cuiStagger},
    {"cui_stagger_delay", 'f', &g_cfg.cuiStaggerDelay},
    // extended look
    CUICOL("button", CC_Button), CUICOL("button2", CC_Button2), CUICOL("text", CC_Text), CUICOL("border", CC_Border),
    CUICOL("title", CC_Title), CUICOL("title2", CC_Title2), CUICOL("tag", CC_Tag), CUICOL("group", CC_Group),
    CUICOL("toggle", CC_Toggle), CUICOL("slider", CC_Slider), CUICOL("primary", CC_Primary),
    CUICOL("primary_text", CC_PrimaryText), CUICOL("hint", CC_Hint), CUICOL("shadow", CC_Shadow),
    COL3("cui_panel2", g_cfg.cuiPanelCol2),
    {"cui_grad_angle", 'f', &g_cfg.cuiGradAngle, 0.f, 360.f},
    {"cui_grad_mid", 'f', &g_cfg.cuiGradMid, 0.05f, 0.95f},
    {"cui_pattern", 'i', &g_cfg.cuiPattern, 0, 3},
    {"cui_pattern_a", 'f', &g_cfg.cuiPatternA, 0.f, 0.4f},
    {"cui_vignette", 'f', &g_cfg.cuiVignette, 0.f, 1.f},
    {"cui_tag_scale", 'f', &g_cfg.cuiTagScale, 0.6f, 2.f},
    {"cui_group_scale", 'f', &g_cfg.cuiGroupScale, 0.6f, 2.f},
    {"cui_hint_scale", 'f', &g_cfg.cuiHintScale, 0.6f, 2.f},
    {"cui_text_scale", 'f', &g_cfg.cuiTextScale, 0.6f, 1.6f},
    {"cui_header_a", 'f', &g_cfg.cuiHeaderA, 0.1f, 1.f},
    {"cui_text_a", 'f', &g_cfg.cuiTextA, 0.2f, 1.f},
    {"cui_toggle_a", 'f', &g_cfg.cuiToggleA, 0.1f, 1.f},
    {"cui_slider_a", 'f', &g_cfg.cuiSliderA, 0.1f, 1.f},
    {"cui_primary_a", 'f', &g_cfg.cuiPrimaryA, 0.1f, 1.f},
    {"cui_hint_a", 'f', &g_cfg.cuiHintA, 0.f, 1.f},
    {"cui_glow_k", 'f', &g_cfg.cuiGlowK, 0.f, 3.f},
    {"cui_header_speed", 'f', &g_cfg.cuiHeaderSpeed, 0.2f, 3.f},
    {"cui_panel_speed", 'f', &g_cfg.cuiPanelSpeed, 0.2f, 3.f},
    {"cui_item_speed", 'f', &g_cfg.cuiItemSpeed, 0.2f, 3.f},
    {"cui_popup_speed", 'f', &g_cfg.cuiPopupSpeed, 0.2f, 3.f},
    {"cui_hover_anim", 'i', &g_cfg.cuiHoverAnim, 0, 2},
    {"cui_shadow_a", 'f', &g_cfg.cuiShadowA, 0.f, 2.f},
    {"cui_shadow_size", 'f', &g_cfg.cuiShadowSize, 0.2f, 3.f},
    {"cui_item_shadow", 'f', &g_cfg.cuiItemShadow, 0.f, 1.f},
    {"cui_border_w", 'f', &g_cfg.cuiBorderW, 0.f, 4.f},
    {"cui_border_a", 'f', &g_cfg.cuiBorderA, 0.f, 3.f},
    {"cui_pad_x", 'f', &g_cfg.cuiPadX, 0.2f, 2.f},
    {"cui_top_pad", 'f', &g_cfg.cuiTopPad, -60.f, 300.f},
    {"cui_header_gap", 'f', &g_cfg.cuiHeaderGap, 0.f, 120.f},
    {"cui_text_pad", 'f', &g_cfg.cuiTextPad, 6.f, 60.f},
    // watermark, information panel, radar, hidden elements
    {"wm_frame", 'b', &g_cfg.wmFrame},
    {"wm_graph", 'b', &g_cfg.wmGraph},
    {"wm_border", 'b', &g_cfg.wmBorder},
    {"wm_text_accent", 'b', &g_cfg.wmTextAccent},
    COL3("wm_bg", g_cfg.wmBgCol),
    {"wm_off_x", 'f', &g_cfg.wmOffX, -900.f, 900.f},
    {"wm_off_y", 'f', &g_cfg.wmOffY, -600.f, 600.f},
    {"wm_note", 's', &g_cfg.wmNote}, {"wm_order", 's', &g_cfg.wmOrder}, {"wm_note_on", 'b', &g_cfg.wmNoteOn}, {"wm_date", 'b', &g_cfg.wmDate}, {"wm_run", 'b', &g_cfg.wmRun},
    {"wm_enemy", 'b', &g_cfg.wmEnemy}, {"wm_mods", 'b', &g_cfg.wmMods}, {"wm_version", 'b', &g_cfg.wmVersion}, {"wm_time_fmt", 'i', &g_cfg.wmTimeFmt, 0, 2},
    {"wm_graph_kind", 'i', &g_cfg.wmGraphKind, 0, 1}, {"wm_graph_w", 'f', &g_cfg.wmGraphW, 30.f, 200.f}, {"wm_column", 'b', &g_cfg.wmColumn}, {"wm_rad_on", 'b', &g_cfg.wmRadOn},
    {"wm_upper", 'b', &g_cfg.wmUpper}, {"wm_outline", 'b', &g_cfg.wmOutline}, {"wm_pulse", 'b', &g_cfg.wmPulse}, {"wm_height", 'f', &g_cfg.wmHeight, 22.f, 64.f}, {"wm_pad", 'f', &g_cfg.wmPad, 4.f, 40.f},
    {"wm_gap", 'f', &g_cfg.wmGap, 2.f, 30.f}, {"wm_rad", 'f', &g_cfg.wmRad, 0.f, 32.f}, {"wm_text_k", 'f', &g_cfg.wmTextK, 0.6f, 1.6f}, {"wm_space", 'f', &g_cfg.wmSpace, 0.f, 8.f},
    {"wm_font", 'i', &g_cfg.wmFont, 0, 3}, {"wm_sep", 'i', &g_cfg.wmSep, 0, 4}, {"wm_line", 'i', &g_cfg.wmLine, 0, 4}, {"wm_icon", 'i', &g_cfg.wmIcon, 0, 10}, {"wm_fill", 'i', &g_cfg.wmFill, 0, 2},
    COL3("wm_fill_col", g_cfg.wmFillCol), {"wm_opacity", 'f', &g_cfg.wmOpacity, 0.1f, 1.f}, {"wm_col_on", 'b', &g_cfg.wmColOn},
    COL3("wm_col_name", g_cfg.wmNameCol), COL3("wm_col_text", g_cfg.wmTextCol), COL3("wm_col_sep", g_cfg.wmSepCol), COL3("wm_col_dot", g_cfg.wmDotCol), COL3("wm_col_edge", g_cfg.wmEdgeCol), COL3("wm_col_glow", g_cfg.wmGlowCol),
    {"wm_fx", 'i', &g_cfg.wmFx, 0, 6}, {"wm_fx_all", 'b', &g_cfg.wmFxAll}, {"wm_fx_speed", 'f', &g_cfg.wmFxSpeed, 0.2f, 4.f}, {"wm_edge", 'i', &g_cfg.wmEdge, 0, 3}, {"wm_edge_w", 'f', &g_cfg.wmEdgeW, 1.f, 5.f},
    {"wm_edge_a", 'f', &g_cfg.wmEdgeA, 0.f, 1.f}, {"wm_glow", 'f', &g_cfg.wmGlow, 0.f, 1.f}, {"wm_shadow", 'f', &g_cfg.wmShadow, 0.f, 1.f}, {"wm_show", 'i', &g_cfg.wmShow, 0, 3}, {"wm_enter", 'i', &g_cfg.wmEnter, 0, 1},
    {"hud_on", 'b', &g_cfg.hudOn},
    {"hud_pos", 'i', &g_cfg.hudPos, 0, 3},
    {"hud_scale", 'f', &g_cfg.hudScale, 0.7f, 1.8f},
    {"hud_alpha", 'f', &g_cfg.hudAlpha, 0.f, 1.f},
    {"hud_off_y", 'f', &g_cfg.hudOffY, 0.f, 600.f},
    {"hud_day", 'b', &g_cfg.hudDay},
    {"hud_enemy", 'b', &g_cfg.hudEnemy},
    {"hud_items", 'b', &g_cfg.hudItems},
    {"hud_coins", 'b', &g_cfg.hudCoins},
    {"hud_coords", 'b', &g_cfg.hudCoords},
    {"hud_mods", 'b', &g_cfg.hudMods},
    {"radar_on", 'b', &g_cfg.radarOn},
    {"radar_items", 'b', &g_cfg.radarItems},
    {"radar_pos", 'i', &g_cfg.radarPos, 0, 3},
    {"radar_size", 'f', &g_cfg.radarSize, 100.f, 360.f},
    {"radar_range", 'f', &g_cfg.radarRange, 5.f, 80.f},
    {"clean_screen", 'b', &g_cfg.cleanScreen},
    {"menu_desc", 'b', &g_cfg.menuDesc},
    {"menu_icons", 'b', &g_cfg.menuIcons},
    {"menu_glow", 'b', &g_cfg.menuGlow},
    {"menu_style", 'i', &g_cfg.menuStyle, 0, 3}, {"menu_rows", 'i', &g_cfg.menuRows, 0, 1}, {"menu_tab_h", 'f', &g_cfg.menuTabH, 30.f, 50.f}, {"menu_tab_look", 'i', &g_cfg.menuTabLook, 0, 2},
    {"menu_group_caps", 'b', &g_cfg.menuGroupCaps}, {"menu_groups", 's', &g_cfg.menuGroups}, {"menu_group0", 's', &g_cfg.menuGroupName[0]}, {"menu_group1", 's', &g_cfg.menuGroupName[1]},
    {"menu_group2", 's', &g_cfg.menuGroupName[2]}, {"menu_group3", 's', &g_cfg.menuGroupName[3]}, {"menu_group4", 's', &g_cfg.menuGroupName[4]},
    {"menu_decor", 'i', &g_cfg.menuDecor, 0, 5},
    {"menu_decor_k", 'f', &g_cfg.menuDecorK, 0.2f, 2.f},
    {"menu_side_right", 'b', &g_cfg.menuSideRight},
    {"menu_hide", 'i', &g_cfg.menuHide, 0, 67108864.f},
    {"menu_order", 's', &g_cfg.menuOrder},
    {"menu_font", 'i', &g_cfg.menuFont, 0, 6},
    {"menu_row", 'f', &g_cfg.menuRow, 0.85f, 1.4f},
    {"menu_gap", 'f', &g_cfg.menuGap, 0.f, 20.f},
    {"menu_fill", 'i', &g_cfg.menuFill, 0, 1},
    COL3("menu_bg2", g_cfg.menuBg2),
    {"menu_fill_angle", 'f', &g_cfg.menuFillAngle, 0.f, 360.f},
    {"menu_pattern", 'i', &g_cfg.menuPattern, 0, 3},
    {"menu_pattern_a", 'f', &g_cfg.menuPatternA, 0.f, 0.3f},
    {"menu_outline", 'i', &g_cfg.menuOutline, 0, 2},
    {"menu_shadow", 'f', &g_cfg.menuShadow, 0.f, 2.f},
    COL3("menu_text", g_cfg.menuText), COL3("menu_text2", g_cfg.menuText2), COL3("menu_card", g_cfg.menuCard),
    {"menu_card_a", 'f', &g_cfg.menuCardA, 0.f, 1.f},
    {"menu_card_radius", 'f', &g_cfg.menuCardRadius, 0.f, 22.f},
    {"menu_card_border", 'f', &g_cfg.menuCardBorder, 0.f, 5.f},
    {"menu_switch", 'i', &g_cfg.menuSwitch, 0, 3},
    {"menu_slider", 'i', &g_cfg.menuSlider, 0, 2},
    {"accent_rainbow", 'b', &g_cfg.accentRainbow},
    {"accent_rainbow_speed", 'f', &g_cfg.accentRainbowSpeed, 0.1f, 5.f},
    // blur
    {"blur_on", 'b', &g_cfg.blurOn},
    {"blur_power", 'f', &g_cfg.blurPower, 0.f, 1.f},
    {"blur_tint", 'f', &g_cfg.blurTint, 0.f, 1.f},
    {"blur_sat", 'f', &g_cfg.blurSat, 0.f, 2.f},
    {"blur_menu", 'b', &g_cfg.blurMenu},
    {"blur_cui", 'b', &g_cfg.blurCui},
    {"blur_toast", 'b', &g_cfg.blurToast},
    {"blur_hud", 'b', &g_cfg.blurHud},
    {"blur_back", 'b', &g_cfg.blurBack},
    // PvP
    {"pvp_mode", 'i', &g_cfg.pvpMode, 0, 6},
    {"home_quick", 'b', &g_cfg.homeQuick}, {"home_tabs", 'b', &g_cfg.homeTabs}, {"home_info", 'b', &g_cfg.homeInfo}, {"home_first", 'i', &g_cfg.homeFirst, 0, 1}, {"home_hide", 'i', &g_cfg.homeHide, 0, 511},
    {"pvp_best_wave", 'i', &g_cfg.pvpBestWave, 0, 9999},
    {"pvp_best_kills", 'i', &g_cfg.pvpBestKills, 0, 9999},
    {"pvp_best_time", 'f', &g_cfg.pvpBestTime, 0.f, 86400.f},
    {"pvp_level", 'i', &g_cfg.pvpLevel, 0, 5},
    {"pvp_rounds", 'i', &g_cfg.pvpRounds, 1, 20},
    {"pvp_hp_mine", 'f', &g_cfg.pvpHpMine, 20.f, 500.f},
    {"pvp_hp_his", 'f', &g_cfg.pvpHpHis, 20.f, 1000.f},
    {"pvp_dmg_mine", 'f', &g_cfg.pvpDmgMine, 5.f, 300.f},
    {"pvp_dmg_his", 'f', &g_cfg.pvpDmgHis, 5.f, 200.f},
    {"pvp_respawn", 'f', &g_cfg.pvpRespawn, 1.f, 30.f},
    {"pvp_hunt", 'b', &g_cfg.pvpHunt},
    {"pvp_grab", 'b', &g_cfg.pvpGrab},
    {"pvp_heal", 'b', &g_cfg.pvpHeal},
    {"pvp_fx", 'b', &g_cfg.pvpFx},
    {"world_log", 'b', &g_cfg.worldLog},
    {"rewind_speed", 'f', &g_cfg.rewindSpeed, 1.f, 8.f},
    {"rewind_foes", 'b', &g_cfg.rewindFoes},
    {"auto_on", 'b', &g_cfg.autoOn},
    {"auto_rules", 's', &g_cfg.autoRules},
    {"auto_slow", 'f', &g_cfg.autoSlow, 0.1f, 0.9f},
    {"sense_on", 'b', &g_cfg.senseOn},
    {"sense_dist", 'f', &g_cfg.senseDist, 5.f, 40.f},
    // the pointer, routes, training
    {"guide_on", 'b', &g_cfg.guideOn}, {"guide_style", 'i', &g_cfg.guideStyle, 0, 2}, {"guide_accent", 'b', &g_cfg.guideAccent}, {"guide_name", 'b', &g_cfg.guideName},
    {"guide_dist", 'b', &g_cfg.guideDist}, {"guide_line", 'b', &g_cfg.guideLine}, COL3("guide_col", g_cfg.guideCol), {"guide_size", 'f', &g_cfg.guideSize, 0.6f, 2.f},
    {"guide_alpha", 'f', &g_cfg.guideAlpha, 0.2f, 1.f}, {"guide_ring", 'f', &g_cfg.guideRing, 0.06f, 0.42f},
    {"route_on", 'b', &g_cfg.routeOn}, {"route_auto", 'b', &g_cfg.routeAuto}, {"route_early", 'b', &g_cfg.routeEarly}, {"route_tell", 'b', &g_cfg.routeTell},
    {"route_name", 's', &g_cfg.routeName}, {"route_reach", 'f', &g_cfg.routeReach, 1.f, 6.f}, {"route_panel", 'b', &g_cfg.routePanel}, {"route_texts", 'b', &g_cfg.routeTexts},
    {"route_count", 'b', &g_cfg.routeCount}, {"route_pos", 'i', &g_cfg.routePos, 0, 3}, {"route_next", 'i', &g_cfg.routeNext, 0, 8}, {"route_scale", 'f', &g_cfg.routeScale, 0.7f, 1.8f},
    {"route_alpha", 'f', &g_cfg.routeAlpha, 0.f, 1.f}, {"route_off_y", 'f', &g_cfg.routeOffY, 0.f, 600.f},
    {"moment_slot", 'i', &g_cfg.momentSlot, 0, 2}, {"moment_foes", 'b', &g_cfg.momentFoes}, {"moment_item", 'b', &g_cfg.momentItem}, {"caught_act", 'i', &g_cfg.caughtAct, 0, 2},
    {"kit_on", 'b', &g_cfg.kitOn}, {"kit_day", 'b', &g_cfg.kitDay}, {"kit_item", 's', &g_cfg.kitItem}, {"kit_mark", 's', &g_cfg.kitMark},
    {"slot1", 's', &g_cfg.slotItem[0]}, {"slot2", 's', &g_cfg.slotItem[1]}, {"slot3", 's', &g_cfg.slotItem[2]}, {"slot4", 's', &g_cfg.slotItem[3]}, {"slot5", 's', &g_cfg.slotItem[4]}, {"slot6", 's', &g_cfg.slotItem[5]},
    // crosshair, keys, speed
    {"cross_on", 'b', &g_cfg.crossOn}, {"cross_style", 'i', &g_cfg.crossStyle, 0, 5}, {"cross_outline", 'b', &g_cfg.crossOutline}, {"cross_dot", 'b', &g_cfg.crossDot}, {"cross_accent", 'b', &g_cfg.crossAccent},
    {"cross_size", 'f', &g_cfg.crossSize, 1.f, 40.f}, {"cross_thick", 'f', &g_cfg.crossThick, 1.f, 8.f}, {"cross_gap", 'f', &g_cfg.crossGap, 0.f, 24.f}, {"cross_alpha", 'f', &g_cfg.crossAlpha, 0.1f, 1.f}, COL3("cross_col", g_cfg.crossCol),
    {"keys_on", 'b', &g_cfg.keysOn}, {"keys_move", 'b', &g_cfg.keysMove}, {"keys_extra", 'b', &g_cfg.keysExtra}, {"keys_mouse", 'b', &g_cfg.keysMouse}, {"keys_accent", 'b', &g_cfg.keysAccent},
    {"keys_pos", 'i', &g_cfg.keysPos, 0, 3}, {"keys_look", 'i', &g_cfg.keysLook, 0, 2}, {"keys_scale", 'f', &g_cfg.keysScale, 0.6f, 2.f}, {"keys_alpha", 'f', &g_cfg.keysAlpha, 0.1f, 1.f},
    {"keys_rad", 'f', &g_cfg.keysRad, 0.f, 20.f}, {"keys_off_x", 'f', &g_cfg.keysOffX, 0.f, 1600.f}, {"keys_off_y", 'f', &g_cfg.keysOffY, 0.f, 900.f}, COL3("keys_col", g_cfg.keysCol), {"keys_own", 's', &g_cfg.keysOwn},
    {"speed_on", 'b', &g_cfg.speedOn}, {"speed_top", 'b', &g_cfg.speedTop}, {"speed_bar", 'b', &g_cfg.speedBar}, {"speed_accent", 'b', &g_cfg.speedAccent}, {"speed_pos", 'i', &g_cfg.speedPos, 0, 1},
    {"speed_scale", 'f', &g_cfg.speedScale, 0.6f, 2.5f}, {"speed_off", 'f', &g_cfg.speedOff, 20.f, 400.f}, COL3("speed_col", g_cfg.speedCol),
    // the way, the enemies, the escapes, the ghost
    {"nav_on", 'b', &g_cfg.navOn}, {"nav_style", 'i', &g_cfg.navStyle, 0, 3}, {"nav_accent", 'b', &g_cfg.navAccent}, COL3("nav_col", g_cfg.navCol), {"nav_width", 'f', &g_cfg.navWidth, 0.5f, 2.5f},
    {"nav_alpha", 'f', &g_cfg.navAlpha, 0.2f, 1.f}, {"nav_speed", 'f', &g_cfg.navSpeed, 0.f, 3.f}, {"nav_far", 'f', &g_cfg.navFar, 8.f, 120.f}, {"nav_end", 'b', &g_cfg.navEnd},
    {"nav_avoid", 'b', &g_cfg.navAvoid}, {"nav_avoid_dist", 'f', &g_cfg.navAvoidR, 3.f, 20.f},
    {"foe_way", 'b', &g_cfg.foeWay}, {"foe_dest", 'b', &g_cfg.foeDest}, {"foe_look", 'b', &g_cfg.foeLook}, {"foe_state", 'b', &g_cfg.foeState}, {"foe_main", 'b', &g_cfg.foeMain},
    {"foe_state_col", 'b', &g_cfg.foeStateCol}, {"foe_alpha", 'f', &g_cfg.foeAlpha, 0.2f, 1.f}, {"foe_far", 'f', &g_cfg.foeFar, 8.f, 150.f},
    {"hide_show", 'b', &g_cfg.hideShow}, {"hide_far", 'f', &g_cfg.hideFar, 4.f, 60.f}, COL3("hide_col", g_cfg.hideCol),
    {"esc_exit", 'i', &g_cfg.escExit, 0, 5}, {"esc_help", 'b', &g_cfg.escHelp}, {"esc_tell", 'b', &g_cfg.escTell},
    {"ghost_rec", 'b', &g_cfg.ghostRec}, {"ghost_on", 'b', &g_cfg.ghostOn}, {"ghost_loop", 'b', &g_cfg.ghostLoop}, {"ghost_file", 's', &g_cfg.ghostFile}, {"ghost_look", 'i', &g_cfg.ghostLook, 0, 2},
    {"ghost_trail", 'b', &g_cfg.ghostTrail}, {"ghost_sec", 'f', &g_cfg.ghostSec, 1.f, 15.f}, {"ghost_label", 'b', &g_cfg.ghostLabel}, {"ghost_accent", 'b', &g_cfg.ghostAccent}, COL3("ghost_col", g_cfg.ghostCol), {"ghost_alpha", 'f', &g_cfg.ghostAlpha, 0.15f, 1.f},
    // playing together
    {"party_on", 'b', &g_cfg.partyOn}, {"party_pause", 'b', &g_cfg.partyPause}, {"party_open", 'b', &g_cfg.partyOpen}, {"party_pics", 'b', &g_cfg.partyPics}, {"party_round", 'b', &g_cfg.partyRound}, {"party_edge", 'b', &g_cfg.partyEdge}, {"party_ping", 'b', &g_cfg.partyPing}, {"party_friends", 'b', &g_cfg.partyFriends}, {"party_chat", 'b', &g_cfg.partyChat},
    {"party_style", 'i', &g_cfg.partyStyle, 0, 1}, {"party_strip_width", 'f', &g_cfg.partyStripW, 52.f, 120.f}, {"party_strip_speed", 'f', &g_cfg.partyStripSpeed, 4.f, 30.f}, {"party_strip_stay", 'f', &g_cfg.partyStripStay, 0.f, 2.f}, {"party_strip_pin", 'b', &g_cfg.partyPin}, {"party_strip_friends", 'b', &g_cfg.partyStripPals},
    {"party_side", 'i', &g_cfg.partySide, 0, 2}, {"party_align", 'i', &g_cfg.partyAlign, 0, 2}, {"party_rows", 'i', &g_cfg.partyRows, 2, 10}, {"party_scale", 'f', &g_cfg.partyScale, 0.7f, 1.5f}, {"party_width", 'f', &g_cfg.partyW, 280.f, 480.f}, {"party_alpha", 'f', &g_cfg.partyAlpha, 0.2f, 1.f}, {"party_radius", 'f', &g_cfg.partyRadius, 0.f, 28.f},
    {"net_access", 'i', &g_cfg.netAccess, 0, 2}, {"net_size", 'i', &g_cfg.netSize, 2, 4}, {"net_auto", 'b', &g_cfg.netAuto}, {"net_invites", 'b', &g_cfg.netInvites}, {"net_toasts", 'b', &g_cfg.netToasts},
    {"net_doors", 'b', &g_cfg.netDoors}, {"net_items", 'b', &g_cfg.netItems}, {"net_puzzles", 'b', &g_cfg.netPuzzles}, {"net_foes", 'b', &g_cfg.netFoes}, {"net_escape", 'b', &g_cfg.netEscape}, {"net_days", 'b', &g_cfg.netDays},
    {"net_hat", 'i', &g_cfg.netHat, 0, 4}, {"net_accent", 'b', &g_cfg.netAccent}, COL3("net_col", g_cfg.netCol), {"net_figure", 'i', &g_cfg.netFigure, 0, 2}, {"net_glow", 'f', &g_cfg.netGlow, 0.f, 1.f}, {"net_tall", 'f', &g_cfg.netTall, 0.6f, 1.4f}, {"net_wide", 'f', &g_cfg.netWide, 0.6f, 1.8f},
    {"net_tag", 'b', &g_cfg.netTag}, {"net_tag_own", 'b', &g_cfg.netTagOwn}, {"net_tag_dist", 'b', &g_cfg.netTagDist}, {"net_tag_item", 'b', &g_cfg.netTagItem}, {"net_tag_state", 'b', &g_cfg.netTagState}, {"net_tag_scale", 'f', &g_cfg.netTagScale, 0.7f, 1.8f}, {"net_tag_far", 'f', &g_cfg.netTagFar, 5.f, 120.f},
    {"net_arrow", 'b', &g_cfg.netArrow}, {"net_ping_time", 'f', &g_cfg.netPingTime, 3.f, 30.f}, {"net_ping_beam", 'b', &g_cfg.netPingBeam},
    {"net_chat_on", 'b', &g_cfg.netChatOn}, {"net_chat_back", 'b', &g_cfg.netChatBack}, {"net_chat_pos", 'i', &g_cfg.netChatPos, 0, 3}, {"net_chat_rows", 'i', &g_cfg.netChatRows, 2, 12}, {"net_chat_time", 'f', &g_cfg.netChatTime, 3.f, 30.f}, {"net_chat_scale", 'f', &g_cfg.netChatScale, 0.7f, 1.8f}, {"net_chat_alpha", 'f', &g_cfg.netChatAlpha, 0.1f, 1.f},
    // warning at the edges, widgets, places
    {"dang_on", 'b', &g_cfg.dangOn}, {"dang_style", 'i', &g_cfg.dangStyle, 0, 2}, {"dang_dist", 'f', &g_cfg.dangDist, 4.f, 40.f}, {"dang_power", 'f', &g_cfg.dangPower, 0.1f, 1.f}, {"dang_pulse", 'b', &g_cfg.dangPulse}, {"dang_state", 'b', &g_cfg.dangState}, COL3("dang_col", g_cfg.dangCol),
#define WIDGET(p, i, looks) {p "_on", 'b', &g_cfg.wid[i].on}, {p "_accent", 'b', &g_cfg.wid[i].accent}, {p "_back", 'b', &g_cfg.wid[i].back}, {p "_look", 'i', &g_cfg.wid[i].look, 0, looks - 1}, \
    {p "_x", 'f', &g_cfg.wid[i].x, -1.f, 1.f}, {p "_y", 'f', &g_cfg.wid[i].y, -1.f, 1.f}, {p "_scale", 'f', &g_cfg.wid[i].scale, 0.6f, 2.f}, {p "_alpha", 'f', &g_cfg.wid[i].alpha, 0.1f, 1.f}, COL3(p "_col", g_cfg.wid[i].col)
    WIDGET("w_compass", WG_Compass, 3), WIDGET("w_map", WG_Map, 3), WIDGET("w_foes", WG_Foes, 3), WIDGET("w_escape", WG_Escape, 3), WIDGET("w_turn", WG_Turn, 3), WIDGET("w_use", WG_Use, 3), WIDGET("w_ghost", WG_Ghost, 3), WIDGET("w_timer", WG_Timer, 5),
#undef WIDGET
    {"wd_theme", 'b', &g_cfg.wdTheme}, {"wd_alarm", 'b', &g_cfg.wdAlarm}, {"wd_tint", 'f', &g_cfg.wdTint, 0.f, 0.6f}, {"wd_edge", 'f', &g_cfg.wdEdge, 0.f, 1.f}, {"wd_round", 'f', &g_cfg.wdRound, 0.f, 2.f},
    {"tm_digits", 'i', &g_cfg.tmDigits, 0, 3}, {"tm_splits", 'i', &g_cfg.tmSplits, 0, 6}, {"tm_label", 'b', &g_cfg.tmLabel}, {"tm_best", 'b', &g_cfg.tmBest}, {"tm_bar", 'b', &g_cfg.tmBar}, {"tm_grad", 'b', &g_cfg.tmGrad}, {"tm_hide_game", 'b', &g_cfg.tmHideGame}, {"tm_glow", 'f', &g_cfg.tmGlow, 0.f, 1.f},
    {"cmp_w", 'f', &g_cfg.cmpW, 240.f, 1100.f}, {"cmp_view", 'f', &g_cfg.cmpView, 90.f, 360.f}, {"cmp_foes", 'b', &g_cfg.cmpFoes}, {"cmp_items", 'b', &g_cfg.cmpItems}, {"cmp_marks", 'b', &g_cfg.cmpMarks}, {"cmp_hide", 'b', &g_cfg.cmpHide}, {"cmp_goal", 'b', &g_cfg.cmpGoal},
    {"map_size", 'f', &g_cfg.mapSize, 120.f, 420.f}, {"map_range", 'f', &g_cfg.mapRange, 8.f, 50.f}, {"map_turn", 'b', &g_cfg.mapTurn}, {"map_items", 'b', &g_cfg.mapItems}, {"map_foes", 'b', &g_cfg.mapFoes},
    {"foes_most", 'i', &g_cfg.foesMost, 1, 6}, {"esc_rows", 'i', &g_cfg.escRows, 0, 8}, {"hud_snap", 'b', &g_cfg.hudSnap},
    {"pl_hud_x", 'f', &g_cfg.place[PL_Hud][0], -1.f, 1.f}, {"pl_hud_y", 'f', &g_cfg.place[PL_Hud][1], -1.f, 1.f}, {"pl_radar_x", 'f', &g_cfg.place[PL_Radar][0], -1.f, 1.f}, {"pl_radar_y", 'f', &g_cfg.place[PL_Radar][1], -1.f, 1.f},
    {"pl_route_x", 'f', &g_cfg.place[PL_Route][0], -1.f, 1.f}, {"pl_route_y", 'f', &g_cfg.place[PL_Route][1], -1.f, 1.f}, {"pl_keys_x", 'f', &g_cfg.place[PL_Keys][0], -1.f, 1.f}, {"pl_keys_y", 'f', &g_cfg.place[PL_Keys][1], -1.f, 1.f},
    {"pl_speed_x", 'f', &g_cfg.place[PL_Speed][0], -1.f, 1.f}, {"pl_speed_y", 'f', &g_cfg.place[PL_Speed][1], -1.f, 1.f},
    // hitboxes
    {"esp_npc_mask", 'i', &g_cfg.espNpcMask},
    {"esp_npc_dist", 'f', &g_cfg.espNpcDist, 5.f, 300.f},
    {"esp_near", 'b', &g_cfg.espNear},
    {"esp_label_style", 'i', &g_cfg.espLabelStyle, 0, 3},
    {"esp_cat_on", 'b', &g_cfg.espCatOn},
    {"esp_cat_mask", 'i', &g_cfg.espCatMask, 0, 31},
    COL3("esp_cat_key", g_cfg.espCatCol[IT_Key]), COL3("esp_cat_tool", g_cfg.espCatCol[IT_Tool]),
    COL3("esp_cat_weapon", g_cfg.espCatCol[IT_Weapon]), COL3("esp_cat_part", g_cfg.espCatCol[IT_Part]),
    COL3("esp_cat_other", g_cfg.espCatCol[IT_Other]),
    // notifications
    {"toast_anim", 'i', &g_cfg.toastAnim, 0, 3},
    {"toast_style", 'i', &g_cfg.toastStyle, 0, 2},
    {"toast_mute", 'i', &g_cfg.toastMute, 0, 31},
    {"toast_max", 'i', &g_cfg.toastMax, 1, 8},
    {"toast_speed", 'f', &g_cfg.toastSpeed, 0.3f, 3.f},
    {"toast_alpha", 'f', &g_cfg.toastAlpha, 0.3f, 1.f},
    {"toast_icon", 'b', &g_cfg.toastIcon},
    {"toast_bar", 'b', &g_cfg.toastBar},
    {"toast_col_on", 'b', &g_cfg.toastColOn},
    COL3("toast_info", g_cfg.toastCol[TK_Info]), COL3("toast_ok", g_cfg.toastCol[TK_Success]),
    COL3("toast_warn", g_cfg.toastCol[TK_Warning]), COL3("toast_err", g_cfg.toastCol[TK_Error]),
    {"theme", 's', &g_cfg.theme},
#define BIND(k, a) {"bind_" k, 'i', &g_cfg.binds[a], 0, 254}
    BIND("restart", BA_Restart), BIND("pause", BA_Pause), BIND("to_menu", BA_ToMenu), BIND("god", BA_God), BIND("invisible", BA_Invisible),
    BIND("freeze", BA_Freeze), BIND("fly", BA_Fly), BIND("noclip", BA_Noclip), BIND("speed", BA_Speed), BIND("fov", BA_Fov), BIND("time", BA_Time),
    BIND("full_bright", BA_FullBright), BIND("hitboxes", BA_Hitboxes), BIND("radar", BA_Radar), BIND("hud", BA_Hud), BIND("clean", BA_Clean), BIND("rewind", BA_Rewind), BIND("mark", BA_Mark), BIND("return", BA_Return),
    BIND("step_next", BA_StepNext), BIND("step_back", BA_StepBack), BIND("guide", BA_Guide), BIND("moment_save", BA_MomentSave), BIND("moment_load", BA_MomentLoad), BIND("crosshair", BA_Crosshair),
    BIND("navi", BA_Navi), BIND("hide_way", BA_HideWay), BIND("helper", BA_Helper), BIND("foe_ways", BA_FoeWays), BIND("ghost", BA_Ghost), BIND("ghost_start", BA_GhostStart), BIND("widgets", BA_Widgets), BIND("timer", BA_Timer), BIND("native", BA_Native), BIND("net_chat", BA_NetChat), BIND("net_ping", BA_NetPing),
    BIND("slot1", BA_Slot1), BIND("slot2", BA_Slot2), BIND("slot3", BA_Slot3), BIND("slot4", BA_Slot4), BIND("slot5", BA_Slot5), BIND("slot6", BA_Slot6),
#undef BIND
    {"bind_confirm", 'b', &g_cfg.bindConfirm},
    {"bind_toast", 'b', &g_cfg.bindToast},
};
// The same setting inside another Config object.
void* In(Config& c, const Entry& e) { return (char*)&c + ((char*)e.ptr - (char*)&g_cfg); }
const void* In(const Config& c, const Entry& e) { return (const char*)&c + ((char*)e.ptr - (char*)&g_cfg); }
void CopyEntry(Config& dst, const Config& src, const Entry& e) {
    if (e.type == 'b') *static_cast<bool*>(In(dst, e)) = *static_cast<const bool*>(In(src, e));
    else if (e.type == 'f') *static_cast<float*>(In(dst, e)) = *static_cast<const float*>(In(src, e));
    else if (e.type == 's') *static_cast<std::string*>(In(dst, e)) = *static_cast<const std::string*>(In(src, e));
    else *static_cast<int*>(In(dst, e)) = *static_cast<const int*>(In(src, e));
}
void SetEntry(const Entry& e, const char* v) {
    if (e.type == 'b') *static_cast<bool*>(e.ptr) = atoi(v) != 0;
    else if (e.type == 'f') *static_cast<float*>(e.ptr) = (float)atof(v);
    else if (e.type == 's') *static_cast<std::string*>(e.ptr) = v;
    else *static_cast<int*>(e.ptr) = atoi(v);
}
std::string Clean(const std::string& s) {  // one line, no field separators
    std::string o;
    for (char c : s) o += (c == '\n' || c == '\r' || c == '|') ? '/' : c;
    return o;
}
// "a|b|c" -> fields; the last field keeps the rest of the line
std::vector<std::string> Split(const std::string& s, size_t n) {
    std::vector<std::string> out;
    size_t p = 0;
    while (out.size() + 1 < n) {
        size_t q = s.find('|', p);
        if (q == std::string::npos) break;
        out.push_back(s.substr(p, q - p));
        p = q + 1;
    }
    out.push_back(s.substr(p));
    while (out.size() < n) out.emplace_back();
    return out;
}
float g_dirtyTimer = -1.f;
std::wstring W(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}
}

// Keeps every value inside the range the UI allows (config files can be edited by hand).
static void ConfigSanitize(Config& c) {
    // written so that NaN fails every check
    if (!(c.speedMul >= 1.1f && c.speedMul <= 6.f)) c.speedMul = 2.f;
    if (!(c.flySpeed >= 1.f && c.flySpeed <= 40.f)) c.flySpeed = 7.f;
    if (!(c.opacity >= 0.5f && c.opacity <= 1.f)) c.opacity = 0.95f;
    if (!(c.animSpeed >= 0.25f && c.animSpeed <= 3.f)) c.animSpeed = 1.f;
    if (!(c.fbStrength >= 0.1f && c.fbStrength <= 3.f)) c.fbStrength = 1.f;
    for (float& x : c.accent) if (!(x >= 0 && x <= 1)) x = 0.5f;
    if (c.tab < 0 || c.tab > 24) c.tab = 0;
    if (c.autoRules.size() > 600) c.autoRules.clear();
    if (c.menuStyle < 2) c.menuStyle = 2;              // the window and the list are gone
    for (auto& e : g_entries) {
        if (!(e.lo < e.hi)) continue;
        if (e.type == 'f') { float& v = *static_cast<float*>(In(c, e)); v = v == v ? std::clamp(v, e.lo, e.hi) : e.lo; }
        else if (e.type == 'i') { int& v = *static_cast<int*>(In(c, e)); v = std::clamp(v, (int)e.lo, (int)e.hi); }
    }
    {
        auto clampi = [](int& v, int lo, int hi) { v = std::clamp(v, lo, hi); };
        auto clampf = [](float& v, float lo, float hi) { if (!(v >= lo && v <= hi)) v = std::clamp(v == v ? v : lo, lo, hi); };
        clampi(c.cuiSubTab, 0, 9); clampi(c.cuiLayout, 0, 3); clampi(c.cuiColumns, 1, 4); clampi(c.cuiBg, 0, 5);
        clampi(c.cuiHeaderAlign, 0, 1); clampi(c.cuiBtnStyle, 0, 8); clampi(c.cuiAlign, 0, 2);
        clampi(c.cuiPrimaryPlace, 0, 2); clampi(c.cuiPrimaryStyle, 0, 3); clampi(c.cuiSubMode, 0, 3);
        clampi(c.cuiPopupAnim, 0, 4); clampi(c.cuiPageAnim, 0, 5);
        clampf(c.cuiPanelW, 0.2f, 1.f); clampf(c.cuiOffX, -800.f, 800.f); clampf(c.cuiOffY, -400.f, 400.f);
        clampf(c.cuiScale, 0.6f, 1.6f); clampf(c.cuiDim, 0.f, 1.f); clampf(c.cuiPanelAlpha, 0.f, 1.f);
        clampf(c.cuiGlow, 0.f, 0.4f); clampf(c.cuiTitleScale, 0.3f, 1.6f); clampf(c.cuiItemH, 30.f, 90.f);
        clampf(c.cuiGap, 0.f, 30.f); clampf(c.cuiRadius, 0.f, 45.f); clampf(c.cuiItemAlpha, 0.f, 1.f);
        clampf(c.cuiPrimaryH, 36.f, 110.f); clampf(c.cuiPopupW, 340.f, 1400.f); clampf(c.cuiPopupR, 0.f, 48.f);
        clampf(c.cuiPopupDim, 0.f, 0.95f); clampf(c.cuiPageSpeed, 0.3f, 3.f); clampf(c.cuiStaggerDelay, 0.f, 0.15f);
        for (float& x : c.cuiPanelCol) clampf(x, 0.f, 1.f);
        for (float& x : c.cuiAccent) clampf(x, 0.f, 1.f);
        clampf(c.menuScale, 0.7f, 1.5f); clampf(c.menuW, 640.f, 1300.f); clampf(c.menuH, 440.f, 950.f);
        clampf(c.menuSide, 150.f, 300.f); clampf(c.menuRadius, 0.f, 32.f); clampf(c.menuDim, 0.f, 0.9f);
        for (float& x : c.menuBg) clampf(x, 0.f, 1.f);
        clampi(c.menuAnim, 0, 3); clampi(c.menuKey, 0, 8); clampi(c.wmPos, 0, 5); clampi(c.wmStyle, 0, 4);
        clampf(c.wmScale, 0.6f, 2.f); clampf(c.wmAlpha, 0.2f, 1.f); clampi(c.espBox, 0, 4);
        for (float& x : c.espNpcCol) clampf(x, 0.f, 1.f);
        for (float& x : c.espItemCol) clampf(x, 0.f, 1.f);
        clampf(c.espThick, 0.5f, 4.f); clampf(c.espFill, 0.f, 0.5f); clampf(c.espLabelScale, 0.6f, 2.f);
        clampf(c.espMaxDist, 10.f, 300.f); clampi(c.toastPos, 0, 5); clampf(c.toastTime, 1.f, 10.f);
        clampf(c.fov, 40.f, 130.f); clampf(c.timeScale, 0.1f, 3.f);
        for (int& vk : c.binds) if (!KeyBindable(vk)) vk = 0;
    }
}

// ---------------- looks of the elements, the user's own buttons
namespace {
template <class L, class F> void LookFields(L& l, F f) {      // name, value, range
    f("style", l.style, -1, 12); f("edge", l.edge, 0, 2); f("align", l.align, -1, 2); f("side", l.side, 0, 2); f("icon", l.icon, 0, 60);
    f("glow", l.glow, -1, 1); f("shadow", l.shadow, -1, 1); f("arrow", l.arrow, -1, 1); f("bar", l.bar, -1, 1);
    f("edge_w", l.edgeW, 0.5f, 8.f); f("radius", l.radius, -1.f, 55.f); f("height", l.height, 0.f, 160.f); f("width", l.width, 0.2f, 1.f);
    f("text", l.text, 0.6f, 2.f); f("alpha", l.alpha, 0.1f, 1.f); f("gap", l.gap, 0.f, 80.f);
    f("fill", l.fill, l.fillOn); f("text_col", l.textCol, l.textOn); f("edge_col", l.edgeCol, l.edgeOn); f("accent", l.acc, l.accOn);
}
struct LookWriter {
    std::string out; char b[64];
    void Put(const char* n, const char* v) { if (!out.empty()) out += ';'; out += n; out += ':'; out += v; }
    void operator()(const char* n, const int& v, int, int) { snprintf(b, sizeof b, "%d", v); Put(n, b); }
    void operator()(const char* n, const float& v, float, float) { snprintf(b, sizeof b, "%.3f", v); Put(n, b); }
    void operator()(const char* n, const float (&c)[3], const bool& on) { snprintf(b, sizeof b, "%d,%.3f,%.3f,%.3f", on, c[0], c[1], c[2]); Put(n, b); }
};
struct LookReader {
    const std::string &name, &val;
    void operator()(const char* n, int& v, int lo, int hi) { if (name == n) v = std::clamp(atoi(val.c_str()), lo, hi); }
    void operator()(const char* n, float& v, float lo, float hi) { if (name == n) { float x = (float)atof(val.c_str()); if (x == x) v = std::clamp(x, lo, hi); } }
    void operator()(const char* n, float (&c)[3], bool& on) {
        int o; float x[3];
        if (name != n || sscanf(val.c_str(), "%d,%f,%f,%f", &o, &x[0], &x[1], &x[2]) != 4 || x[0] != x[0] || x[1] != x[1] || x[2] != x[2]) return;
        on = o != 0; for (int i = 0; i < 3; ++i) c[i] = std::clamp(x[i], 0.f, 1.f);
    }
};
std::vector<std::string> LookParts(const std::string& s, size_t end) {
    std::vector<std::string> v;
    for (size_t p = 0; p < end;) { size_t q = std::min(s.find(';', p), end); v.push_back(s.substr(p, q - p)); p = q + 1; }
    return v;
}
void AddButton(std::vector<CuiButton>& v, CuiButton b) {
    if (b.id < 1 || b.id > 9999 || (int)v.size() >= kMaxButtons) return;
    for (auto& x : v) if (x.id == b.id) return;
    b.where = std::clamp(b.where, 0, 2); b.act = std::clamp(b.act, 0, (int)CA_Count - 1); b.arg = std::clamp(b.arg, 0, 999);
    if (b.label.size() > 200) b.label.resize(200);
    if (b.text.size() > 200) b.text.resize(200);
    v.push_back(std::move(b));
}
}
std::string LookText(const CuiLook& l) {
    if (l == CuiLook()) return "";
    CuiLook d; LookWriter a, b;
    LookFields(l, std::ref(a)); LookFields(d, std::ref(b));
    auto x = LookParts(a.out, a.out.size()), y = LookParts(b.out, b.out.size());
    std::string o;
    for (size_t i = 0; i < x.size(); ++i) if (x[i] != y[i]) { if (!o.empty()) o += ';'; o += x[i]; }
    if (!l.sub.empty()) { if (!o.empty()) o += ';'; o += "sub:" + l.sub; }      // the last: it may contain anything
    return o;
}
CuiLook LookParse(const std::string& s) {
    CuiLook l;
    size_t sub = s.rfind("sub:", 0) == 0 ? 0 : s.find(";sub:"), end = std::min(sub, s.size());
    if (sub != std::string::npos) l.sub = s.substr(sub + (sub ? 5 : 4), 200);
    for (auto& p : LookParts(s, end)) {
        size_t c = p.find(':');
        if (c == std::string::npos) continue;
        std::string n = p.substr(0, c), v = p.substr(c + 1);
        LookFields(l, LookReader{n, v});
    }
    return l;
}
int CuiButtonNewId() { int id = 1; for (auto& b : g_cuiButtons) id = std::max(id, b.id + 1); return id; }

void ConfigLoad() {
    FILE* f = _wfopen(W(g_baseDir + "config.ini").c_str(), L"r");
    if (!f) { LOG("config: none, defaults"); return; }
    char line[2048];
    // settings older than the last reset are dropped: defaults are used and written over them
    int settings = 0;
    while (settings == 0 && fgets(line, sizeof line, f)) sscanf(line, "settings_version=%d", &settings);
    if (settings < ZEN_SETTINGS) {
        fclose(f);
        LOG("config: reset by the update (%d < %d), defaults", settings, ZEN_SETTINGS);
        ConfigMarkDirty();
        return;
    }
    rewind(f);
    while (fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char* k = line;
        const char* v = eq + 1;
        if (!strncmp(k, "el.", 3)) {
            auto fl = Split(v, 5);
            CuiElemRule& r = g_cuiRules[k + 3];
            r.place = std::clamp(atoi(fl[0].c_str()), 0, (int)CP_Hidden);
            r.order = atoi(fl[1].c_str());
            int bits = atoi(fl[2].c_str());
            r.accent = bits & 1; r.wide = (bits & 2) != 0; r.native = (bits & 4) != 0;
            r.orig = fl[3]; r.label = fl[4];
            continue;
        }
        if (!strncmp(k, "lk.", 3)) { g_cuiRules[k + 3].look = LookParse(v); continue; }
        if (!strncmp(k, "bt.", 3)) {
            auto fl = Split(v, 5);
            AddButton(g_cuiButtons, {atoi(k + 3), atoi(fl[0].c_str()), atoi(fl[1].c_str()), atoi(fl[2].c_str()), fl[3], fl[4]});
            continue;
        }
        if (!strncmp(k, "pg.", 3)) {
            auto fl = Split(v, 2);
            CuiPageRule r;
            r.mode = std::clamp(atoi(fl[0].c_str()), -1, 3);
            r.title = fl[1];
            g_cuiPages[k + 3] = r;
            continue;
        }
        for (auto& e : g_entries) if (strcmp(e.key, k) == 0) SetEntry(e, v);
    }
    fclose(f);
    ConfigSanitize(g_cfg);
    LOG("config loaded");
}

void ConfigSave() {
    std::string tmp = g_baseDir + "config.ini.tmp";
    FILE* f = _wfopen(W(tmp).c_str(), L"w");
    if (!f) return;
    fprintf(f, "; ZenClient settings (saved automatically)\nsettings_version=%d\n", ZEN_SETTINGS);
    for (auto& e : g_entries) {
        if (e.type == 'b') fprintf(f, "%s=%d\n", e.key, *static_cast<bool*>(e.ptr) ? 1 : 0);
        else if (e.type == 'f') fprintf(f, "%s=%.4f\n", e.key, *static_cast<float*>(e.ptr));
        else if (e.type == 's') fprintf(f, "%s=%s\n", e.key, Clean(*static_cast<std::string*>(e.ptr)).c_str());
        else fprintf(f, "%s=%d\n", e.key, *static_cast<int*>(e.ptr));
    }
    fprintf(f, "; custom UI rules: el.<id>=place|order|flags|original|label, lk.<id>=look, bt.<id>=where|action|number|label|text, pg.<id>=mode|title\n");
    for (auto& [k, r] : g_cuiRules) {
        fprintf(f, "el.%s=%d|%d|%d|%s|%s\n", k.c_str(), r.place, r.order, (r.accent ? 1 : 0) | (r.wide ? 2 : 0) | (r.native ? 4 : 0), Clean(r.orig).c_str(), Clean(r.label).c_str());
        if (std::string lk = Clean(LookText(r.look)); !lk.empty()) fprintf(f, "lk.%s=%s\n", k.c_str(), lk.c_str());
    }
    for (auto& b : g_cuiButtons) fprintf(f, "bt.%d=%d|%d|%d|%s|%s\n", b.id, b.where, b.act, b.arg, Clean(b.label).c_str(), Clean(b.text).c_str());
    for (auto& [k, r] : g_cuiPages)
        fprintf(f, "pg.%s=%d|%s\n", k.c_str(), r.mode, Clean(r.title).c_str());
    bool ok = fflush(f) == 0 && !ferror(f);
    ok = fclose(f) == 0 && ok;
    if (!ok) { DeleteFileW(W(tmp).c_str()); LOG("config: write failed, the previous file is kept"); return; }
    MoveFileExW(W(tmp).c_str(), W(g_baseDir + "config.ini").c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

void ConfigMarkDirty() { g_dirtyTimer = 0.6f; }
int ItemCategory(const std::string& name) {
    std::string n;
    for (char c : name) if (isalpha((unsigned char)c)) n += (char)tolower((unsigned char)c);
    static const struct { const char* word; int cat; } words[] = {   // first match wins
        {"keyboard", IT_Other}, {"spidermeat", IT_Other}, {"meat", IT_Other},
        {"shotgun", IT_Weapon}, {"crossbow", IT_Weapon}, {"slingshot", IT_Weapon}, {"baton", IT_Weapon}, {"arrow", IT_Weapon}, {"dart", IT_Weapon},
        {"ammo", IT_Weapon}, {"bullet", IT_Weapon}, {"shell", IT_Weapon}, {"pepper", IT_Weapon}, {"grenade", IT_Weapon}, {"gun", IT_Weapon}, {"freeze", IT_Weapon},
        {"key", IT_Key}, {"padlockcode", IT_Key}, {"keycard", IT_Key},
        {"plier", IT_Tool}, {"cutter", IT_Tool}, {"hammer", IT_Tool}, {"screwdriver", IT_Tool}, {"wrench", IT_Tool}, {"crowbar", IT_Tool},
        {"remote", IT_Tool}, {"crank", IT_Tool}, {"winch", IT_Tool}, {"handle", IT_Tool}, {"saw", IT_Tool}, {"axe", IT_Tool},
        {"battery", IT_Part}, {"engine", IT_Part}, {"spark", IT_Part}, {"gasoline", IT_Part}, {"cogwheel", IT_Part}, {"fuse", IT_Part}, {"coil", IT_Part},
        {"robo", IT_Part}, {"stabilizer", IT_Part}, {"plank", IT_Part}, {"part", IT_Part}, {"wheel", IT_Part}};
    for (auto& w : words) if (n.find(w.word) != std::string::npos) return w.cat;
    return IT_Other;
}void ConfigTick(float dt) {
    if (g_dirtyTimer < 0 || ThemePreviewActive()) return;   // a preview is never written
    g_dirtyTimer -= dt;
    if (g_dirtyTimer < 0) ConfigSave();
}

void ConfigFlush() {
    if (ThemePreviewActive()) ThemePreviewEnd(false);
    if (g_dirtyTimer < 0) return;
    g_dirtyTimer = -1.f;
    ConfigSave();
}

bool ConfigSetByName(const std::string& key, const std::string& value) {
    if (key == "cui_edit") { g_cfg.cuiEdit = atoi(value.c_str()) != 0; return true; }  // not saved
    for (auto& e : g_entries) {
        if (key != e.key) continue;
        SetEntry(e, value.c_str());
        ConfigMarkDirty();
        return true;
    }
    return false;
}

void CuiResetSettings() {
    if (ThemePreviewActive()) ThemePreviewEnd(true);
    Config d;
    bool on = g_cfg.customUi, edit = g_cfg.cuiEdit;
    int sub = g_cfg.cuiSubTab;
    for (auto& e : g_entries) {
        if (strncmp(e.key, "cui_", 4) != 0) continue;
        void* src = (char*)&d + ((char*)e.ptr - (char*)&g_cfg);
        if (e.type == 'b') *static_cast<bool*>(e.ptr) = *static_cast<bool*>(src);
        else if (e.type == 'f') *static_cast<float*>(e.ptr) = *static_cast<float*>(src);
        else if (e.type == 's') *static_cast<std::string*>(e.ptr) = *static_cast<std::string*>(src);
        else *static_cast<int*>(e.ptr) = *static_cast<int*>(src);
    }
    g_cfg.customUi = on; g_cfg.cuiEdit = edit; g_cfg.cuiSubTab = sub;
    ConfigMarkDirty();
}

// ======================================================================== JSON configs
namespace {
std::string U8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
// keys that describe the UI session rather than settings
// (and the key binds: they stay the same whichever config is loaded)
bool NotInProfile(const char* k) { return !strcmp(k, "tab") || !strcmp(k, "cui_subtab") || !strcmp(k, "profile") || !strncmp(k, "bind_", 5) || !strncmp(k, "pvp_best", 8); }

std::string ProfilesDir() { return g_baseDir + "configs\\"; }
std::string SafeName(std::string n) {
    std::string o;
    for (char c : n) if (!strchr("\\/:*?\"<>|", c) && (unsigned char)c >= 0x20) o += c;
    while (!o.empty() && (o.back() == ' ' || o.back() == '.')) o.pop_back();
    while (!o.empty() && o.front() == ' ') o.erase(o.begin());
    if (o.size() > 60) o.resize(60);
    return o;
}
std::string ProfilePath(const std::string& name) { return ProfilesDir() + name + ".json"; }
}  // namespace
std::wstring WidePath(const std::string& s) { return W(s); }
std::string Utf8Path(const std::wstring& w) { return U8(w); }
namespace {
bool WriteFileU8(const std::string& path, const std::string& data) {
    std::string tmp = path + ".tmp";
    FILE* f = _wfopen(W(tmp).c_str(), L"wb");
    if (!f) return false;
    bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = fclose(f) == 0 && ok;
    if (!ok) { DeleteFileW(W(tmp).c_str()); return false; }
    return MoveFileExW(W(tmp).c_str(), W(path).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}
}  // namespace

bool ReadFileU8(const std::string& path, std::string& out) {
    FILE* f = _wfopen(W(path).c_str(), L"rb");
    if (!f) return false;
    out.clear();
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0 && out.size() < 4 * 1024 * 1024) out.append(buf, n);
    fclose(f);
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB && (unsigned char)out[2] == 0xBF) out.erase(0, 3);
    return true;
}
bool WriteFileUtf8(const std::string& path, const std::string& data) { return WriteFileU8(path, data); }

std::string ConfigToJson(const std::string& name, const std::string& description) {
    std::string o = "{\n  \"zenclient\": 1,\n  \"name\": ";
    JStr(o, name);
    if (!description.empty()) { o += ",\n  \"description\": "; JStr(o, description); }
    o += ",\n  \"settings\": {";
    bool first = true;
    char num[64];
    for (auto& e : g_entries) {
        if (NotInProfile(e.key)) continue;
        o += first ? "\n    " : ",\n    ";
        first = false;
        JStr(o, e.key);
        o += ": ";
        if (e.type == 'b') o += *static_cast<bool*>(e.ptr) ? "true" : "false";
        else if (e.type == 'f') { snprintf(num, sizeof num, "%.4f", *static_cast<float*>(e.ptr)); o += num; }
        else if (e.type == 's') JStr(o, *static_cast<std::string*>(e.ptr));
        else { snprintf(num, sizeof num, "%d", *static_cast<int*>(e.ptr)); o += num; }
    }
    o += "\n  },\n  \"ui_rules\": {";
    first = true;
    for (auto& [k, r] : g_cuiRules) {
        o += first ? "\n    " : ",\n    ";
        first = false;
        JStr(o, k);
        snprintf(num, sizeof num, ": {\"place\": %d, \"order\": %d, ", r.place, r.order);
        o += num;
        o += std::string("\"accent\": ") + (r.accent ? "true" : "false") + ", \"wide\": " + (r.wide ? "true" : "false") + ", \"orig\": ";
        JStr(o, r.orig);
        o += ", \"label\": ";
        JStr(o, r.label);
        if (r.native) o += ", \"native\": true";
        if (std::string lk = LookText(r.look); !lk.empty()) { o += ", \"look\": "; JStr(o, lk); }
        o += "}";
    }
    o += first ? "}" : "\n  }";
    o += ",\n  \"ui_buttons\": [";
    first = true;
    for (auto& b : g_cuiButtons) {
        o += first ? "\n    " : ",\n    ";
        first = false;
        snprintf(num, sizeof num, "{\"id\": %d, \"where\": %d, ", b.id, b.where); o += num;
        snprintf(num, sizeof num, "\"action\": %d, \"number\": %d, \"label\": ", b.act, b.arg); o += num;
        JStr(o, b.label); o += ", \"text\": "; JStr(o, b.text); o += "}";
    }
    o += first ? "]" : "\n  ]";
    o += ",\n  \"ui_screens\": {";
    first = true;
    for (auto& [k, r] : g_cuiPages) {
        o += first ? "\n    " : ",\n    ";
        first = false;
        JStr(o, k);
        snprintf(num, sizeof num, ": {\"mode\": %d, \"title\": ", r.mode);
        o += num;
        JStr(o, r.title);
        o += "}";
    }
    o += first ? "}" : "\n  }";
    o += "\n}\n";
    return o;
}

static int JInt(const JVal* v, int def, int lo, int hi) {
    return v && v->t == JVal::Num && v->n == v->n ? (int)std::lround(std::clamp(v->n, (double)lo, (double)hi)) : def;
}

// Reads the settings listed in the file; everything else keeps the value already in cfg.
static int ReadSettings(const JVal& st, Config& cfg, bool (*skip)(const char*)) {
    int n = 0;
    for (auto& e : g_entries) {
        if (skip(e.key)) continue;
        const JVal* v = st.Get(e.key);
        if (!v) continue;
        void* p = In(cfg, e);
        switch (e.type) {
        case 'b': if (v->t == JVal::Bool) *static_cast<bool*>(p) = v->b; else if (v->t == JVal::Num) *static_cast<bool*>(p) = v->n != 0; else continue; break;
        case 'f': if (v->t != JVal::Num) continue; *static_cast<float*>(p) = (float)std::clamp(v->n, -1e6, 1e6); break;
        case 'i': if (v->t != JVal::Num) continue; *static_cast<int*>(p) = JInt(v, 0, INT_MIN, INT_MAX); break;
        case 's': if (v->t != JVal::Str) continue; *static_cast<std::string*>(p) = v->s.substr(0, 1000); break;
        }
        ++n;
    }
    return n;
}

static bool ParseRoot(const std::string& text, JVal& root, std::string* err) {
    JParser ps{text.data(), text.data() + text.size(), {}};
    if (!ps.Value(root)) { if (err) *err = "Ошибка JSON: " + ps.err; return false; }
    return true;
}

// Parses without touching the current settings. Settings missing in the file are at their defaults, so a
// config always looks the same.
bool ConfigParse(const std::string& text, ConfigData& out, std::string* err) {
    JVal root;
    if (!ParseRoot(text, root, err)) return false;
    const JVal* st = root.t == JVal::Obj ? root.Get("settings") : nullptr;
    if (!st || st->t != JVal::Obj) { if (err) *err = "Это не конфиг ZenClient (нет раздела settings)"; return false; }
    if (root.Get("zenclient_theme")) { if (err) *err = "Это тема, а не конфиг: импортируйте её во вкладке «Тема»"; return false; }
    out = ConfigData{};
    ReadSettings(*st, out.cfg, NotInProfile);
    auto str = [](const JVal& o, const char* k) { const JVal* x = o.Get(k); return x && x->t == JVal::Str ? x->s : std::string(); };
    auto flag = [](const JVal& o, const char* k) { const JVal* x = o.Get(k); return x && x->t == JVal::Bool && x->b; };
    if (const JVal* rr = root.Get("ui_rules"); rr && rr->t == JVal::Obj) {
        for (auto& [k, v] : rr->o) {
            if (v.t != JVal::Obj) continue;
            CuiElemRule r;
            r.place = JInt(v.Get("place"), 0, 0, (int)CP_Hidden);
            r.order = JInt(v.Get("order"), 0, -1000, 1000);
            r.accent = flag(v, "accent"); r.wide = flag(v, "wide");
            r.orig = str(v, "orig"); r.label = str(v, "label");
            r.native = flag(v, "native"); r.look = LookParse(str(v, "look"));
            out.rules[k] = r;
        }
    }
    if (const JVal* rb = root.Get("ui_buttons"); rb && rb->t == JVal::Arr)
        for (auto& v : rb->a)
            if (v.t == JVal::Obj) AddButton(out.buttons, {JInt(v.Get("id"), 0, 0, 10000), JInt(v.Get("where"), 0, 0, 2), JInt(v.Get("action"), 0, 0, CA_Count - 1), JInt(v.Get("number"), 0, 0, 999), str(v, "label"), str(v, "text")});
    if (const JVal* rp = root.Get("ui_screens"); rp && rp->t == JVal::Obj) {
        for (auto& [k, v] : rp->o) {
            if (v.t != JVal::Obj) continue;
            CuiPageRule r;
            r.mode = JInt(v.Get("mode"), -1, -1, 3);
            r.title = str(v, "title");
            out.pages[k] = r;
        }
    }
    ConfigSanitize(out.cfg);
    out.name = str(root, "name");
    out.description = str(root, "description").substr(0, 400);
    return true;
}

static void ApplyConfig(const ConfigData& d) {
    for (auto& e : g_entries) if (!NotInProfile(e.key)) CopyEntry(g_cfg, d.cfg, e);
    g_cuiRules = d.rules;
    g_cuiPages = d.pages;
    g_cuiButtons = d.buttons;
    ConfigMarkDirty();
}

bool ConfigFromJson(const std::string& text, std::string* name, std::string* err) {
    ConfigData d;
    if (!ConfigParse(text, d, err)) return false;
    if (ThemePreviewActive()) ThemePreviewEnd(false);
    ApplyConfig(d);
    if (name) *name = d.name;
    LOG("config json applied: %zu rules, %zu screens", d.rules.size(), d.pages.size());
    return true;
}

void ConfigCurrent(ConfigData& out) {
    out = ConfigData{};
    out.cfg = g_cfg;
    out.rules = g_cuiRules;
    out.pages = g_cuiPages;
    out.buttons = g_cuiButtons;
}

// ---------------- comparison
static std::string EntryText(const Config& c, const Entry& e) {
    char b[40];
    if (e.type == 'b') return *static_cast<const bool*>(In(c, e)) ? "вкл" : "выкл";
    if (e.type == 's') return *static_cast<const std::string*>(In(c, e));
    if (e.type == 'i') { snprintf(b, sizeof b, "%d", *static_cast<const int*>(In(c, e))); return b; }
    snprintf(b, sizeof b, "%.2f", *static_cast<const float*>(In(c, e)));
    return b;
}
static bool EntryEqual(const Config& a, const Config& b, const Entry& e) {
    if (e.type == 'f') return std::fabs(*static_cast<const float*>(In(a, e)) - *static_cast<const float*>(In(b, e))) < 0.0006f;
    return EntryText(a, e) == EntryText(b, e);
}
static std::string SettingLabel(const std::string& key) {
    static const std::map<std::string, const char*> exact = {
        {"watermark", "Водяной знак"}, {"hitboxes", "Хитбоксы"}, {"hitboxes_npc", "Хитбоксы: NPC"}, {"hitboxes_items", "Хитбоксы: предметы"},
        {"hitboxes_labels", "Хитбоксы: подписи"}, {"full_bright", "Full Bright"}, {"fb_no_fog", "Full Bright: без тумана"},
        {"fb_strength", "Full Bright: яркость"}, {"god", "God Mode"}, {"invisible", "Невидимость"}, {"freeze_enemies", "Заморозка врагов"},
        {"fly", "Полёт"}, {"noclip", "Noclip"}, {"speed", "Ускорение"}, {"speed_mul", "Множитель скорости"}, {"fly_speed", "Скорость полёта"},
        {"unlock_all", "Открыть все предметы"}, {"custom_ui", "Кастомный интерфейс"}, {"opacity", "Непрозрачность меню"},
        {"animations", "Анимации"}, {"anim_speed", "Скорость анимаций"}, {"fov_on", "Свой угол обзора"}, {"fov", "Угол обзора"},
        {"time_on", "Скорость времени"}, {"time_scale", "Множитель времени"}, {"skip_intro", "Быстрый старт"},
        {"skip_intro_new_day", "Быстрый старт: новый день"}, {"skip_loading", "Без экрана загрузки"}, {"theme", "Тема"},
        {"menu_key", "Клавиша меню"}, {"menu_scale", "Масштаб меню"}, {"clean_screen", "Чистый экран"}, {"toast_on", "Уведомления"},
        {"hud_on", "Информационная панель"}, {"radar_on", "Радар"}, {"accent", "Акцентный цвет"}};
    if (auto it = exact.find(key); it != exact.end()) return it->second;
    static const std::pair<const char*, const char*> prefix[] = {{"cui_", "Интерфейс"}, {"accent_", "Акцент"}, {"menu_", "Меню"}, {"wm_", "Водяной знак"},
        {"esp_", "Хитбоксы"}, {"toast_", "Уведомления"}, {"hud_", "Инфопанель"}, {"radar_", "Радар"}, {"pvp_", "Режимы"}, {"home_", "Главная"}, {"net_", "Друзья"}, {"party_", "Окно пати"}, {"rewind_", "Перемотка"}, {"auto_", "Автоматика"}, {"sense_", "Чутьё"}, {"world_", "Карта"}, {"blur_", "Блюр"}, {"guide_", "Проводник"}, {"route_", "Маршрут"},
        {"moment_", "Моменты"}, {"caught_", "Тренировка"}, {"kit_", "Старт забега"}, {"slot", "Быстрые предметы"}, {"cross_", "Прицел"}, {"keys_", "Клавиши на экране"}, {"speed_", "Скорость на экране"},
        {"nav_", "Навигатор"}, {"foe_", "Планы врагов"}, {"foes_", "Карточки врагов"}, {"hide_", "Укрытия"}, {"esc_", "Побег"}, {"ghost_", "Призрак"}, {"dang_", "Тревога по краям"}, {"cmp_", "Компас"}, {"map_", "Мини-карта"}, {"wd_", "Виджеты"}, {"tm_", "Таймер забега"}};
    // widgets: "w_<which>_<what>", places of the older blocks: "pl_<which>_x"
    static const std::pair<const char*, const char*> blocks[] = {{"w_compass_", "Компас"}, {"w_map_", "Мини-карта"}, {"w_foes_", "Карточки врагов"}, {"w_escape_", "Панель побега"}, {"w_turn_", "Подсказка пути"}, {"w_use_", "Предмет в руках"},
        {"w_ghost_", "Отрыв от призрака"}, {"w_timer_", "Таймер забега"}, {"pl_hud_", "Инфопанель"}, {"pl_radar_", "Радар"}, {"pl_route_", "Маршрут"}, {"pl_keys_", "Клавиши на экране"}, {"pl_speed_", "Скорость на экране"}};
    static const std::map<std::string, const char*> parts = {{"on", "включено"}, {"accent", "цветом акцента"}, {"back", "подложка"}, {"look", "вид"}, {"x", "место по горизонтали"}, {"y", "место по вертикали"}, {"scale", "размер"}, {"alpha", "непрозрачность"}, {"col", "цвет"}};
    for (auto& b : blocks) if (key.rfind(b.first, 0) == 0) if (auto it = parts.find(key.substr(strlen(b.first))); it != parts.end()) return std::string(b.second) + ": " + it->second;
    static const std::map<std::string, const char*> names = {
        {"wd_theme", "в цвет темы"}, {"wd_alarm", "погоня красным"}, {"wd_tint", "оттенок подложки"}, {"wd_edge", "рамка"}, {"wd_round", "скругление"},
        {"tm_digits", "знаков после секунд"}, {"tm_splits", "последние дела"}, {"tm_label", "подпись"}, {"tm_best", "рекорд"}, {"tm_bar", "полоса до рекорда"}, {"tm_grad", "перелив цифр"}, {"tm_hide_game", "прятать таймер игры"}, {"tm_glow", "свечение цифр"},
        {"menu_w", "ширина"}, {"menu_h", "высота"}, {"menu_side", "ширина боковой панели"}, {"menu_radius", "скругление"}, {"menu_dim", "затемнение игры"},
        {"menu_bg", "цвет фона"}, {"menu_anim", "анимация открытия"}, {"menu_status", "статус игры"}, {"menu_desc", "описания"}, {"menu_icons", "значки вкладок"},
        {"menu_glow", "линия сверху"}, {"menu_style", "вид"}, {"menu_rows", "ряды вкладок"}, {"menu_tab_h", "высота вкладок"}, {"menu_tab_look", "вид вкладок"}, {"menu_group_caps", "названия групп"},
        {"menu_groups", "вкладки по группам"}, {"menu_group0", "название группы 1"}, {"menu_group1", "название группы 2"}, {"menu_group2", "название группы 3"}, {"menu_group3", "название группы 4"}, {"menu_group4", "название группы 5"},
        {"guide_on", "включён"}, {"guide_style", "вид"}, {"guide_accent", "цветом акцента"}, {"guide_name", "название цели"}, {"guide_dist", "расстояние"}, {"guide_line", "линия"}, {"guide_col", "цвет"}, {"guide_size", "размер"}, {"guide_alpha", "непрозрачность"}, {"guide_ring", "стрелка от центра"},
        {"route_on", "вести"}, {"route_auto", "переходить самому"}, {"route_early", "засчитывать взятое заранее"}, {"route_tell", "сообщать о шагах"}, {"route_name", "выбран"}, {"route_reach", "место достигнуто за"}, {"route_panel", "панель"}, {"route_texts", "пояснения"}, {"route_count", "счётчик"}, {"route_pos", "угол"}, {"route_next", "сколько шагов дальше"}, {"route_scale", "размер"}, {"route_alpha", "плотность фона"}, {"route_off_y", "отступ"},
        {"moment_slot", "выбранный"}, {"moment_foes", "возвращать врагов"}, {"moment_item", "возвращать предмет"}, {"caught_act", "когда поймали"}, {"kit_on", "включён"}, {"kit_day", "каждый день"}, {"kit_item", "предмет"}, {"kit_mark", "метка"},
        {"slot1", "предмет 1"}, {"slot2", "предмет 2"}, {"slot3", "предмет 3"}, {"slot4", "предмет 4"}, {"slot5", "предмет 5"}, {"slot6", "предмет 6"},
        {"cross_on", "включён"}, {"cross_style", "форма"}, {"cross_outline", "обводка"}, {"cross_dot", "точка в центре"}, {"cross_accent", "цветом акцента"}, {"cross_size", "размер"}, {"cross_thick", "толщина"}, {"cross_gap", "просвет"}, {"cross_alpha", "непрозрачность"}, {"cross_col", "цвет"},
        {"keys_on", "включены"}, {"keys_move", "движение"}, {"keys_extra", "Space, Shift и Ctrl"}, {"keys_mouse", "кнопки мыши"}, {"keys_accent", "цветом акцента"}, {"keys_pos", "угол"}, {"keys_look", "вид"}, {"keys_scale", "размер"}, {"keys_alpha", "непрозрачность"}, {"keys_rad", "скругление"}, {"keys_off_x", "отступ сбоку"}, {"keys_off_y", "отступ сверху или снизу"}, {"keys_col", "цвет нажатых"}, {"keys_own", "ещё клавиши"},
        {"speed_on", "включена"}, {"speed_top", "наибольшая"}, {"speed_bar", "полоска"}, {"speed_accent", "цветом акцента"}, {"speed_pos", "место"}, {"speed_scale", "размер"}, {"speed_off", "отступ"}, {"speed_col", "цвет"},
        {"menu_side_right", "вкладки справа"}, {"menu_hide", "скрытые вкладки"}, {"menu_order", "порядок вкладок"}, {"menu_font", "шрифт"}, {"menu_row", "высота строк"},
        {"menu_gap", "отступ между строками"}, {"menu_fill", "заливка фона"}, {"menu_bg2", "второй цвет фона"}, {"menu_fill_angle", "угол градиента"}, {"menu_pattern", "узор"},
        {"menu_pattern_a", "заметность узора"}, {"menu_outline", "контур окна"}, {"menu_shadow", "тень окна"}, {"menu_text", "цвет текста"}, {"menu_text2", "цвет пояснений"},
        {"menu_card", "цвет карточек"}, {"menu_card_a", "непрозрачность карточек"}, {"menu_card_radius", "скругление карточек"}, {"menu_card_border", "рамка карточек"},
        {"menu_switch", "вид переключателей"}, {"menu_slider", "вид ползунков"}, {"accent_rainbow", "радуга"}, {"accent_rainbow_speed", "скорость радуги"},
        {"blur_on", "включён"}, {"blur_power", "сила"}, {"blur_tint", "плотность стекла"}, {"blur_sat", "насыщенность"}, {"blur_menu", "окно ZenClient"}, {"blur_cui", "меню игры"},
        {"blur_toast", "уведомления"}, {"blur_hud", "водяной знак, панель и радар"}, {"blur_back", "игра за меню"},
        {"menu_decor", "украшение"}, {"menu_decor_k", "сколько украшений"}, {"world_log", "вести карту и журнал"}, {"rewind_speed", "скорость"}, {"rewind_foes", "вместе с врагами"}, {"auto_on", "включена"}, {"auto_rules", "правила"}, {"auto_slow", "замедление"}, {"sense_on", "включено"}, {"sense_dist", "дальность"}, {"pvp_mode", "выбранный режим"}, {"home_quick", "быстрые функции"}, {"home_tabs", "разделы"}, {"home_info", "что сейчас выбрано"}, {"home_first", "что выше"}, {"home_hide", "скрытые функции"}, 
        {"pvp_best_wave", "рекорд волн"}, {"pvp_best_kills", "рекорд на время"}, {"pvp_best_time", "рекорд выживания"}, {"pvp_level", "уровень врагов"}, {"pvp_rounds", "побед до конца"}, {"pvp_hp_mine", "ваше здоровье"},
        {"pvp_hp_his", "здоровье врагов"}, {"pvp_dmg_mine", "ваш урон"}, {"pvp_dmg_his", "урон деда"}, {"pvp_respawn", "возвращение врагов"}, {"pvp_hunt", "враги ищут вас"},
        {"pvp_grab", "захват вблизи"}, {"pvp_heal", "лечение за убийство"}, {"pvp_fx", "эффекты попаданий"}, {"wm_pos", "место"}, {"wm_style", "стиль"}, {"wm_name", "название"}, {"wm_fps", "FPS"}, {"wm_time", "время"}, {"wm_coins", "монеты"},
        {"wm_status", "статус"}, {"wm_dot", "индикатор"}, {"wm_day", "день"}, {"wm_text", "текст"}, {"wm_scale", "размер"}, {"wm_alpha", "непрозрачность"},
        {"wm_frame", "время кадра"}, {"wm_graph", "график"}, {"wm_border", "рамка"}, {"wm_text_accent", "название акцентом"}, {"wm_bg", "цвет фона"},
        {"wm_note", "свой текст"}, {"wm_order", "порядок строк"}, {"wm_note_on", "показывать свой текст"}, {"wm_date", "дата"}, {"wm_run", "время забега"}, {"wm_enemy", "ближайший враг"}, {"wm_mods", "число функций"}, {"wm_version", "версия"}, {"wm_time_fmt", "вид времени"}, {"wm_graph_kind", "вид графика"}, {"wm_graph_w", "ширина графика"}, {"wm_column", "столбиком"}, {"wm_rad_on", "своё скругление"}, {"wm_rad", "скругление"}, {"wm_upper", "заглавные буквы"}, {"wm_outline", "обводка текста"}, {"wm_pulse", "пульсация значка"}, {"wm_height", "высота"}, {"wm_pad", "поля"}, {"wm_gap", "расстояние между строками"}, {"wm_text_k", "размер текста"}, {"wm_space", "расстояние между буквами"}, {"wm_font", "начертание"}, {"wm_sep", "разделитель"}, {"wm_line", "полоска"}, {"wm_icon", "значок"}, {"wm_fill", "заливка"}, {"wm_fill_col", "второй цвет фона"}, {"wm_opacity", "непрозрачность знака"}, {"wm_col_on", "свои цвета"}, {"wm_col_name", "цвет названия"}, {"wm_col_text", "цвет текста"}, {"wm_col_sep", "цвет разделителей"}, {"wm_col_dot", "цвет значка"}, {"wm_col_edge", "цвет рамки"}, {"wm_col_glow", "цвет свечения"}, {"wm_fx", "анимация текста"}, {"wm_fx_all", "анимация на всех строках"}, {"wm_fx_speed", "скорость анимаций"}, {"wm_edge", "вид рамки"}, {"wm_edge_w", "толщина рамки"}, {"wm_edge_a", "заметность рамки"}, {"wm_glow", "свечение"}, {"wm_shadow", "тень"}, {"wm_show", "когда показывать"}, {"wm_enter", "появление"}, {"wm_off_x", "сдвиг по горизонтали"}, {"wm_off_y", "сдвиг по вертикали"}, {"esp_box", "тип рамки"}, {"esp_npc", "цвет NPC"},
        {"esp_item_accent", "предметы акцентом"}, {"esp_item", "цвет предметов"}, {"esp_thick", "толщина линий"}, {"esp_fill", "заливка"},
        {"esp_label_scale", "размер подписей"}, {"esp_max_dist", "дальность для предметов"}, {"esp_dist", "расстояние в подписи"}, {"esp_tracers", "линии к объектам"},
        {"esp_npc_mask", "какие NPC видны"}, {"esp_npc_dist", "дальность для NPC"}, {"esp_near", "краснеют вблизи"}, {"esp_label_style", "стиль подписей"},
        {"esp_cat_on", "цвета по категориям"}, {"esp_cat_mask", "какие предметы видны"}, {"esp_cat_key", "цвет ключей"}, {"esp_cat_tool", "цвет инструментов"},
        {"esp_cat_weapon", "цвет оружия"}, {"esp_cat_part", "цвет деталей"}, {"esp_cat_other", "цвет остального"}, {"toast_pos", "место"}, {"toast_time", "длительность"},
        {"toast_anim", "анимация"}, {"toast_style", "стиль"}, {"toast_mute", "отключённые категории"}, {"toast_max", "сколько сразу"}, {"toast_speed", "скорость"},
        {"toast_alpha", "непрозрачность"}, {"toast_icon", "значок"}, {"toast_bar", "полоска времени"}, {"toast_col_on", "свои цвета"}, {"toast_info", "цвет информации"},
        {"toast_ok", "цвет успеха"}, {"toast_warn", "цвет предупреждения"}, {"toast_err", "цвет ошибки"}, {"hud_pos", "угол"}, {"hud_scale", "размер"},
        {"hud_alpha", "непрозрачность фона"}, {"hud_off_y", "отступ"}, {"hud_day", "день"}, {"hud_enemy", "ближайший враг"}, {"hud_items", "предметы рядом"},
        {"hud_coins", "монеты"}, {"hud_coords", "координаты"}, {"hud_mods", "включённые функции"}, {"radar_items", "предметы"}, {"radar_pos", "угол"},
        {"radar_size", "размер"}, {"radar_range", "радиус обзора"}, {"cui_pause", "ESC-меню"}, {"cui_pause_title", "заголовок ESC-меню"}, {"cui_layout", "расположение"}, {"cui_panel_w", "ширина панели"}, {"cui_off_x", "сдвиг по горизонтали"},
        {"cui_off_y", "сдвиг по вертикали"}, {"cui_scale", "размер"}, {"cui_columns", "колонки"}, {"cui_bg", "фон"}, {"cui_dim", "затемнение сцены"},
        {"cui_panel_alpha", "непрозрачность панели"}, {"cui_panel", "цвет панели"}, {"cui_panel2", "второй цвет панели"}, {"cui_glow", "свечение внизу"},
        {"cui_own_accent", "свой акцент"}, {"cui_accent", "цвет акцента"}, {"cui_header", "шапка"}, {"cui_tag", "строка над заголовком"}, {"cui_coins", "баланс монет"},
        {"cui_hint", "подсказка"}, {"cui_back_btn", "кнопка «Назад»"}, {"cui_header_align", "выравнивание шапки"}, {"cui_title_scale", "размер заголовка"},
        {"cui_title1", "заголовок"}, {"cui_title2", "вторая часть заголовка"}, {"cui_tag_text", "текст строки над заголовком"}, {"cui_btn_style", "стиль кнопок"},
        {"cui_item_h", "высота кнопок"}, {"cui_gap", "отступ между кнопками"}, {"cui_radius", "скругление"}, {"cui_item_alpha", "непрозрачность кнопок"},
        {"cui_align", "выравнивание текста"}, {"cui_arrows", "стрелки"}, {"cui_bar", "полоска слева"}, {"cui_hover_shift", "сдвиг текста"},
        {"cui_groups", "заголовки групп"}, {"cui_primary_place", "место главной кнопки"}, {"cui_primary_style", "стиль главной кнопки"},
        {"cui_primary_h", "высота главной кнопки"}, {"cui_pulse", "пульсация"}, {"cui_primary_edge", "контур главной кнопки"}, {"cui_primary_edge_w", "толщина контура главной кнопки"}, {"cui_primary_line", "цвет контура главной кнопки"},
        {"cui_primary_glow", "свечение главной кнопки"}, {"cui_primary_align", "текст главной кнопки"}, {"cui_primary_scale", "размер текста главной кнопки"}, {"cui_primary_w", "ширина главной кнопки"}, {"cui_primary_side", "сторона главной кнопки"},
        {"cui_primary_own_r", "своё скругление главной кнопки"}, {"cui_primary_radius", "скругление главной кнопки"}, {"cui_item_edge", "контур кнопок"}, {"cui_panel_edge", "рамка панели"}, {"cui_top_line", "цветная полоска сверху"},
        {"cui_line", "линия над закреплёнными кнопками"}, {"cui_native_hint", "сообщать об интерфейсе игры"}, {"cui_sub_mode", "вложенные экраны"}, {"cui_popup_anim", "анимация всплывашки"},
        {"cui_popup_w", "ширина всплывашки"}, {"cui_popup_r", "скругление всплывашки"}, {"cui_popup_dim", "затемнение под всплывашкой"},
        {"cui_popup_outside", "клик мимо закрывает"}, {"cui_popup_primary_in", "главная кнопка во всплывашке"}, {"cui_auto_more", "настройки во всплывашке"},
        {"cui_more_label", "название всплывашки"}, {"cui_page_anim", "переход экранов"}, {"cui_page_speed", "скорость переходов"}, {"cui_stagger", "каскад"},
        {"cui_stagger_delay", "задержка каскада"}, {"cui_grad_angle", "угол градиента"}, {"cui_grad_mid", "середина градиента"}, {"cui_pattern", "узор"},
        {"cui_pattern_a", "заметность узора"}, {"cui_vignette", "виньетка"}, {"cui_tag_scale", "размер строки над заголовком"},
        {"cui_group_scale", "размер заголовков групп"}, {"cui_hint_scale", "размер подсказки"}, {"cui_text_scale", "размер текста"},
        {"cui_header_a", "непрозрачность шапки"}, {"cui_text_a", "непрозрачность текста"}, {"cui_toggle_a", "непрозрачность переключателей"},
        {"cui_slider_a", "непрозрачность ползунков"}, {"cui_primary_a", "непрозрачность главной кнопки"}, {"cui_hint_a", "непрозрачность подсказки"},
        {"cui_glow_k", "сила свечения"}, {"cui_header_speed", "скорость шапки"}, {"cui_panel_speed", "скорость панели"}, {"cui_item_speed", "скорость кнопок"},
        {"cui_popup_speed", "скорость всплывашек"}, {"cui_hover_anim", "кнопка под курсором"}, {"cui_shadow_a", "сила теней"}, {"cui_shadow_size", "размер теней"},
        {"cui_item_shadow", "тень под кнопками"}, {"cui_border_w", "толщина рамок"}, {"cui_border_a", "заметность рамок"}, {"cui_pad_x", "боковые поля"},
        {"nav_on", "путь на полу"}, {"nav_style", "вид пути"}, {"nav_accent", "цветом акцента"}, {"nav_col", "цвет пути"}, {"nav_width", "ширина пути"}, {"nav_alpha", "непрозрачность"}, {"nav_speed", "скорость движения"}, {"nav_far", "сколько пути видно"}, {"nav_end", "столб у цели"},
        {"nav_avoid", "обходить врагов"}, {"nav_avoid_dist", "обходить за"}, {"foe_way", "куда идут"}, {"foe_dest", "флажок в конце пути"}, {"foe_look", "куда смотрят"}, {"foe_state", "что делают"}, {"foe_main", "только главные враги"}, {"foe_state_col", "цвет по состоянию"},
        {"foe_alpha", "непрозрачность"}, {"foe_far", "дальность"}, {"foes_most", "сколько карточек"}, {"hide_show", "показывать"}, {"hide_far", "дальность"}, {"hide_col", "цвет"}, {"esc_exit", "какой выход"}, {"esc_help", "помощник"}, {"esc_tell", "сообщать о сделанном"}, {"esc_rows", "сколько дел в панели"},
        {"ghost_rec", "записывать забеги"}, {"ghost_on", "показывать"}, {"ghost_loop", "по кругу"}, {"ghost_file", "выбранная запись"}, {"ghost_look", "вид"}, {"ghost_trail", "след"}, {"ghost_sec", "длина следа"}, {"ghost_label", "подпись"}, {"ghost_accent", "цветом акцента"}, {"ghost_col", "цвет"}, {"ghost_alpha", "непрозрачность"},
        {"dang_on", "включена"}, {"dang_style", "вид"}, {"dang_dist", "с какого расстояния"}, {"dang_power", "сила"}, {"dang_pulse", "пульс"}, {"dang_state", "цвет по поведению врага"}, {"dang_col", "цвет"},
        {"cmp_w", "ширина"}, {"cmp_view", "угол обзора"}, {"cmp_foes", "враги"}, {"cmp_items", "предметы"}, {"cmp_marks", "метки"}, {"cmp_hide", "укрытия"}, {"cmp_goal", "цель"}, {"map_size", "размер"}, {"map_range", "радиус обзора"}, {"map_turn", "поворачивать за взглядом"}, {"map_items", "предметы"}, {"map_foes", "враги"},
        {"hud_snap", "прилипание при расстановке"},
        {"party_on", "показывать"}, {"party_pause", "в меню паузы"}, {"party_open", "развёрнуто"}, {"party_pics", "аватарки"}, {"party_round", "круглые аватарки"}, {"party_edge", "контур"}, {"party_ping", "задержка связи"}, {"party_friends", "друзья в сети"}, {"party_chat", "чат"}, {"party_style", "стиль"}, {"party_strip_width", "ширина полосы"}, {"party_strip_speed", "скорость раскрытия"}, {"party_strip_stay", "закрывать через"}, {"party_strip_pin", "всегда раскрыта"}, {"party_strip_friends", "друзья в полосе"}, {"party_side", "сторона"}, {"party_align", "по высоте"}, {"party_rows", "друзей сразу"}, {"party_scale", "размер"}, {"party_width", "ширина"}, {"party_alpha", "плотность фона"}, {"party_radius", "скругление"}, {"net_access", "кто может войти"}, {"net_days", "бесконечные дни"}, {"net_size", "сколько игроков"}, {"net_auto", "сразу входить в забег"}, {"net_invites", "сообщать о приглашениях"}, {"net_toasts", "сообщать о событиях"}, {"net_doors", "общие двери"}, {"net_items", "общие предметы"}, {"net_puzzles", "общие замки"}, {"net_foes", "общие враги"}, {"net_escape", "побег на всех"},
        {"net_hat", "головной убор"}, {"net_accent", "цветом акцента"}, {"net_col", "ваш цвет"}, {"net_figure", "вид фигуры"}, {"net_glow", "свечение фигуры"}, {"net_tall", "рост фигуры"}, {"net_wide", "ширина фигуры"}, {"net_tag", "имя над головой"}, {"net_tag_own", "имя цветом игрока"}, {"net_tag_dist", "расстояние"}, {"net_tag_item", "предмет в руках"}, {"net_tag_state", "состояние"}, {"net_tag_scale", "размер имени"}, {"net_tag_far", "имя видно с"},
        {"net_arrow", "стрелки у края"}, {"net_ping_time", "время метки"}, {"net_ping_beam", "столб метки"}, {"net_chat_on", "чат поверх игры"}, {"net_chat_back", "подложка чата"}, {"net_chat_pos", "место чата"}, {"net_chat_rows", "строк чата"}, {"net_chat_time", "время сообщений"}, {"net_chat_scale", "размер чата"}, {"net_chat_alpha", "плотность чата"},
        {"cui_top_pad", "отступ сверху"}, {"cui_header_gap", "отступ под шапкой"}, {"cui_text_pad", "отступ текста"},
    };
    static const std::map<std::string, const char*> colours = {   // own colours of the custom menu
        {"button", "кнопок"}, {"button2", "второго края кнопок"}, {"text", "текста"}, {"border", "рамок"}, {"title", "заголовка"}, {"title2", "второй части заголовка"}, {"tag", "строки над заголовком"}, {"group", "заголовков групп"}, {"toggle", "переключателей"}, {"slider", "ползунков"}, {"primary", "главной кнопки"}, {"primary_text", "текста главной кнопки"}, {"hint", "подсказки"}, {"shadow", "теней"}};
    for (auto& p : prefix) {
        if (key.rfind(p.first, 0) != 0) continue;
        std::string rest = key.substr(strlen(p.first)), head = std::string(p.second) + ": ";
        if (auto it = names.find(key); it != names.end()) return head + it->second;
        if (rest.rfind("c_", 0) == 0) {
            bool on = rest.size() > 3 && rest.compare(rest.size() - 3, 3, "_on") == 0;
            if (auto it = colours.find(rest.substr(2, rest.size() - (on ? 5 : 2))); it != colours.end()) return head + (on ? "свой цвет " : "цвет ") + it->second;
        }
        return head + rest;
    }
    return key;
}

std::vector<SettingDiff> ConfigCompare(const ConfigData& a, const ConfigData& b) {
    std::vector<SettingDiff> out;
    for (size_t i = 0; i < std::size(g_entries); ++i) {
        const Entry& e = g_entries[i];
        if (NotInProfile(e.key)) continue;
        std::string k = e.key;
        // the three channels of a colour are one line
        if (k.size() > 2 && k.compare(k.size() - 2, 2, "_r") == 0 && i + 2 < std::size(g_entries)) {
            const Entry *g = &g_entries[i + 1], *bl = &g_entries[i + 2];
            std::string base = k.substr(0, k.size() - 2);
            if (base + "_g" == g->key && base + "_b" == bl->key) {
                if (!EntryEqual(a.cfg, b.cfg, e) || !EntryEqual(a.cfg, b.cfg, *g) || !EntryEqual(a.cfg, b.cfg, *bl)) {
                    auto hex = [&](const Config& c) {
                        char h[12];
                        auto ch = [&](const Entry& x) { return (int)std::lround(std::clamp(*static_cast<const float*>(In(c, x)), 0.f, 1.f) * 255.f); };
                        snprintf(h, sizeof h, "#%02X%02X%02X", ch(e), ch(*g), ch(*bl));
                        return std::string(h);
                    };
                    out.push_back({base, base == "accent" ? "Акцентный цвет" : SettingLabel(base), hex(a.cfg), hex(b.cfg)});
                }
                i += 2;
                continue;
            }
        }
        if (!EntryEqual(a.cfg, b.cfg, e)) out.push_back({k, SettingLabel(k), EntryText(a.cfg, e), EntryText(b.cfg, e)});
    }
    auto sameRules = [&] {
        if (a.rules.size() != b.rules.size()) return false;
        for (auto& [k, r] : a.rules) {
            auto it = b.rules.find(k);
            if (it == b.rules.end() || it->second.place != r.place || it->second.order != r.order || it->second.accent != r.accent ||
                it->second.wide != r.wide || it->second.label != r.label || it->second.native != r.native || LookText(it->second.look) != LookText(r.look)) return false;
        }
        return true;
    };
    auto samePages = [&] {
        if (a.pages.size() != b.pages.size()) return false;
        for (auto& [k, r] : a.pages) {
            auto it = b.pages.find(k);
            if (it == b.pages.end() || it->second.mode != r.mode || it->second.title != r.title) return false;
        }
        return true;
    };
    if (!sameRules()) out.push_back({"ui_rules", "Правила редактора: элементы", std::to_string(a.rules.size()), std::to_string(b.rules.size())});
    if (a.buttons != b.buttons) out.push_back({"ui_buttons", "Свои кнопки", std::to_string(a.buttons.size()), std::to_string(b.buttons.size())});
    if (!samePages()) out.push_back({"ui_screens", "Правила редактора: экраны", std::to_string(a.pages.size()), std::to_string(b.pages.size())});
    return out;
}

void ConfigResetAll() {
    if (ThemePreviewActive()) ThemePreviewEnd(false);
    Config d;
    for (auto& e : g_entries) {
        if (NotInProfile(e.key)) continue;
        void* src = (char*)&d + ((char*)e.ptr - (char*)&g_cfg);
        if (e.type == 'b') *static_cast<bool*>(e.ptr) = *static_cast<bool*>(src);
        else if (e.type == 'f') *static_cast<float*>(e.ptr) = *static_cast<float*>(src);
        else if (e.type == 's') *static_cast<std::string*>(e.ptr) = *static_cast<std::string*>(src);
        else *static_cast<int*>(e.ptr) = *static_cast<int*>(src);
    }
    g_cfg.cuiEdit = false;
    g_cfg.profile.clear();
    g_cuiRules.clear();
    g_cuiPages.clear();
    g_cuiButtons.clear();
    ConfigMarkDirty();
    LOG("config reset to defaults");
}

std::string ProfilesFolder() { return ProfilesDir(); }
std::string ProfileSafeName(const std::string& n) { return SafeName(n); }

bool ProfileRead(const std::string& name, ConfigData& out, std::string* err) {
    std::string text;
    if (!ReadFileU8(ProfilePath(name), text)) { if (err) *err = "Файл не найден"; return false; }
    return ConfigParse(text, out, err);
}

// The list is polled by the menu, so files are only parsed again when they change on disk.
std::vector<ProfileInfo> ProfileList() {
    struct Cached { FILETIME t; DWORD size; ProfileInfo info; };
    static std::map<std::string, Cached> cache;
    std::map<std::string, Cached> next;
    std::vector<ProfileInfo> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(W(ProfilesDir() + "*.json").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) { cache.clear(); return out; }
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring fn = fd.cFileName;
        if (fn.size() < 6 || _wcsicmp(fn.c_str() + fn.size() - 5, L".json") != 0) continue;
        std::string name = U8(fn.substr(0, fn.size() - 5));
        auto it = cache.find(name);
        if (it != cache.end() && !CompareFileTime(&it->second.t, &fd.ftLastWriteTime) && it->second.size == fd.nFileSizeLow) {
            next[name] = it->second;
            out.push_back(it->second.info);
            continue;
        }
        ProfileInfo pi;
        pi.name = name;
        FILETIME lt; SYSTEMTIME st;
        FileTimeToLocalFileTime(&fd.ftLastWriteTime, &lt);
        FileTimeToSystemTime(&lt, &st);
        char b[48];
        snprintf(b, sizeof b, "%02d.%02d.%02d %02d:%02d", st.wDay, st.wMonth, st.wYear % 100, st.wHour, st.wMinute);
        pi.modified = b;
        ConfigData d;
        if (ProfileRead(name, d, &pi.error)) {
            const Config& c = d.cfg;
            pi.description = d.description;
            memcpy(pi.accent, c.accent, sizeof pi.accent);
            memcpy(pi.bg, c.menuBg, sizeof pi.bg);
            memcpy(pi.panel, c.cuiPanelCol, sizeof pi.panel);
            pi.layout = c.cuiLayout; pi.btnStyle = c.cuiBtnStyle; pi.radius = c.cuiRadius; pi.opacity = c.opacity; pi.customUi = c.customUi;
        }
        next[name] = {fd.ftLastWriteTime, fd.nFileSizeLow, pi};
        out.push_back(pi);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    cache.swap(next);
    std::sort(out.begin(), out.end(), [](const ProfileInfo& a, const ProfileInfo& b) { return a.name < b.name; });
    return out;
}

bool ProfileExists(const std::string& name) {
    return !name.empty() && GetFileAttributesW(W(ProfilePath(name)).c_str()) != INVALID_FILE_ATTRIBUTES;
}

// ---------------- automatic copies of overwritten configs: configs\backups\<name>\<time>.json
static std::string BackupDir(const std::string& name) { return ProfilesDir() + "backups\\" + name + "\\"; }
std::vector<std::string> ProfileBackups(const std::string& name) {
    std::vector<std::string> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(W(BackupDir(name) + "*.json").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) { std::string f = U8(fd.cFileName); out.push_back(f.substr(0, f.size() - 5)); }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.rbegin(), out.rend());
    return out;
}
static bool BackupProfile(const std::string& name) {
    if (!ProfileExists(name)) return true;
    CreateDirectoryW(W(ProfilesDir() + "backups").c_str(), nullptr);
    CreateDirectoryW(W(BackupDir(name)).c_str(), nullptr);
    SYSTEMTIME st;
    GetLocalTime(&st);
    char b[48];
    snprintf(b, sizeof b, "%04d-%02d-%02d %02d-%02d-%02d-%03d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    if (!CopyFileW(W(ProfilePath(name)).c_str(), W(BackupDir(name) + b + ".json").c_str(), FALSE)) return false;
    auto all = ProfileBackups(name);
    for (size_t i = 5; i < all.size(); ++i) DeleteFileW(W(BackupDir(name) + all[i] + ".json").c_str());
    return true;
}
static bool WriteProfile(const std::string& name, const std::string& json, std::string* err) {
    CreateDirectoryW(W(ProfilesDir()).c_str(), nullptr);
    std::string old;
    if (ReadFileU8(ProfilePath(name), old)) {
        if (old == json) return true;
        if (!BackupProfile(name)) { if (err) *err = "Не удалось создать резервную копию, файл не изменён"; return false; }
    }
    if (!WriteFileU8(ProfilePath(name), json)) { if (err) *err = "Не удалось записать файл"; return false; }
    return true;
}

bool ProfileRestore(const std::string& name, const std::string& backup, std::string* err) {
    std::string text;
    ConfigData d;
    if (!ReadFileU8(BackupDir(name) + backup + ".json", text)) { if (err) *err = "Копия не найдена"; return false; }
    if (!ConfigParse(text, d, err)) return false;
    return WriteProfile(name, text, err);
}

bool ProfileSave(const std::string& rawName, std::string* err) {
    std::string name = SafeName(rawName);
    if (name.empty()) { if (err) *err = "Введите название"; return false; }
    ConfigData old;
    std::string desc = ProfileRead(name, old, nullptr) ? old.description : std::string();
    if (!WriteProfile(name, ConfigToJson(name, desc), err)) return false;
    g_cfg.profile = name;
    ConfigMarkDirty();
    LOG("profile saved: %s", name.c_str());
    return true;
}

bool ProfileLoad(const std::string& name, std::string* err) {
    std::string text;
    if (!ReadFileU8(ProfilePath(name), text)) { if (err) *err = "Файл не найден"; return false; }
    if (!ConfigFromJson(text, nullptr, err)) return false;
    g_cfg.profile = name;
    ConfigMarkDirty();
    return true;
}

// Replaces (or inserts) one top-level string of a config file and leaves everything else as it is, so
// hand-made files and unknown keys survive.
static bool SetTopString(std::string& text, const char* key, const std::string& value) {
    JVal root;
    if (!ParseRoot(text, root, nullptr) || root.t != JVal::Obj) return false;
    std::string js;
    JStr(js, value);
    const char *p = text.data(), *end = p + text.size();
    JParser ps{p, end, {}};
    ps.Ws(); ++ps.p;                       // {
    const char* afterBrace = ps.p;
    for (;;) {
        ps.Ws();
        std::string k;
        if (ps.p >= end || *ps.p != '"' || !ps.String(k)) break;
        ps.Ws(); ++ps.p; ps.Ws();          // :
        const char* v0 = ps.p;
        JVal v;
        if (!ps.Value(v)) return false;
        if (k == key) { text.replace(v0 - p, ps.p - v0, js); return true; }
        ps.Ws();
        if (ps.p >= end || *ps.p != ',') break;
        ++ps.p;
    }
    text.insert(afterBrace - p, "\n  \"" + std::string(key) + "\": " + js + (root.o.empty() ? "\n" : ","));
    return true;
}

bool ProfileDescribe(const std::string& name, const std::string& description, std::string* err) {
    std::string text;
    if (!ReadFileU8(ProfilePath(name), text)) { if (err) *err = "Файл не найден"; return false; }
    if (!SetTopString(text, "description", description)) { if (err) *err = "Файл повреждён"; return false; }
    if (!WriteFileU8(ProfilePath(name), text)) { if (err) *err = "Не удалось записать файл"; return false; }
    return true;
}

static std::string UniqueProfile(const std::string& base) {
    std::string name = base;
    for (int i = 2; ProfileExists(name) && i < 1000; ++i) name = base + " (" + std::to_string(i) + ")";
    return name;
}

bool ProfileDuplicate(const std::string& name, std::string* outName, std::string* err) {
    std::string text, to = UniqueProfile(name);
    if (!ReadFileU8(ProfilePath(name), text)) { if (err) *err = "Файл не найден"; return false; }
    SetTopString(text, "name", to);
    if (!WriteFileU8(ProfilePath(to), text)) { if (err) *err = "Не удалось записать файл"; return false; }
    if (outName) *outName = to;
    return true;
}

bool ProfileRename(const std::string& from, const std::string& rawTo, std::string* err) {
    std::string to = SafeName(rawTo);
    if (to.empty()) { if (err) *err = "Введите название"; return false; }
    if (to == from) return true;
    if (ProfileExists(to)) { if (err) *err = "Конфиг с таким названием уже есть"; return false; }
    if (!MoveFileW(W(ProfilePath(from)).c_str(), W(ProfilePath(to)).c_str())) { if (err) *err = "Не удалось переименовать"; return false; }
    MoveFileW(W(ProfilesDir() + "backups\\" + from).c_str(), W(ProfilesDir() + "backups\\" + to).c_str());
    std::string text;   // keep the stored name in sync
    if (ReadFileU8(ProfilePath(to), text) && SetTopString(text, "name", to)) WriteFileU8(ProfilePath(to), text);
    if (g_cfg.profile == from) { g_cfg.profile = to; ConfigMarkDirty(); }
    return true;
}

bool ProfileDelete(const std::string& name) {
    bool ok = DeleteFileW(W(ProfilePath(name)).c_str()) != 0;
    if (ok && g_cfg.profile == name) { g_cfg.profile.clear(); ConfigMarkDirty(); }
    return ok;
}

// Imports JSON text as a new config (unique name) and applies it.
bool ProfileImport(const std::string& text, const std::string& fallbackName, std::string* outName, std::string* err) {
    ConfigData d;
    if (!ConfigParse(text, d, err)) return false;
    std::string name = SafeName(d.name.empty() ? fallbackName : d.name);
    name = UniqueProfile(name.empty() ? "Импорт" : name);
    if (!ConfigFromJson(text, nullptr, err) || !ProfileSave(name, err)) return false;
    if (!d.description.empty()) ProfileDescribe(name, d.description, nullptr);
    if (outName) *outName = name;
    return true;
}

// ======================================================================== themes
// A theme is the visual part of the settings. Layout, behaviour, texts and gameplay are never changed by it.
static bool NotInTheme(const char* k) {
    static const char* skip[] = {"cui_subtab", "cui_layout", "cui_panel_w", "cui_off_x", "cui_off_y", "cui_columns", "cui_sub_mode", "cui_popup_outside",
                                 "cui_popup_primary_in", "cui_auto_more", "cui_more_label", "cui_title1", "cui_title2", "cui_tag_text", "cui_coins",
                                 "cui_pause", "cui_pause_title", "cui_hint", "cui_back_btn", "cui_header", "cui_tag", "cui_primary_place", "cui_scale", "cui_popup_w", "cui_primary_w", "cui_primary_side", "cui_native_hint",
                                 "menu_key", "menu_scale", "menu_w", "menu_h", "menu_side", "menu_status",
                                 "menu_style", "menu_rows", "menu_tab_h", "menu_tab_look", "menu_group_caps", "menu_groups", "menu_group0", "menu_group1", "menu_group2", "menu_group3", "menu_group4", "menu_side_right", "menu_hide", "menu_order", "menu_font", "menu_row", "menu_gap"};
    for (auto s : skip) if (!strcmp(k, s)) return true;
    static const char* pre[] = {"cui_", "accent_", "menu_", "blur_", "wm_bg_", "wm_style", "wm_border", "toast_anim", "toast_style", "toast_alpha"};
    for (auto p : pre) if (!strncmp(k, p, strlen(p))) return false;
    return strcmp(k, "opacity") != 0;
}
static void CopyTheme(Config& dst, const Config& src) { for (auto& e : g_entries) if (!NotInTheme(e.key)) CopyEntry(dst, src, e); }

static const char* kThemes[] = {"Midnight", "AMOLED", "Cyberpunk", "Glass", "Minimal", "Neon", "Classic", "Новый год", "Хэллоуин", "Сакура", "Матрица", "Космос", "Иней", "Закат", "Радуга"};
int ThemeBuiltinCount() { return (int)std::size(kThemes); }
const char* ThemeBuiltinName(int i) { return i >= 0 && i < ThemeBuiltinCount() ? kThemes[i] : ""; }

bool ThemeBuiltinConfig(int i, Config& out) {
    if (i < 0 || i >= ThemeBuiltinCount()) return false;
    Config c;   // defaults = Classic
    auto set = [](float* d, float r, float g, float b) { d[0] = r; d[1] = g; d[2] = b; };
    auto col = [&](int slot, float r, float g, float b) { c.cuiColOn[slot] = true; set(c.cuiCol[slot], r, g, b); };
    switch (i) {
    case 0:  // Midnight
        set(c.accent, 0.42f, 0.55f, 1.f); set(c.menuBg, 0.035f, 0.045f, 0.09f); set(c.cuiPanelCol, 0.03f, 0.04f, 0.09f); set(c.cuiPanelCol2, 0.09f, 0.08f, 0.24f);
        c.cuiBg = 4; c.cuiGradAngle = 20; c.cuiPanelAlpha = 0.94f; c.cuiGlow = 0.10f; c.cuiRadius = 14; c.cuiPrimaryStyle = 1; c.cuiVignette = 0.35f;
        col(CC_Group, 0.45f, 0.50f, 0.70f); set(c.wmBgCol, 0.03f, 0.04f, 0.09f); c.cuiItemShadow = 0.25f;
        break;
    case 1:  // AMOLED
        set(c.accent, 0.90f, 0.92f, 0.95f); set(c.menuBg, 0, 0, 0); set(c.cuiPanelCol, 0, 0, 0); c.opacity = 1.f; c.menuGlow = false;
        c.cuiBg = 1; c.cuiPanelAlpha = 1.f; c.cuiGlow = 0.f; c.cuiGlowK = 0.f; c.cuiBtnStyle = 2; c.cuiBorderA = 0.8f; c.cuiShadowA = 0.f; c.cuiRadius = 10;
        c.cuiDim = 0.45f; set(c.wmBgCol, 0, 0, 0); c.toastAlpha = 1.f; c.menuDim = 0.55f; c.blurOn = false;
        break;
    case 2:  // Cyberpunk
        set(c.accent, 0.98f, 0.92f, 0.10f); set(c.menuBg, 0.055f, 0.03f, 0.08f); set(c.cuiPanelCol, 0.06f, 0.02f, 0.10f); set(c.cuiPanelCol2, 0.02f, 0.12f, 0.16f);
        c.cuiBg = 4; c.cuiGradAngle = 135; c.cuiPattern = 3; c.cuiPatternA = 0.07f; c.cuiBtnStyle = 8; c.cuiRadius = 2; c.menuRadius = 4; c.cuiPopupR = 4;
        c.cuiPageAnim = 0; c.cuiPageSpeed = 1.5f; c.cuiGlowK = 1.6f; c.cuiPrimaryStyle = 0; c.wmStyle = 1; c.toastStyle = 2; c.cuiBorderW = 1.5f;
        col(CC_Title2, 0.f, 0.95f, 0.95f); col(CC_Tag, 1.f, 0.18f, 0.55f); col(CC_Border, 0.f, 0.85f, 0.90f); col(CC_Toggle, 1.f, 0.18f, 0.55f);
        break;
    case 3:  // Glass
        set(c.accent, 0.55f, 0.82f, 1.f); set(c.menuBg, 0.09f, 0.11f, 0.15f); c.opacity = 0.72f; set(c.cuiPanelCol, 0.10f, 0.13f, 0.18f);
        c.cuiBg = 2; c.cuiPanelAlpha = 0.80f; c.cuiBtnStyle = 5; c.cuiRadius = 20; c.menuRadius = 24; c.cuiDim = 0.15f; c.cuiGlow = 0.05f; c.cuiBorderA = 1.6f;
        c.cuiPageAnim = 2; c.cuiPrimaryStyle = 1; c.toastAlpha = 0.8f; c.toastAnim = 1; set(c.wmBgCol, 0.09f, 0.11f, 0.15f); c.menuDim = 0.2f;
        c.blurPower = 0.7f; c.blurTint = 0.42f; c.blurSat = 1.4f; c.blurHud = true; c.menuCardA = 0.75f; c.menuCardRadius = 14; c.menuCardBorder = 1.8f;
        break;
    case 4:  // Minimal
        set(c.accent, 0.86f, 0.87f, 0.90f); set(c.menuBg, 0.07f, 0.07f, 0.075f); set(c.cuiPanelCol, 0.05f, 0.05f, 0.055f); c.menuIcons = false; c.menuGlow = false;
        c.cuiBg = 0; c.cuiGlow = 0.f; c.cuiGlowK = 0.f; c.cuiBtnStyle = 4; c.cuiArrows = false; c.cuiBar = false; c.cuiRadius = 6; c.menuRadius = 10;
        c.cuiPageAnim = 2; c.cuiStagger = false; c.cuiShadowA = 0.5f; c.wmStyle = 2; c.toastStyle = 1; c.toastAnim = 1; c.cuiPrimaryStyle = 2; c.blurOn = false;
        break;
    case 5:  // Neon
        set(c.accent, 0.25f, 1.f, 0.72f); set(c.menuBg, 0.025f, 0.03f, 0.05f); set(c.cuiPanelCol, 0.02f, 0.025f, 0.05f);
        c.cuiBg = 5; c.cuiBtnStyle = 7; c.cuiPrimaryStyle = 3; c.cuiPulse = true; c.cuiGlowK = 1.8f; c.cuiGlow = 0.16f; c.cuiRadius = 18; c.cuiBorderW = 1.5f;
        c.cuiPageAnim = 5; c.cuiHoverAnim = 1; c.cuiPopupAnim = 2; c.toastAnim = 2; col(CC_Title2, 1.f, 0.30f, 0.85f); col(CC_Slider, 1.f, 0.30f, 0.85f);
        break;
    case 6:  // Classic: as before 3.0
        c.blurOn = false;
        break;
    case 7:  // New Year
        set(c.accent, 0.93f, 0.27f, 0.30f); set(c.menuBg, 0.045f, 0.075f, 0.11f); set(c.cuiPanelCol, 0.03f, 0.07f, 0.11f); set(c.cuiPanelCol2, 0.16f, 0.03f, 0.06f);
        c.menuDecor = 1; c.menuRadius = 20; c.cuiBg = 4; c.cuiGradAngle = 160; c.cuiPattern = 1; c.cuiPatternA = 0.10f; c.cuiRadius = 16; c.cuiPrimaryStyle = 1;
        col(CC_Title2, 0.95f, 0.30f, 0.32f); col(CC_Tag, 0.35f, 0.85f, 0.55f); col(CC_Toggle, 0.30f, 0.78f, 0.48f); set(c.wmBgCol, 0.04f, 0.08f, 0.12f);
        break;
    case 8:  // Halloween
        set(c.accent, 1.f, 0.50f, 0.10f); set(c.menuBg, 0.055f, 0.035f, 0.075f); set(c.cuiPanelCol, 0.05f, 0.03f, 0.07f); set(c.cuiPanelCol2, 0.16f, 0.06f, 0.02f);
        c.menuDecor = 2; c.menuRadius = 8; c.cuiBg = 4; c.cuiGradAngle = 10; c.cuiVignette = 0.5f; c.cuiRadius = 6; c.cuiGlowK = 1.4f; set(c.wmBgCol, 0.05f, 0.03f, 0.07f);
        col(CC_Title2, 1.f, 0.50f, 0.10f); col(CC_Tag, 0.62f, 0.40f, 0.95f);
        break;
    case 9:  // Sakura
        set(c.accent, 1.f, 0.60f, 0.74f); set(c.menuBg, 0.10f, 0.065f, 0.09f); set(c.cuiPanelCol, 0.10f, 0.06f, 0.09f); set(c.cuiPanelCol2, 0.20f, 0.10f, 0.17f);
        c.menuDecor = 3; c.menuRadius = 26; c.cuiBg = 4; c.cuiGradAngle = 30; c.cuiRadius = 22; c.cuiBtnStyle = 5; c.cuiPrimaryStyle = 1; c.cuiPageAnim = 1;
        set(c.wmBgCol, 0.10f, 0.06f, 0.09f);
        break;
    case 10: // Matrix
        set(c.accent, 0.20f, 1.f, 0.35f); set(c.menuBg, 0.f, 0.03f, 0.01f); set(c.cuiPanelCol, 0.f, 0.03f, 0.01f); set(c.wmBgCol, 0.f, 0.03f, 0.01f);
        c.menuDecor = 4; c.menuRadius = 2; c.cuiBg = 1; c.cuiPattern = 2; c.cuiPatternA = 0.05f; c.cuiRadius = 0; c.cuiPopupR = 2; c.cuiBtnStyle = 2; c.cuiPrimaryStyle = 2; c.wmStyle = 1; c.blurOn = false; c.menuCardRadius = 2; c.menuSwitch = 1; c.menuSlider = 2;
        col(CC_Text, 0.72f, 1.f, 0.78f); col(CC_Title, 0.80f, 1.f, 0.85f);
        break;
    case 11: // Space
        set(c.accent, 0.60f, 0.50f, 1.f); set(c.menuBg, 0.02f, 0.02f, 0.055f); set(c.cuiPanelCol, 0.02f, 0.02f, 0.06f); set(c.wmBgCol, 0.02f, 0.02f, 0.055f);
        c.menuDecor = 5; c.menuRadius = 18; c.cuiBg = 5; c.cuiRadius = 16; c.cuiGlowK = 1.3f; c.cuiPrimaryStyle = 1; col(CC_Title2, 0.45f, 0.80f, 1.f);
        break;
    case 12: // Frost
        set(c.accent, 0.62f, 0.88f, 1.f); set(c.menuBg, 0.13f, 0.18f, 0.24f); set(c.cuiPanelCol, 0.13f, 0.18f, 0.24f); set(c.wmBgCol, 0.12f, 0.17f, 0.23f); set(c.menuCard, 0.80f, 0.90f, 1.f);
        c.blurPower = 0.85f; c.blurTint = 0.34f; c.blurSat = 0.8f; c.blurHud = true; c.menuCardA = 0.13f; c.menuCardRadius = 16; c.menuCardBorder = 2.6f; c.menuRadius = 28;
        c.cuiBg = 2; c.cuiPanelAlpha = 0.75f; c.cuiBtnStyle = 5; c.cuiRadius = 20; c.cuiPrimaryStyle = 1; c.cuiDim = 0.12f; c.toastAlpha = 0.8f; c.menuDim = 0.15f; c.menuDecor = 1; c.menuDecorK = 0.5f;
        break;
    case 13: // Sunset
        set(c.accent, 1.f, 0.56f, 0.36f); set(c.menuBg, 0.17f, 0.05f, 0.13f); set(c.menuBg2, 0.07f, 0.04f, 0.17f); set(c.cuiPanelCol, 0.17f, 0.05f, 0.13f); set(c.cuiPanelCol2, 0.06f, 0.04f, 0.17f);
        c.menuFill = 1; c.menuFillAngle = 25; c.menuOutline = 1; c.menuCardA = 0.45f; c.menuCardRadius = 13; c.blurTint = 0.70f; c.menuRadius = 20; c.menuSlider = 1;
        c.cuiBg = 4; c.cuiGradAngle = 25; c.cuiRadius = 16; c.cuiPrimaryStyle = 1; col(CC_Title2, 1.f, 0.56f, 0.36f); set(c.wmBgCol, 0.12f, 0.04f, 0.11f);
        break;
    case 14: // Rainbow
        set(c.accent, 0.45f, 0.75f, 1.f); set(c.menuBg, 0.03f, 0.03f, 0.045f); set(c.cuiPanelCol, 0.03f, 0.03f, 0.045f); set(c.wmBgCol, 0.03f, 0.03f, 0.045f);
        c.accentRainbow = true; c.menuOutline = 1; c.menuPattern = 1; c.menuPatternA = 0.05f; c.wmTextAccent = true; c.blurPower = 0.6f; c.cuiGlowK = 1.4f; c.cuiPrimaryStyle = 1;
        break;
    default: break;
    }
    ConfigSanitize(c);
    out = g_cfg;
    CopyTheme(out, c);
    out.theme = kThemes[i];
    return true;
}

static std::string ThemesDir() { return g_baseDir + "themes\\"; }
std::string ThemesFolder() { return ThemesDir(); }

std::string ThemeToJson(const std::string& name) {
    std::string o = "{\n  \"zenclient_theme\": 1,\n  \"name\": ";
    JStr(o, name);
    o += ",\n  \"settings\": {";
    bool first = true;
    char num[64];
    for (auto& e : g_entries) {
        if (NotInTheme(e.key)) continue;
        o += first ? "\n    " : ",\n    ";
        first = false;
        JStr(o, e.key);
        o += ": ";
        if (e.type == 'b') o += *static_cast<bool*>(e.ptr) ? "true" : "false";
        else if (e.type == 'f') { snprintf(num, sizeof num, "%.4f", *static_cast<float*>(e.ptr)); o += num; }
        else if (e.type == 's') JStr(o, *static_cast<std::string*>(e.ptr));
        else { snprintf(num, sizeof num, "%d", *static_cast<int*>(e.ptr)); o += num; }
    }
    return o + "\n  }\n}\n";
}

// Themes and whole configs are accepted; only the visual keys are taken from either.
static bool ThemeParse(const std::string& text, Config& out, std::string* name, std::string* err) {
    JVal root;
    if (!ParseRoot(text, root, err)) return false;
    const JVal* st = root.t == JVal::Obj ? root.Get("settings") : nullptr;
    if (!st || st->t != JVal::Obj) { if (err) *err = "Это не тема ZenClient (нет раздела settings)"; return false; }
    Config c;
    if (!ReadSettings(*st, c, NotInTheme)) { if (err) *err = "В файле нет параметров оформления"; return false; }
    ConfigSanitize(c);
    out = g_cfg;
    CopyTheme(out, c);
    if (name) { const JVal* n = root.Get("name"); *name = n && n->t == JVal::Str ? n->s : std::string(); }
    return true;
}

static std::vector<Config> g_undo;
static bool g_preview = false;
static Config g_beforePreview;
static float g_previewDirty = -1.f;

void ThemePushUndo() {
    g_undo.push_back(g_cfg);
    if (g_undo.size() > 20) g_undo.erase(g_undo.begin());
}
size_t ThemeUndoCount() { return g_undo.size(); }
bool ThemeUndo() {
    if (g_undo.empty()) return false;
    // also what themes never touch (layout, texts of the custom menu, the window), as presets and resets change it
    for (auto& e : g_entries) if (!NotInTheme(e.key) || (!strncmp(e.key, "cui_", 4) && strcmp(e.key, "cui_subtab")) || (!strncmp(e.key, "menu_", 5) && strcmp(e.key, "menu_key")) || !strncmp(e.key, "anim", 4)) CopyEntry(g_cfg, g_undo.back(), e);
    g_cfg.theme = g_undo.back().theme;
    g_undo.pop_back();
    ConfigMarkDirty();
    return true;
}
bool ThemePreviewActive() { return g_preview; }
void ThemePreviewBegin() {
    if (g_preview) { CopyTheme(g_cfg, g_beforePreview); g_cfg.theme = g_beforePreview.theme; return; }   // next candidate
    g_beforePreview = g_cfg;
    g_previewDirty = g_dirtyTimer;
    g_preview = true;
}
void ThemePreviewEnd(bool keep) {
    if (!g_preview) return;
    g_preview = false;
    if (keep) {
        g_undo.push_back(g_beforePreview);
        if (g_undo.size() > 20) g_undo.erase(g_undo.begin());
        ConfigMarkDirty();
    } else {
        // only the look is rolled back: other settings changed meanwhile stay and are saved
        CopyTheme(g_cfg, g_beforePreview);
        g_cfg.theme = g_beforePreview.theme;
        if (g_previewDirty >= 0 || g_dirtyTimer >= 0) ConfigMarkDirty();
    }
}

// The look of the ZenClient window (not of the custom game menu) back to the defaults; the menu key stays.
void ThemeResetWindow() {
    if (g_preview) ThemePreviewEnd(false);
    ThemePushUndo();
    const Config d;
    for (auto& e : g_entries) {
        std::string k = e.key;
        if ((k.rfind("menu_", 0) == 0 && k != "menu_key") || k.rfind("accent_", 0) == 0 || k.rfind("blur_", 0) == 0 || k == "opacity" || k == "animations" || k == "anim_speed") CopyEntry(g_cfg, d, e);
    }
    ConfigMarkDirty();
}
static void ApplyTheme(const Config& c, const std::string& name) {
    if (!g_preview) ThemePushUndo();
    CopyTheme(g_cfg, c);
    g_cfg.theme = name;
    ConfigMarkDirty();
}
void ThemeApplyBuiltin(int i) { Config c; if (ThemeBuiltinConfig(i, c)) ApplyTheme(c, kThemes[i]); }
bool ThemeFromJson(const std::string& text, std::string* name, std::string* err) {
    Config c;
    std::string n;
    if (!ThemeParse(text, c, &n, err)) return false;
    ApplyTheme(c, n);
    if (name) *name = n;
    return true;
}
bool ThemeRead(const std::string& name, Config& out, std::string* err) {
    std::string text;
    if (!ReadFileU8(ThemesDir() + name + ".json", text)) { if (err) *err = "Файл темы не найден"; return false; }
    if (!ThemeParse(text, out, nullptr, err)) return false;
    out.theme = name;
    return true;
}
bool ThemeLoad(const std::string& name, std::string* err) {
    Config c;
    if (!ThemeRead(name, c, err)) return false;
    ApplyTheme(c, name);
    return true;
}
std::vector<std::string> ThemeList() {
    std::vector<std::string> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(W(ThemesDir() + "*.json").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::wstring fn = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fn.size() > 5 && !_wcsicmp(fn.c_str() + fn.size() - 5, L".json")) out.push_back(U8(fn.substr(0, fn.size() - 5)));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}
bool ThemeSave(const std::string& rawName, std::string* err) {
    std::string name = SafeName(rawName);
    if (name.empty()) { if (err) *err = "Введите название темы"; return false; }
    CreateDirectoryW(W(ThemesDir()).c_str(), nullptr);
    if (!WriteFileU8(ThemesDir() + name + ".json", ThemeToJson(name))) { if (err) *err = "Не удалось записать файл темы"; return false; }
    g_cfg.theme = name;
    ConfigMarkDirty();
    return true;
}
bool ThemeDelete(const std::string& name) { return DeleteFileW(W(ThemesDir() + name + ".json").c_str()) != 0; }
