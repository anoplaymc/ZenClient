// Tests of ZenMap packages.   maps_test <empty work folder> <good.zenmap> <unpacked map folder>
#include "maps.hpp"
#include "state.hpp"
#include "log.hpp"
#include <windows.h>
#include <objbase.h>
#include <cstdio>

static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAIL %s:%d  %s   err=%s\n", __FILE__, __LINE__, #x, err.c_str()); } } while (0)
static std::vector<std::string> g_toasts;
void Toast(const std::string& t, int, int) { g_toasts.push_back(t); }

static std::string Slurp(const std::string& p) { std::string s; ReadFileU8(p, s); return s; }
static void Dir(const std::string& p) { CreateDirectoryW(WidePath(p).c_str(), nullptr); }
static bool Has(const std::string& p) { return GetFileAttributesW(WidePath(p).c_str()) != INVALID_FILE_ATTRIBUTES; }

static std::string Raw(const std::string& p) {
    std::string o; char b[4096]; size_t n;
    FILE* f = _wfopen(WidePath(p).c_str(), L"rb");
    while (f && (n = fread(b, 1, sizeof b, f)) > 0) o.append(b, n);
    if (f) fclose(f);
    return o;
}
// A map folder with one layout file.
static void Make(const std::string& dir, const std::string& id, const std::string& layout, const std::string& extra = "", const std::string& version = "1.0") {
    Dir(dir); Dir(dir + "\\assets");
    WriteFileUtf8(dir + "\\assets\\layout.json", layout);
    WriteFileUtf8(dir + "\\manifest.json", "{\"zenmap\":1,\"id\":\"" + id + "\",\"name\":\"" + id + "\",\"version\":\"" + version + "\"" + extra +
                  ",\"files\":{\"assets/layout.json\":\"" + MapSha256(layout) + "\"}}");
}
static const MapInfo* Find(const std::vector<MapInfo>& v, const std::string& id) { for (auto& m : v) if (m.id == id) return &m; return nullptr; }

