// Tests of settings, configs and themes. No game and no window needed.
//   state_test <empty work folder> [old config.ini] [old config.json]
#include "../src/native.hpp"
#include "state.hpp"
#include "log.hpp"
#include "version.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)

static std::string Slurp(const std::string& p) { std::string s; ReadFileU8(p, s); return s; }
static bool Near(float a, float b) { return std::fabs(a - b) < 0.0006f; }

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    g_baseDir = std::string(argv[1]) + "\\";
    zlog::Init(g_baseDir + "test.log");
    std::string err, name;
    const Config def;

    // ---- files written by the previous version
    if (argc > 2) {
        std::string before = Slurp(argv[2]);
        // without the mark of the last reset the file is ignored, once
        size_t mark = before.find("settings_version=");
        if (mark != std::string::npos) before.erase(mark, before.find('\n', mark) + 1 - mark);
        ConfigResetAll();
        const std::string clean = ConfigToJson("");
        g_cfg.god = true; ConfigSave(); ConfigResetAll();
        CHECK(WriteFileUtf8(g_baseDir + "config.ini", before));
        ConfigLoad(); CHECK(ConfigToJson("") == clean);
        ConfigTick(5.f); CHECK(Slurp(g_baseDir + "config.ini").find("settings_version=") != std::string::npos);   // written over at once
        g_cfg.god = true; ConfigSave(); ConfigResetAll(); ConfigLoad(); CHECK(g_cfg.god);                          // kept from now on
        ConfigResetAll();
        CHECK(WriteFileUtf8(g_baseDir + "config.ini", "settings_version=" + std::to_string(ZEN_SETTINGS) + "\n" + before));
        ConfigLoad();
        int lines = 0, kept = 0;
        ConfigSave();
        std::string after = "\n" + Slurp(g_baseDir + "config.ini");
        for (size_t p = 0; p < before.size();) {
            size_t e = before.find('\n', p);
            if (e == std::string::npos) e = before.size();
            std::string l = before.substr(p, e - p);
            while (!l.empty() && l.back() == '\r') l.pop_back();
            p = e + 1;
            if (l.empty() || l[0] == ';') continue;
            ++lines;
            std::string norm = after;
            size_t q;
            while ((q = norm.find('\r')) != std::string::npos) norm.erase(q, 1);
            if (norm.find("\n" + l + "\n") != std::string::npos) ++kept; else printf("  changed: %s\n", l.c_str());
        }
        printf("old config.ini: %d of %d lines unchanged after load + save\n", kept, lines);
        CHECK(lines > 100 && kept == lines);
    }
    if (argc > 3) {
        ConfigData d;
        CHECK(ConfigParse(Slurp(argv[3]), d, &err));
        CHECK(d.cfg.espLabelStyle == def.espLabelStyle && d.cfg.cuiGlowK == def.cuiGlowK && !d.cfg.cuiColOn[0]);
        CHECK(ProfileImport(Slurp(argv[3]), "x", &name, &err));
        printf("old profile imported as '%s'\n", name.c_str());
        ConfigData back;
        CHECK(ProfileRead(name, back, &err));
        CHECK(ConfigCompare(d, back).empty());
    }

    // ---- round trip of every setting type
    ConfigResetAll();
    g_cfg.cuiColOn[CC_Border] = true; g_cfg.cuiCol[CC_Border][1] = 0.25f; g_cfg.toastMute = 5; g_cfg.wmText = "Текст \"в\" \\ кавычках";
    g_cfg.cuiBg = 5; g_cfg.espCatCol[IT_Weapon][2] = 0.125f;
    g_cuiRules["k"] = {CP_More, 3, true, false, "Orig", "Своё"};
    g_cuiPages["p"] = {2, "Заголовок"};
    {   // the own look of an element
        CuiLook l; CHECK(LookText(l).empty() && LookParse("") == l);
        l.style = 11; l.edge = 2; l.edgeW = 3.5f; l.radius = 0; l.fillOn = true; l.fill[1] = 0.25f; l.sub = "а;b:c;sub:|";
        CHECK(LookParse(LookText(l)) == l);
        l.sub.clear(); CHECK(LookText(l).find("sub") == std::string::npos && LookText(l).find("height") == std::string::npos && LookParse(LookText(l)) == l);
        CuiLook only; only.sub = "x"; CHECK(LookText(only) == "sub:x" && LookParse("sub:x") == only);
        CuiLook bad = LookParse("style:99;edge:-4;width:nan;height:1e99;fill:1,2,-1,nan;accent:1,5,-5,0.5;:;x;;unknown:1;text:");
        CHECK(bad.style == 12 && bad.edge == 0 && bad.width == 1.f && bad.height == 160.f && !bad.fillOn && bad.accOn && bad.acc[0] == 1.f && bad.acc[1] == 0.f && bad.text == 0.6f);
        g_cuiRules["k"].native = true; g_cuiRules["k"].look = l; g_cuiRules["btn7"].look.sub = "вторая | строка";
        g_cuiButtons = {{7, 2, CA_Bind, 0, "Бог | \"режим\"", "bind_god"}, {9, 0, CA_Tab, 12, "", ""}};
        ConfigData a1, b1; ConfigCurrent(a1); CHECK(ConfigParse(ConfigToJson("x"), b1, &err) && ConfigCompare(a1, b1).empty() && b1.buttons == g_cuiButtons && b1.rules["k"].native);
        b1.buttons[0].arg = 3; CHECK(ConfigCompare(a1, b1).size() == 1); b1 = a1; b1.rules["k"].look.gap = 5; CHECK(ConfigCompare(a1, b1).size() == 1); b1 = a1; b1.rules["k"].native = false; CHECK(ConfigCompare(a1, b1).size() == 1);
        ConfigSave(); ConfigResetAll(); CHECK(g_cuiButtons.empty() && g_cuiRules.empty()); ConfigLoad();
        CHECK(g_cuiRules["k"].native && g_cuiRules["k"].look == l && g_cuiRules["k"].label == "Своё" && g_cuiRules["btn7"].look.sub == "вторая / строка" && g_cuiButtons.size() == 2 && g_cuiButtons[0].label == "Бог / \"режим\"" && g_cuiButtons[1].arg == 12 && CuiButtonNewId() == 10);
        std::string many = "{\"settings\":{},\"ui_buttons\":[5,{},{\"id\":3,\"where\":99,\"action\":-7,\"number\":1e30},{\"id\":3}"; for (int i = 10; i < 80; ++i) many += ",{\"id\":" + std::to_string(i) + "}";
        CHECK(ConfigParse(many + "]}", b1, &err) && (int)b1.buttons.size() == kMaxButtons && b1.buttons[0].where == 2 && b1.buttons[0].act == 0 && b1.buttons[0].arg == 999);
        ConfigResetAll(); g_cfg.cuiColOn[CC_Border] = true; g_cfg.cuiCol[CC_Border][1] = 0.25f; g_cfg.toastMute = 5; g_cfg.wmText = "Текст \"в\" \\ кавычках"; g_cfg.cuiBg = 5; g_cfg.espCatCol[IT_Weapon][2] = 0.125f;
        g_cuiRules["k"] = {CP_More, 3, true, false, "Orig", "Своё"}; g_cuiPages["p"] = {2, "Заголовок"};
    }
    {   // screens in the game's own look
        using W = NativeWatch; const W::Ids root{1, 2, 3, 4, 5}, shop{10, 11}, deep{20, 21, 22}, other{30, 31};
        W w; w.See(root); w.See(root); CHECK(w.path.size() == 1); w.Start(root, false); CHECK(w.on && !w.Step(root, 0.2f) && !w.Step(shop, 0.2f) && !w.Step(deep, 0.2f) && !w.Step(shop, 0.2f) && w.Step(root, 0.2f) && !w.on);
        w.Start(root, false); bool back = false; int n = 0; while (!back && n < 100) { back = w.Step(root, 0.2f); ++n; } CHECK(back && n > 10 && n < 20);           // nothing was opened
        w.Reset(); w.See(root); w.See(root); w.See(other); w.See(shop); w.See(shop); w.Start(shop, false); CHECK(w.path.size() == 2);                         // a screen in between for a moment does not count
        CHECK(!w.Step(deep, 0.2f) && w.Step(root, 0.2f) && w.path.size() == 2);                                                                              // closed straight to the first screen
        w.See(root); w.See(root); CHECK(w.path.size() == 1);
        w.Start(root, false); CHECK(!w.Step({1, 2, 3, 4, 5, 6, 7}, 0.2f) && !w.Step({}, 0.2f) && w.Step({1, 2, 4, 5}, 0.2f));                              // a window above it is another screen, a bought item is not
        w.Start(root, false); CHECK(!w.Step({}, 0.2f) && w.Step(root, 0.2f));
        w.Start(root, true); for (int i = 0; i < 50; ++i) CHECK(!w.Step(i % 2 ? root : shop, 0.2f)); w.Stop(); CHECK(!w.on && !w.Step(root, 1));               // by hand: only by hand
        CHECK(!W::Same({1}, {1, 2}) && !W::Same({}, {}) && W::Same({1}, {1}) && !W::Same({1, 2, 9}, {1, 2, 3}));
        srand(9); for (int k = 0; k < 20000; ++k) { W::Ids x; for (int i = 0; i < 6; ++i) if (rand() % 2) x.push_back(i + rand() % 3 * 10); std::sort(x.begin(), x.end()); int a = rand() % 5; if (a == 0) w.Start(x, rand() % 5 == 0); else if (a == 1) w.See(x); else if (a == 2 && rand() % 9 == 0) w.Stop(); else w.Step(x, 0.2f); if (w.path.size() > 16) { CHECK(false); break; } }
    }
    ConfigData a, b;
    ConfigCurrent(a);
    CHECK(ConfigParse(ConfigToJson("Имя", "Описание\nв две строки"), b, &err));
    CHECK(b.name == "Имя" && b.description == "Описание\nв две строки");
    CHECK(ConfigCompare(a, b).empty());

    ConfigSave();
    ConfigResetAll();
    ConfigLoad();
    CHECK(g_cfg.toastMute == 5 && Near(g_cfg.cuiCol[CC_Border][1], 0.25f) && g_cfg.wmText == a.cfg.wmText);
    CHECK(g_cuiRules["k"].label == "Своё" && g_cuiPages["p"].mode == 2);

    // ---- damaged and hostile input never changes the settings
    ConfigCurrent(a);
    for (const char* bad : {"", "{", "[]", "{\"settings\": 5}", "nonsense", "{\"settings\": {\"fov\": }}", "{\"zenclient_theme\":1,\"settings\":{}}"}) {
        CHECK(!ConfigFromJson(bad, nullptr, &err) && !err.empty());
    }
    CHECK(!ConfigFromJson(std::string(200000, '['), nullptr, &err));
    ConfigCurrent(b);
    CHECK(ConfigCompare(a, b).empty());
    CHECK(ConfigParse("{\"settings\":{\"fov\":1e308,\"cui_bg\":-1e300,\"toast_mute\":99999999999,\"speed_mul\":\"x\",\"god\":1,\"cui_shadow_size\":-5,\"unknown\":[1,{}]},"
                      "\"ui_rules\":{\"q\":{\"place\":1e99,\"order\":-1e99}}}", b, &err));
    CHECK(b.cfg.fov == 130.f && b.cfg.cuiBg == 0 && b.cfg.toastMute == 31 && b.cfg.speedMul == def.speedMul && b.cfg.god && Near(b.cfg.cuiShadowSize, 0.2f));
    CHECK(b.rules["q"].place == CP_Hidden && b.rules["q"].order == -1000);
    WriteFileUtf8(g_baseDir + "config.ini", "settings_version=" + std::to_string(ZEN_SETTINGS) + "\nspeed_mul=nan\nfly_speed=nan\nopacity=nan\naccent_r=nan\nmenu_w=nan\nhud_scale=nan\ntab=77\nbroken line\n=\n");
    ConfigLoad();
    CHECK(g_cfg.speedMul == 2.f && g_cfg.flySpeed == 7.f && g_cfg.opacity == 0.95f && g_cfg.accent[0] == 0.5f && g_cfg.menuW == 640.f && g_cfg.hudScale == 0.7f && g_cfg.tab == 0);

    // ---- profiles
    ConfigResetAll();
    CHECK(ProfileSave("Стелс", &err));
    CHECK(ProfileDescribe("Стелс", "Для \"тихой\" игры", &err));
    CHECK(ProfileBackups("Стелс").empty());
    g_cfg.god = true;
    CHECK(ProfileSave("Стелс", &err));
    ConfigData p;
    CHECK(ProfileRead("Стелс", p, &err) && p.cfg.god && p.description == "Для \"тихой\" игры");   // overwriting keeps the description
    CHECK(ProfileBackups("Стелс").size() == 1);
    CHECK(ProfileSave("Стелс", &err) && ProfileBackups("Стелс").size() == 1);                       // same content: no extra copy
    for (int i = 0; i < 9; ++i) { g_cfg.fov = 60.f + i; CHECK(ProfileSave("Стелс", &err)); Sleep(3); }
    auto bk = ProfileBackups("Стелс");
    CHECK(bk.size() == 5 && bk[0] > bk[4]);
    CHECK(ProfileRestore("Стелс", bk[0], &err) && ProfileRead("Стелс", p, &err) && Near(p.cfg.fov, 67.f));
    CHECK(!ProfileRestore("Стелс", "nope", &err));
    CHECK(ProfileDuplicate("Стелс", &name, &err) && name == "Стелс (2)" && ProfileRead(name, p, &err) && p.name == name);
    CHECK(ProfileRename("Стелс (2)", "a/b:c", &err) && ProfileExists("abc") && ProfileRead("abc", p, &err) && p.name == "abc");
    CHECK(!ProfileRename("abc", "Стелс", &err));
    WriteFileUtf8(ProfilesFolder() + "битый.json", "{ \"settings\": ");
    bool sawBroken = false, sawDesc = false;
    for (int pass = 0; pass < 2; ++pass)
        for (auto& i : ProfileList()) { if (i.name == "битый") sawBroken = !i.error.empty(); if (i.name == "Стелс") sawDesc = i.description == "Для \"тихой\" игры"; }
    CHECK(sawBroken && sawDesc);
    CHECK(!ProfileLoad("битый", &err));
    ConfigData x, y;
    x.cfg = Config{}; y.cfg = Config{};
    y.cfg.god = true; y.cfg.accent[0] = 1.f; y.cfg.accent[2] = 0.f;
    auto df = ConfigCompare(x, y);
    CHECK(df.size() == 2 && df[0].label == "God Mode" && df[1].key == "accent" && df[1].b == "#FFDE00");

    // ---- themes
    ConfigResetAll();
    g_cfg.god = true; g_cfg.cuiTitle1 = "Моё"; g_cfg.cuiLayout = 2; g_cfg.menuW = 900;
    for (int i = 0; i < ThemeBuiltinCount(); ++i) {
        ThemeApplyBuiltin(i);
        CHECK(g_cfg.god && g_cfg.cuiTitle1 == "Моё" && g_cfg.cuiLayout == 2 && g_cfg.menuW == 900 && g_cfg.theme == ThemeBuiltinName(i));
    }
    CHECK(ThemeUndoCount() == (size_t)ThemeBuiltinCount());
    {   // a theme brings the decoration, but not the look of the menu, the columns or the PvP rules
        Config keep = g_cfg; Config t; g_cfg.menuStyle = 2; g_cfg.autoRules = "1,0,0,5.00,0;"; g_cfg.pvpLevel = 4; g_cfg.menuDecor = 0;
        CHECK(ThemeBuiltinConfig(7, t) && t.menuDecor == 1 && t.menuStyle == 2 && t.autoRules == "1,0,0,5.00,0;" && t.pvpLevel == 4);
        CHECK(ThemeBuiltinConfig(6, t) && t.menuDecor == 0);
        g_cfg.pvpHpHis = 1e9f; g_cfg.pvpRounds = 0; g_cfg.menuDecor = 99; std::string wild = ConfigToJson(""), e; ConfigFromJson(wild, nullptr, &e);
        CHECK(g_cfg.pvpHpHis == 1000.f && g_cfg.pvpRounds == 1 && g_cfg.menuDecor == 5);
        g_cfg = keep;
    }
    {   // 3.0: folded and hidden tabs, "reset the look" keeps everything else
        Config keep = g_cfg;
        g_cfg.menuHide = 2097151; g_cfg.routeName = "Мой \"путь\""; g_cfg.slotItem[5] = "Hammer"; g_cfg.crossSize = 900; g_cfg.menuGroups = "17:3"; g_cfg.menuGroupName[2] = "Ран"; g_cfg.binds[BA_Slot6] = 'Q'; g_cfg.menuTabH = 5; g_cfg.menuStyle = 1; g_cfg.autoRules = "1,0,2,5.00,3;"; g_cfg.rewindSpeed = 99; g_cfg.wmStyle = 9; g_cfg.wmFx = -4; g_cfg.wmHeight = 900; g_cfg.wmOrder = "3,1"; g_cfg.wmNote = "{fps} | \"к/с\""; g_cfg.wmGlowCol[1] = 0.25f; g_cfg.wmEdge = 2; g_cfg.senseDist = -3; g_cfg.binds[BA_Rewind] = 'Z'; g_cfg.menuOrder = "3,1"; g_cfg.blurTint = 7; g_cfg.menuCardRadius = -4;
        std::string js = ConfigToJson(""), e; CHECK(ConfigFromJson(js, nullptr, &e));
        CHECK(g_cfg.routeName == "Мой \"путь\"" && g_cfg.slotItem[5] == "Hammer" && g_cfg.crossSize == 40.f && g_cfg.menuGroups == "17:3" && g_cfg.menuGroupName[2] == "Ран" && g_cfg.binds[BA_Slot6] == 'Q' && g_cfg.menuTabH == 30.f);
    CHECK(g_cfg.menuStyle == 2 && g_cfg.autoRules == "1,0,2,5.00,3;" && g_cfg.rewindSpeed == 8.f && g_cfg.wmStyle == 4 && g_cfg.wmFx == 0 && g_cfg.wmHeight == 64.f && g_cfg.wmOrder == "3,1" && g_cfg.wmNote.find("{fps}") == 0 && g_cfg.wmGlowCol[1] == 0.25f && g_cfg.wmEdge == 2 && g_cfg.senseDist == 5.f);     // 0 was the window, 1 the list
        { std::string old = js; size_t p = old.find("\"menu_order\""); old.insert(p, "\"menu_fold\": 5, \"menu_col_w\": 400, \"granny_model\": \"cook\", "); CHECK(ConfigFromJson(old, nullptr, &e) && ConfigToJson("").find("menu_fold") == std::string::npos && ConfigToJson("").find("granny_model") == std::string::npos); }   // settings of older versions
        CHECK(g_cfg.menuHide == 2097151 && g_cfg.menuOrder == "3,1" && g_cfg.blurTint == 1.f && g_cfg.menuCardRadius == 0.f);
        Config t; CHECK(ThemeBuiltinConfig(12, t) && t.menuOrder == "3,1" && t.menuHide == 2097151 && t.blurHud);   // a theme does not touch the tabs
        g_cfg.god = true; g_cfg.menuKey = VK_F7; g_cfg.cuiLayout = 3;
        size_t undo = ThemeUndoCount(); ThemeResetWindow();
        CHECK(g_cfg.god && g_cfg.menuKey == VK_F7 && g_cfg.cuiLayout == 3 && g_cfg.menuHide == 0 && g_cfg.menuOrder.empty() && g_cfg.blurTint == Config().blurTint && ThemeUndoCount() >= undo);
        ThemeUndo(); g_cfg = keep;
    }
    while (ThemeUndo()) {}
    ConfigCurrent(b);
    x.cfg = Config{}; x.cfg.god = true; x.cfg.cuiTitle1 = "Моё"; x.cfg.cuiLayout = 2; x.cfg.menuW = 900;
    CHECK(ConfigCompare(x, b).empty());
    ThemeApplyBuiltin(2);
    ConfigCurrent(a);
    CHECK(ThemeSave("Моя: тема", &err) && ThemeList().size() == 1 && ThemeList()[0] == "Моя тема");
    ThemeApplyBuiltin(1);
    CHECK(ThemeLoad("Моя тема", &err));
    a.cfg.theme = g_cfg.theme;
    ConfigCurrent(b);
    CHECK(ConfigCompare(a, b).empty());
    CHECK(!ThemeFromJson("{\"settings\":{\"god\":true}}", &name, &err));    // nothing visual inside
    // preview: rolled back look, other changes kept, nothing written before the decision
    ConfigSave();
    std::string disk = Slurp(g_baseDir + "config.ini");
    ThemePreviewBegin(); ThemeApplyBuiltin(4);
    ThemePreviewBegin(); ThemeApplyBuiltin(5);
    g_cfg.fly = true; ConfigMarkDirty(); ConfigTick(5.f);
    CHECK(Slurp(g_baseDir + "config.ini") == disk);
    ConfigFlush();                                         // closing the game during a preview
    CHECK(!ThemePreviewActive() && g_cfg.fly && g_cfg.theme == "Моя тема" && Slurp(g_baseDir + "config.ini").find("fly=1") != std::string::npos);
    g_cfg.fly = false;
    ConfigCurrent(b);
    CHECK(ConfigCompare(a, b).empty());

    // ---- every setting has a readable name in the comparison
    {
        const Config keep = g_cfg;
        g_cfg = Config(); ConfigSave();
        std::string ini = Slurp(g_baseDir + "config.ini");
        ConfigData d0, d1;
        ConfigCurrent(d0);
        int named = 0;
        for (size_t p = 0; p < ini.size();) {
            size_t e = std::min(ini.find('\n', p), ini.size()), q = ini.find('=', p);
            std::string key = q < e ? ini.substr(p, q - p) : "";
            p = e + 1;
            for (const char* v : {"0", "1", "0.7", "60"}) {
                g_cfg = Config();
                if (!ConfigSetByName(key, v)) continue;
                ConfigCurrent(d1);
                for (auto& d : ConfigCompare(d0, d1)) {
                    ++named;
                    size_t c = d.label.find(": ");
                    std::string rest = c == std::string::npos ? d.label : d.label.substr(c + 2);
                    bool technical = d.label.find('_') != std::string::npos || (rest[0] >= 'a' && rest[0] <= 'z');
                    if (technical) printf("  no name: %s\n", d.key.c_str());
                    CHECK(!technical);
                }
            }
        }
        CHECK(named > 200);
        g_cfg = keep; ConfigSave();
    }
    // ---- key binds: kept over configs, themes and resets; keys that cannot be bound are dropped
    {
        const Config keep = g_cfg;
        std::vector<std::string> names;
        for (int k = 0; k < 256; ++k) if (KeyBindable(k)) names.push_back(KeyName(k));
        std::sort(names.begin(), names.end());
        CHECK(names.size() > 150 && std::unique(names.begin(), names.end()) == names.end());
        for (int k : {0, VK_LBUTTON, VK_RBUTTON, VK_ESCAPE, VK_LWIN, VK_SHIFT, 255, 300, -1}) CHECK(!KeyBindable(k));
        for (int i = 0; i < BA_Count; ++i) { CHECK(kBinds[i].key && kBinds[i].name && (kBinds[i].flag != nullptr) == ((i >= BA_God && i < BA_Rewind) || i == BA_Guide || i == BA_Crosshair || i == BA_Navi || i == BA_Helper || i == BA_FoeWays || i == BA_Ghost)); CHECK(ConfigSetByName(kBinds[i].key, std::to_string(VK_F1 + i))); CHECK(g_cfg.binds[i] == VK_F1 + i); }
        ConfigSave(); std::fill(std::begin(g_cfg.binds), std::end(g_cfg.binds), 0); ConfigLoad();
        for (int i = 0; i < BA_Count; ++i) CHECK(g_cfg.binds[i] == VK_F1 + i);
        std::string js = ConfigToJson("");
        CHECK(js.find("bind_") == std::string::npos && ConfigFromJson(js, nullptr, &err) && g_cfg.binds[0] == VK_F1);
        ThemeApplyBuiltin(1); CHECK(ThemeUndo() && g_cfg.binds[0] == VK_F1);
        ConfigResetAll(); CHECK(g_cfg.binds[0] == VK_F1);
        CHECK(WriteFileUtf8(g_baseDir + "config.ini", "settings_version=" + std::to_string(ZEN_SETTINGS) + "\nbind_restart=1\nbind_god=27\nbind_fly=9999\nbind_hud=117\ntab=8\n"));
        g_cfg = Config(); ConfigLoad();
        CHECK(g_cfg.binds[BA_Restart] == 0 && g_cfg.binds[BA_God] == 0 && KeyBindable(g_cfg.binds[BA_Fly]) == (g_cfg.binds[BA_Fly] != 0) && g_cfg.binds[BA_Hud] == VK_F6 && g_cfg.tab == 8);
        g_cfg = keep; ConfigSave();
    }
    // ---- item categories: names of the objects in the game's level
    {
        const std::pair<const char*, int> items[] = {{"Car Key", IT_Key}, {"MasterKey", IT_Key}, {"PadlockCode", IT_Key}, {"ElectricCoilKey", IT_Key}, {"Hammer", IT_Tool}, {"CuttingPliers", IT_Tool},
            {"Wheel Crank", IT_Tool}, {"RemoteControl", IT_Tool}, {"ElectricBaton", IT_Weapon}, {"Car Battery", IT_Part}, {"SparkPlug", IT_Part}, {"Red Cogwheel", IT_Part}, {"StabilizerFuse", IT_Part},
            {"Book", IT_Other}, {"SpiderMeat", IT_Other}, {"Watermelon", IT_Other}, {"", IT_Other}};
        for (auto& [n, c] : items) { if (ItemCategory(n) != c) printf("  %s -> %d\n", n, ItemCategory(n)); CHECK(ItemCategory(n) == c); }
    }

    printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad ? 1 : 0;
}
