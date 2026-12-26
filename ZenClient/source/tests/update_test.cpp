// ZenClient - tests of the updater. No network: the "server" is a table in memory.
//   update_test <empty work folder>   (used as the game folder)
#include "state.hpp"
#include "update.hpp"
#include "version.hpp"
#include "log.hpp"
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <map>

static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAIL %d  %s\n", __LINE__, #x); } } while (0)
void Toast(const std::string&, int, int) {}

static std::map<std::string, std::string> g_server;
static const std::string kNew = "..ZenClient 9.0 starting..";
static int g_code = 0;
static std::string g_ref = ZEN_BRANCH;
static const std::string kRaw = "https://raw.githubusercontent.com/" ZEN_REPO "/";
static std::atomic<int> g_requests{0};
static std::string Slurp(const std::string& p) { std::string s; ReadFileU8(p, s); return s; }
static bool Has(const std::string& p) { return GetFileAttributesW(WidePath(p).c_str()) != INVALID_FILE_ATTRIBUTES; }
static UpInfo Wait() { for (int i = 0; i < 1000; ++i) { UpInfo u = UpdateGet(); if (u.state != UpState::Checking && u.state != UpState::Downloading) return u; Sleep(5); } return UpdateGet(); }

static std::string Entry(const std::string& path, const std::string& data) {
    return "{\"path\":\"" + path + "\",\"size\":" + std::to_string(data.size()) + ",\"sha256\":\"" + Sha256Hex(data) + "\"}";
}
static void Publish(const std::string& ver, const std::string& min, const std::map<std::string, std::string>& files) {
    std::string l;
    g_server.clear();
    for (auto& [p, d] : files) {
        l += (l.empty() ? "" : ",") + Entry(p, d);
        g_server[kRaw + g_ref + "/" + p] = d;
    }
    g_server[kRaw + g_ref + "/update.json"] = "{\"version\":\"" + ver + "\",\"min_version\":\"" + min + "\",\"notes\":\"Новое\",\"files\":[" + l + "]}";
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    SetConsoleOutputCP(CP_UTF8);
    // one mode = one launch of the game: the updater keeps its state until the process ends
    std::string game = std::string(argv[1]) + "\\", mode = argc > 2 ? argv[2] : "basic", err;
    g_baseDir = game + (mode == "moved" ? "Мой клиент\\" : "ZenClient\\");
    CreateDirectoryW(WidePath(game).c_str(), nullptr);
    CreateDirectoryW(WidePath(g_baseDir).c_str(), nullptr);
    g_updateFetch = [](const std::string& url, uint64_t limit, const std::function<void(uint64_t)>& got, std::string& out, int& status) {
        ++g_requests;
        status = g_code;
        if (!g_code) return false;
        auto it = g_server.find(url);
        if (it == g_server.end()) { status = 404; return false; }
        out = it->second; status = 200;
        if (out.size() > limit) return false;
        if (got) got(out.size());
        return true;
    };
    std::string dll = g_baseDir + "ZenClient.dll", exe = game + "ZenClient.exe", ini = g_baseDir + "config.ini";
    auto reset = [&] { WriteFileUtf8(dll, "old dll"); WriteFileUtf8(exe, "old exe"); WriteFileUtf8(ini, "god=1\n"); };
    const std::map<std::string, std::string> good = {{"ZenClient/ZenClient.dll", kNew}, {"ZenClient.exe", "new exe!"}};

    if (mode == "basic") {
        CHECK(VersionCompare("1.2", "1.10") < 0); CHECK(VersionCompare("1.2", "1.2.0") == 0); CHECK(VersionCompare("2", "1.9.9") > 0); CHECK(VersionCompare("1.2.1", "1.2") > 0);
        CHECK(Sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        UpManifest m;
        std::string f = Entry("ZenClient.exe", "x");
        CHECK(UpdateParse("\xEF\xBB\xBF{\"version\":\"1.3\",\"files\":[" + f + "]}", m, &err) && m.minVersion == "0" && m.files.size() == 1);
        const std::string bad[] = {"", "[]", "{", "{\"version\":\"1.3\"}", "{\"version\":\"1.3\",\"files\":[]}", "{\"version\":\"1.3b\",\"files\":[" + f + "]}", "{\"version\":\"../1\",\"files\":[" + f + "]}",
            "{\"version\":\"1.3\",\"min_version\":\"1.4\",\"files\":[" + f + "]}", "{\"version\":\"1.3\",\"files\":[" + f + "," + f + "]}", "{\"version\":\"1.3\",\"files\":[5]}",
            "{\"version\":\"1.3\",\"files\":[" + Entry("ZenClient/config.ini", "x") + "]}", "{\"version\":\"1.3\",\"files\":[" + Entry("../evil.exe", "x") + "]}",
            "{\"version\":\"1.3\",\"files\":[" + Entry("Granny Legacy.exe", "x") + "]}", "{\"version\":\"1.3\",\"files\":[" + Entry("ZenClient\\\\ZenClient.dll", "x") + "]}",
            "{\"version\":\"1.3\",\"files\":[{\"path\":\"ZenClient.exe\",\"size\":1,\"sha256\":\"00\"}]}", "{\"version\":\"1.3\",\"files\":[{\"path\":\"ZenClient.exe\",\"size\":99999999999,\"sha256\":\"" + Sha256Hex("x") + "\"}]}"};
        for (auto& b : bad) { err.clear(); bool ok = UpdateParse(b, m, &err); if (ok) printf("  accepted: %s\n", b.c_str()); CHECK(!ok && !err.empty()); }

        // no connection, no update.json yet, same or older version: nothing is touched
        reset();
        UpdateStart(); CHECK(Wait().state == UpState::Failed && !UpdateGet().found);
        g_code = 200; UpdateCheck(); CHECK(Wait().state == UpState::Failed && !UpdateGet().found);
        Publish(ZEN_VERSION, "0", good); UpdateCheck(); CHECK(Wait().state == UpState::Latest);
        Publish("1.0", "0", good); UpdateCheck(); CHECK(Wait().state == UpState::Latest);
        UpdateInstall(); Sleep(30); CHECK(UpdateGet().state == UpState::Latest);          // nothing to install
        CHECK(Slurp(dll) == "old dll" && Slurp(exe) == "old exe");

        // optional: found, but waits for the button
        Publish("9.0", "1.0", good); UpdateCheck();
        UpInfo u = Wait();
        CHECK(u.state == UpState::Available && u.found && !u.required && u.version == "9.0" && u.notes == "Новое" && u.bytes == kNew.size() + 8);
        int rq = g_requests; Sleep(50); CHECK(g_requests == rq && Slurp(dll) == "old dll");

        // damaged, missing and oversized downloads change nothing
        std::string url = kRaw + g_ref + "/ZenClient/ZenClient.dll";
        g_server[url] = std::string(kNew.size(), 'x'); UpdateInstall(); u = Wait(); CHECK(u.state == UpState::Failed && u.found);
        g_server[url] = "new dll and more"; UpdateInstall(); CHECK(Wait().state == UpState::Failed);
        g_server.erase(url); UpdateInstall(); CHECK(Wait().state == UpState::Failed);
        g_code = 0; UpdateInstall(); CHECK(Wait().state == UpState::Failed); g_code = 200;
        CHECK(Slurp(dll) == "old dll" && Slurp(exe) == "old exe" && !Has(dll + ".old"));
        // a file that cannot be replaced: the other one is put back
        g_server[url] = kNew;
        HANDLE h = CreateFileW(WidePath(dll).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        UpdateInstall(); CHECK(Wait().state == UpState::Failed);
        CloseHandle(h);
        CHECK(Slurp(dll) == "old dll" && Slurp(exe) == "old exe");
        // retry works
        UpdateInstall(); CHECK(Wait().state == UpState::Ready);
        CHECK(Slurp(dll) == kNew && Slurp(exe) == "new exe!" && Slurp(ini) == "god=1\n");
        CHECK(Slurp(g_baseDir + "update\\installed.txt") == "9.0");
        rq = g_requests; UpdateCheck(); UpdateInstall(); Sleep(30); CHECK(g_requests == rq && UpdateGet().state == UpState::Ready);
        UpdateTidy(); CHECK(!Has(dll + ".old") && !Has(exe + ".old") && Slurp(dll) == kNew);
    } else if (mode == "required") {
        // a real library that is loaded, as ZenClient.dll is while the game runs
        reset();
        wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH);
        CHECK(CopyFileW((std::wstring(sys) + L"\\version.dll").c_str(), WidePath(dll).c_str(), FALSE));
        HMODULE mod = LoadLibraryW(WidePath(dll).c_str());
        CHECK(mod != nullptr); CHECK(!DeleteFileW(WidePath(dll).c_str()));
        g_code = 200; Publish("9.0", "9.0", good);
        UpdateStart();
        UpInfo u = Wait();                                   // installs without any button
        CHECK(u.state == UpState::Ready && u.required && u.found);
        CHECK(Slurp(dll) == kNew && Slurp(exe) == "new exe!" && Has(dll + ".old"));
        UpdateTidy(); CHECK(Has(dll + ".old"));              // still loaded
        FreeLibrary(mod); UpdateTidy(); CHECK(!Has(dll + ".old"));
    } else if (mode == "commit") {
        // the branch still serves the old DLL from the cache, the commit has the right one
        reset(); g_code = 200;
        g_ref = "0123456789abcdef0123456789abcdef01234567"; Publish("9.0", "9.0", good);
        g_server[kRaw + ZEN_BRANCH "/ZenClient/ZenClient.dll"] = "cached dll";
        g_server["https://api.github.com/repos/" ZEN_REPO "/commits/" ZEN_BRANCH] = g_ref;
        UpdateStart(); UpInfo u = Wait(); CHECK(u.state == UpState::Ready && Slurp(dll) == kNew);
    } else if (mode == "stale") {
        // update.json was raised to 9.0, the DLL was not rebuilt: must not be reported as installed, nor block the game
        reset(); g_code = 200;
        Publish("9.0", "9.0", {{"ZenClient/ZenClient.dll", "old dll"}, {"ZenClient.exe", "old exe"}});
        UpdateStart(); UpInfo u = Wait(); CHECK(u.state == UpState::Failed && u.found && !u.required);
        Publish("9.0", "9.0", {{"ZenClient/ZenClient.dll", "ZenClient 8.0 starting"}, {"ZenClient.exe", "new exe!"}});
        UpdateCheck(); u = Wait(); CHECK(u.state == UpState::Failed && !u.required);
        CHECK(Slurp(dll) == "old dll" && Slurp(exe) == "old exe" && !Has(g_baseDir + "update\\installed.txt"));
        Publish("9.0", "9.0", good); UpdateCheck(); CHECK(Wait().state == UpState::Ready); CHECK(Slurp(dll) == kNew);
    } else if (mode == "moved") {
        // the client folder has another name and there is no launcher above it
        WriteFileUtf8(dll, "old dll"); g_code = 200; Publish("9.0", "9.0", good);
        UpdateStart(); CHECK(Wait().state == UpState::Ready);
        CHECK(Slurp(dll) == kNew); CHECK(!Has(exe) && !Has(game + "ZenClient"));
    } else if (mode == "skipped") {
        // 1.3 was required, 9.0 is optional: older clients still must update
        reset(); g_code = 200; Publish("9.0", "8.0", good);
        UpdateStart(); UpInfo u = Wait(); CHECK(u.state == UpState::Ready && u.required);
    } else if (mode == "loop") {
        // the update was installed but contains an old client: no endless forced update
        reset(); CreateDirectoryW(WidePath(g_baseDir + "update").c_str(), nullptr); WriteFileUtf8(g_baseDir + "update\\installed.txt", "9.0");
        g_code = 200; Publish("9.0", "9.0", good);
        UpdateStart(); UpInfo u = Wait(); CHECK(u.state == UpState::Available && !u.required);
    } else if (mode == "manifest" && argc > 3) {
        // the folder made by New-Update.ps1
        std::string dir = std::string(argv[3]) + "\\";
        UpManifest m;
        CHECK(UpdateParse(Slurp(dir + "update.json"), m, &err)); CHECK(m.version == ZEN_VERSION && m.files.size() == 2);
        for (auto& f : m.files) { std::string d = Slurp(dir + f.path); CHECK(d.size() == f.size && Sha256Hex(d) == f.sha256); }
        printf("min_version %s, notes %s\n", m.minVersion.c_str(), m.notes.c_str());
    }
    printf("update %s: %d checks, %d failed\n", mode.c_str(), g_all, g_bad);
    fflush(stdout);
    ExitProcess(g_bad != 0);
}