int main(int argc, char** argv) {
    if (argc < 4) return 2;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::string root = argv[1], err, id;
    Dir(root + "\\ZenClient"); Dir(root + "\\Game_Data");
    // the pretended game is the build the sample map was made for
    MapInfo sample;
    CHECK(MapParseManifest(Slurp(std::string(argv[3]) + "\\manifest.json"), sample, &err) && sample.builds.size() == 1);
    std::string guid = sample.builds.empty() ? "abcdef0123" : sample.builds[0], upper = guid;
    for (char& c : upper) c = (char)toupper((unsigned char)c);
    WriteFileUtf8(root + "\\Game_Data\\boot.config", "a=1\nbuild-guid=" + upper + "\nb=2\n");
    g_baseDir = root + "\\ZenClient\\";
    zlog::Init(g_baseDir + "test.log");
    CHECK(MapsGameBuild() == guid);
    CHECK(MapSha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(MapScan(true).empty());

    // ---- archive made by New-ZenMap.ps1
    CHECK(MapInstall(argv[2], &id, &err));
    auto l = MapScan(true);
    CHECK(l.size() == 1 && l[0].status == MapStatus::Ok && l[0].previewRgba && l[0].previewW > 100);
    if (!l.empty()) printf("map: %s, %s, %d files, %llu bytes, preview %dx%d, %s\n", l[0].id.c_str(), l[0].author.c_str(), (int)l[0].files.size(), (unsigned long long)l[0].bytes, l[0].previewW, l[0].previewH, l[0].problem.c_str());
    MapLayout lay;
    CHECK(MapLoadLayout(id, lay, &err) && lay.objects.size() > 10 && lay.hasSpawn && lay.fromPlayer);
    CHECK(MapInstall(std::string(argv[3]) + "\\manifest.json", &id, &err));   // same map, from a folder, over the old one
    CHECK(MapScan(false).size() == 1);

    // ---- tampered resource
    std::string lp = MapsFolder() + id + "\\assets\\layout.json", good = Slurp(lp);
    WriteFileUtf8(lp, good + " ");
    l = MapScan(false);
    CHECK(l.size() == 1 && l[0].status == MapStatus::Corrupt && !MapLoadLayout(id, lay, &err));
    WriteFileUtf8(lp, good);
    CHECK(MapLoadLayout(id, lay, &err));

    // ---- damaged archives: every prefix and many flipped bytes must fail cleanly or install the intact map
    std::string zip = Raw(argv[2]), t = root + "\\t.zenmap";
    int installed = 0;
    for (size_t n = 0; n < zip.size(); n += zip.size() / 60 + 1) { WriteFileUtf8(t, zip.substr(0, n)); if (MapInstall(t, nullptr, &err)) ++installed; }
    CHECK(installed == 0);
    unsigned seed = 7; int same = 0;
    for (int i = 0; i < 250; ++i) {
        std::string z = zip;
        for (int k = 0; k < 3; ++k) { seed = seed * 1103515245 + 12345; z[(seed >> 8) % z.size()] ^= (char)(1 << (seed >> 28 & 7)); }
        WriteFileUtf8(t, z);
        if (MapInstall(t, nullptr, &err)) ++same;
    }
    printf("flipped archives: %d of 250 still valid (changes outside of checked data)\n", same);
    l = MapScan(false);
    CHECK(l.size() >= 1 && Find(l, id) && Find(l, id)->status == MapStatus::Ok);

    // ---- hostile manifests
    MapInfo m;
    std::string h(64, 'a');
    auto man = [&](const std::string& id2, const std::string& path) { MapInfo x; err.clear(); return MapParseManifest("{\"zenmap\":1,\"id\":\"" + id2 + "\",\"name\":\"n\",\"version\":\"1\",\"files\":{\"assets/layout.json\":\"" + h + "\",\"" + path + "\":\"" + h + "\"}}", x, &err); };
    CHECK(man("ok-1", "metadata/info.txt"));
    for (const char* p : {"../evil.json", "a/../../evil.json", "/abs.json", "C:/x.json", "a\\\\b.json", "x.dll", "x.exe", "noext", "a//b.json", "con.json", "a/nul.txt", "manifest.json", ".hidden.json", "a./b.json"}) CHECK(!man("ok-1", p));
    for (const char* p : {"..", "A", "a", "con", "com1", "a/b", "a b", "я", ""}) CHECK(!man(p, "x.txt"));
    CHECK(!MapParseManifest("{\"zenmap\":2,\"id\":\"aa\"}", m, &err) && !MapParseManifest("[]", m, &err) && !MapParseManifest("", m, &err));

    // ---- layouts
    MapLayout x;
    CHECK(!MapParseLayout("{}", x, &err) && !MapParseLayout("{\"objects\":[{\"shape\":\"box\"}]}", x, &err) && !MapParseLayout("{\"objects\":[{\"shape\":\"star\",\"pos\":[0,0,0]}]}", x, &err));
    CHECK(!MapParseLayout("{\"objects\":[1]}", x, &err) && !MapParseLayout("{\"clones\":[{\"pos\":[0,0,0]}]}", x, &err));
    x = MapLayout{};
    CHECK(MapParseLayout("{\"objects\":[{\"shape\":\"box\",\"pos\":[1e300,-1e300,0],\"size\":[1,2]}],\"environment\":{\"fog\":true,\"fogStart\":50,\"fogEnd\":1}}", x, &err));
    CHECK(x.objects[0].pose.pos[0] == 5000.f && !x.objects[0].pose.hasScale && x.fogEnd > x.fogStart);

    // ---- compatibility and dependencies
    const std::string lay1 = "{\"hide\":[\"Door\"]}";
    Make(root + "\\s1", "m-any", lay1);
    Make(root + "\\s2", "m-other", lay1, ",\"game\":{\"builds\":[\"ffff\"]}");
    Make(root + "\\s3", "m-this", lay1, ",\"game\":{\"builds\":[\"" + upper + "\"]}");
    Make(root + "\\s4", "m-dep", lay1, ",\"dependencies\":[{\"id\":\"m-any\",\"version\":\"1.10\"}]");
    Make(root + "\\s5", "m-chain", lay1, ",\"dependencies\":[{\"id\":\"m-dep\",\"version\":\"1.0\"}]");
    for (const char* s : {"s1", "s2", "s3", "s4", "s5"}) CHECK(MapInstall(root + "\\" + s + "\\manifest.json", nullptr, &err));
    l = MapScan(false);
    CHECK(Find(l, "m-any")->status == MapStatus::Ok && Find(l, "m-other")->status == MapStatus::Incompatible && Find(l, "m-this")->status == MapStatus::Ok);
    CHECK(Find(l, "m-dep")->status == MapStatus::MissingDeps && Find(l, "m-chain")->status == MapStatus::MissingDeps);
    Make(root + "\\s1", "m-any", lay1, "", "1.10");
    CHECK(MapInstall(root + "\\s1\\manifest.json", nullptr, &err));
    l = MapScan(false);
    CHECK(Find(l, "m-dep")->status == MapStatus::Ok && Find(l, "m-chain")->status == MapStatus::Ok);

    // ---- removal stays inside the maps folder
    WriteFileUtf8(root + "\\ZenClient\\keep.txt", "x");
    CHECK(!MapDelete("..", &err) && !MapDelete("", &err) && !MapDelete("a\\..\\..", &err) && !MapDelete("none", &err));
    CHECK(MapDelete("m-any", &err) && !Has(MapsFolder() + "m-any") && Has(root + "\\ZenClient\\keep.txt"));

    // ---- worker thread
    MapsImport(root + "\\s1\\manifest.json"); MapsImport(root + "\\nothing.zenmap"); MapsRemove("m-chain");
    for (int i = 0; i < 400 && MapsBusy(); ++i) Sleep(10);
    CHECK(!MapsBusy() && g_toasts.size() == 3 && Find(*MapsGet(), "m-any") && !Find(*MapsGet(), "m-chain"));

    // no temporary folders are left behind
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(WidePath(MapsFolder() + ".*-*").c_str(), &fd);
    CHECK(f == INVALID_HANDLE_VALUE);
    printf("%d checks, %d failed\n", g_all, g_bad);
    return g_bad ? 1 : 0;
}
