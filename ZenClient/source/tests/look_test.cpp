// ZenClient - tests of the launcher's look: the file, own looks, steps back, ready and random looks. No window.
//   look_test <empty work folder>
#define wWinMain RealMain
#include "../launcher/launcher.cpp"
#undef wWinMain
static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAIL %d  %s\n", __LINE__, #x); } } while (0)
static bool Sane() {
    for (auto& k : kLook) {
        if (k.type == 'i' && (*(int*)k.ptr < k.lo || *(int*)k.ptr > k.hi)) { printf("  %s\n", k.key); return false; }
        if (k.type == 'f' && !(*(float*)k.ptr >= k.lo && *(float*)k.ptr <= k.hi)) { printf("  %s\n", k.key); return false; }
        if (k.type == 'c') for (int i = 0; i < 3; ++i) if (!(((float*)k.ptr)[i] >= 0 && ((float*)k.ptr)[i] <= 1)) { printf("  %s\n", k.key); return false; }
    }
    return true;
}
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    g_dir = Wide(argv[1]) + L"\\";
    CreateDirectoryW((g_dir + L"ZenClient").c_str(), nullptr);
    const std::wstring file = g_dir + L"ZenClient\\launcher_ui.ini";
    CHECK(Sane());                                   // the standard values are inside their limits
    for (size_t i = 0; i < std::size(kLook); ++i) for (size_t j = 0; j < i; ++j) CHECK(strcmp(kLook[i].key, kLook[j].key) != 0 && kLook[i].ptr != kLook[j].ptr);
    const std::string standard = LookText(true);
    // a file of 3.0.2 - 3.0.6
    WriteText(file, "background=1\ncolor1=0.070 0.110 0.190\ncolor2=0.220 0.320 0.450\nlight=1.000\nimage=\nimage_dim=0.400\nparticles=2\nown_accent=1\naccent=0.720 0.900 1.000\ndensity=0.350\nradius=24.000\ntitle1=Мой\nplay=Вперёд\r\n");
    LoadLook();
    CHECK(g_look.bg == 1 && g_look.particles == 2 && g_look.radius == 24 && g_look.title1 == "Мой" && g_look.play == "Вперёд" && g_look.btnH == 76 && g_look.winW == 900 && g_accent[1] == 0.9f);
    CHECK(g_lookBack.empty());
    const std::string mine = LookText(true);
    // every ready look survives writing and reading; texts and the window stay
    g_look.winW = 1000; g_look.note = "Записка = 1";
    for (int i = 0; i < IM_ARRAYSIZE(kStyles); ++i) {
        ApplyStyle(i); CHECK(Sane() && g_look.title1 == "Мой" && g_look.winW == 1000 && g_look.note == "Записка = 1");
        std::string t = LookText(true); g_look = Look(); CHECK(ReadLook(t) == (int)std::size(kLook)); CHECK(LookText(true) == t);
    }
    for (int i = 0; i < 3000; ++i) { RandomLook(); CHECK(Sane()); }
    // steps back
    g_look = Look(); ReadLook(mine); g_lookSaved = mine; g_lookBack.clear();
    for (int i = 1; i <= 5; ++i) { g_look.radius = (float)i; LookChanged(); SaveLook(); }
    SaveLook(); CHECK(g_lookBack.size() == 5);        // nothing new: no step
    LookUndo(); CHECK(g_look.radius == 4); g_look.radius = 20; LookChanged(); LookUndo(); CHECK(g_look.radius == 4);     // an unsaved change is a step too
    for (int i = 0; i < 9; ++i) LookUndo();
    CHECK(LookText(true) == mine); std::string t; CHECK(ReadText(file, t) && t == mine);
    // own looks
    g_look.image = "C:\\pic.png"; ApplyStyle(6); const std::string six = LookText(true);
    CHECK(!Exists(SlotPath(2)) && SaveSlot(2) && Exists(SlotPath(2)));
    ApplyStyle(0); CHECK(ReadText(SlotPath(2), t) && TakeLook(t) && LookText(true) == six);
    // the clipboard: without the path of the picture, the own one stays
    t = std::string(kClipHead) + "\n" + LookText(false); CHECK(t.find("pic.png") == std::string::npos); ApplyStyle(1); CHECK(TakeLook(t) && LookText(true) == six);
    for (const char* bad : {"", "hello", "a=b\nc=d", "=", "\n\n\n", "background"}) CHECK(!TakeLook(bad) && LookText(true) == six);
    // damaged values never leave the limits
    srand(7);
    for (int i = 0; i < 4000; ++i) {
        std::string x = standard;
        for (int k = 0; k < 12; ++k) { size_t p = rand() % x.size(); if (rand() % 3) x[p] = "-9e.=\n\r nainf\xD0\x00"[rand() % 17]; else x.erase(p, rand() % 9); }
        ReadLook(x); CHECK(Sane());
    }
    ReadLook("radius=nan\ndensity=inf\nblur=-inf\nwindow_w=99999\nwindow_h=-5\nfont=77\nicon=-3\n"); CHECK(Sane() && g_look.winW == 1280 && g_look.winH == 500 && g_look.font == 7 && g_look.icon == 0);
    printf("launcher look: %d checks, %d failed\n", g_all, g_bad);
    fflush(stdout);
    ExitProcess(g_bad != 0);
}