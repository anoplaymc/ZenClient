// ZenClient - tests of the launcher's updater. No network: the "server" is a table in memory.
//   update_test <empty work folder> [archive of the repository made by GitHub]
#include "../launcher/update.hpp"
#include "../src/version.hpp"
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <map>
#include <vector>

static int g_bad = 0, g_all = 0;
#define CHECK(x) do { ++g_all; if (!(x)) { ++g_bad; printf("FAIL %d  %s\n", __LINE__, #x); } } while (0)
using Files = std::map<std::string, std::string>;

static std::wstring W(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n); return w; }
static std::string U(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr); return s; }
static std::string Slurp(const std::wstring& p) { std::string s; if (FILE* f = _wfopen(p.c_str(), L"rb")) { char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); } return s; }
static bool Has(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static void Put(const std::wstring& dir, const Files& files) {
    for (auto& [n, d] : files) {
        std::wstring p = dir + W(n);
        for (size_t i = dir.size(); (i = p.find(L'\\', i)) != std::wstring::npos; ++i) CreateDirectoryW(p.substr(0, i).c_str(), nullptr);
        if (FILE* f = _wfopen(p.c_str(), L"wb")) { fwrite(d.data(), 1, d.size(), f); fclose(f); }
    }
}
// every file and folder below dir; the launcher's log is not compared
static Files Snap(const std::wstring& dir, const std::wstring& rel = L"") {
    Files r;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + rel + L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L".." || n == L"launcher.log") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { r[U(rel + n) + "\\"] = ""; r.merge(Snap(dir, rel + n + L"\\")); }
        else r[U(rel + n)] = Slurp(dir + rel + n);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return r;
}
static std::string MakeZip(const Files& files) {     // stored, one top folder as GitHub does
    std::string z, cd;
    auto p16 = [](std::string& s, uint32_t v) { s += (char)v; s += (char)(v >> 8); };
    auto p32 = [&](std::string& s, uint32_t v) { p16(s, v & 0xFFFF); p16(s, v >> 16); };
    for (auto& [n0, d] : files) {
        std::string n = "ZenClient-main/" + n0;
        uint32_t at = (uint32_t)z.size(), crc = upd::Crc32(d);
        auto common = [&](std::string& s) { p16(s, 20); p16(s, 0x800); p16(s, 0); p32(s, 0); p32(s, crc); p32(s, (uint32_t)d.size()); p32(s, (uint32_t)d.size()); p16(s, (uint32_t)n.size()); p16(s, 0); };
        p32(z, 0x04034b50); common(z); z += n + d;
        p32(cd, 0x02014b50); p16(cd, 20); common(cd); p16(cd, 0); p16(cd, 0); p16(cd, 0); p32(cd, 0); p32(cd, at); cd += n;
    }
    uint32_t at = (uint32_t)z.size(), len = (uint32_t)cd.size();
    z += cd; p32(z, 0x06054b50); p16(z, 0); p16(z, 0); p16(z, (uint32_t)files.size()); p16(z, (uint32_t)files.size()); p32(z, len); p32(z, at); p16(z, 0);
    return z;
}

// the game folder before the update
static const Files kOld = {{"Granny Legacy.exe", "game"}, {"UnityPlayer.dll", "unity"}, {"Granny Legacy_Data\\level0", "level"}, {"my notes.txt", "mine"},
    {".gitignore", "old"}, {"README.md", "old"}, {"ZenClient.bat", "old"}, {"ZenClient.exe", "MZ old exe"},
    {"ZenClient\\ZenClient.dll", "MZ old dll"}, {"ZenClient\\fonts\\a.ttf", "old font"}, {"ZenClient\\maps\\x\\layout.json", "junk"}, {"ZenClient\\zen.log", "log"},
    {"ZenClient\\config.ini", "god=1"}, {"ZenClient\\launcher_ui.ini", "radius=4"}, {"ZenClient\\unlock_backup.ini", "mine"}, {"ZenClient\\configs\\Мой.json", "cfg"}, {"ZenClient\\themes\\Моя.json", "theme"}};
// the repository, with the author's personal files
static const Files kRepo = {{".gitignore", "new"}, {"README.md", "new"}, {"ZenClient.bat", "new"}, {"ZenClient.exe", "MZ new exe"}, {"update.json", "{\"version\":\"9.0\",\"min_version\":\"1.0\",\"notes\":\"Новое\"}"},
    {"ZenClient/ZenClient.dll", "MZ new dll"}, {"ZenClient/fonts/b.ttf", "new font"}, {"ZenClient/source/src/ui.cpp", "code"}, {"ZenClient/zen.log", "author"},
    {"ZenClient/config.ini", "author"}, {"ZenClient/unlock_backup.ini", "author"}, {"ZenClient/configs/author.json", "author"}, {"docs/help.txt", "help"}};
static const Files kResult = {{"Granny Legacy.exe", "game"}, {"UnityPlayer.dll", "unity"}, {"Granny Legacy_Data\\", ""}, {"Granny Legacy_Data\\level0", "level"}, {"my notes.txt", "mine"},
    {".gitignore", "new"}, {"README.md", "new"}, {"ZenClient.bat", "new"}, {"ZenClient.exe", "MZ new exe"}, {"update.json", kRepo.at("update.json")}, {"docs\\", ""}, {"docs\\help.txt", "help"},
    {"ZenClient\\", ""}, {"ZenClient\\ZenClient.dll", "MZ new dll"}, {"ZenClient\\fonts\\", ""}, {"ZenClient\\fonts\\b.ttf", "new font"}, {"ZenClient\\source\\", ""}, {"ZenClient\\source\\src\\", ""}, {"ZenClient\\source\\src\\ui.cpp", "code"},
    {"ZenClient\\config.ini", "god=1"}, {"ZenClient\\launcher_ui.ini", "radius=4"}, {"ZenClient\\unlock_backup.ini", "mine"}, {"ZenClient\\configs\\", ""}, {"ZenClient\\configs\\Мой.json", "cfg"}, {"ZenClient\\themes\\", ""}, {"ZenClient\\themes\\Моя.json", "theme"}};
static Files NoWork(Files f) { for (auto it = f.begin(); it != f.end();) it = it->first.rfind("ZenClient.update", 0) == 0 ? f.erase(it) : std::next(it); return f; }

static Files g_server;
static std::atomic<int> g_code{0};
static upd::Info Wait() { for (int i = 0; i < 2000; ++i) { auto u = upd::Get(); if (u.state != upd::State::Checking && !(upd::Busy() && u.state != upd::State::Restart)) return u; Sleep(5); } return upd::Get(); }

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    SetConsoleOutputCP(CP_UTF8);
    std::wstring root = W(argv[1]) + L"\\";
    CreateDirectoryW(root.c_str(), nullptr);
    std::string err, v, m, n;
    int folder = 0;
    auto fresh = [&] { std::wstring d = root + L"Игра " + std::to_wstring(++folder) + L"\\"; CreateDirectoryW(d.c_str(), nullptr); Put(d, kOld); return d; };
    auto with = [](Files f, const std::string& k, const std::string& d) { f[k] = d; return f; };
    auto without = [](Files f, const std::string& k) { f.erase(k); return f; };

    CHECK(upd::VersionCompare("1.2", "1.10") < 0); CHECK(upd::VersionCompare("1.2", "1.2.0") == 0); CHECK(upd::VersionCompare("2", "1.9.9") > 0);
    CHECK(upd::ParseManifest("\xEF\xBB\xBF{\"version\":\"3\"}", v, m, n, &err) && v == "3" && m == "0" && n.empty());
    CHECK(upd::ParseManifest("{\"version\":\"2.0\",\"files\":[{\"path\":\"x\"}]}", v, m, n, &err));       // the format of 2.0
    for (const char* b : {"", "[]", "{", "{}", "{\"version\":\"1.3b\"}", "{\"version\":\"1\",\"min_version\":\"2\"}", "{\"version\":5}"}) CHECK(!upd::ParseManifest(b, v, m, n, &err));

    const std::string zip = MakeZip(kRepo);
    {   // the whole replacement
        std::wstring d = fresh();
        CHECK(upd::CurrentVersion(d) == ZEN_VERSION);
        CHECK(upd::InstallZip(d, zip, "2.0", &err)); CHECK(NoWork(Snap(d)) == kResult);
        CHECK(upd::CurrentVersion(d) == "9.0");      // not offered again even though this program is older
        CHECK(!upd::InstallZip(d, zip, "9.0", &err));
        CHECK(Slurp(d + L"ZenClient.update\\old\\ZenClient.exe") == "MZ old exe");
    }
    {   // not a game folder: nothing may be deleted there
        std::wstring d = fresh(); DeleteFileW((d + L"Granny Legacy.exe").c_str()); Files s = Snap(d);
        CHECK(!upd::InstallZip(d, zip, "2.0", &err) && Snap(d) == s);
    }
    {   // broken repositories and archives change nothing
        std::wstring d = fresh(); Files s = Snap(d);
        std::string cut = zip.substr(0, zip.size() / 2), flip = zip; flip[zip.find("MZ new dll") + 4] ^= 1;
        const std::string bad[] = {"", "not a zip, just a long enough text", cut, flip, MakeZip(without(kRepo, "update.json")), MakeZip(without(kRepo, "ZenClient.exe")), MakeZip(without(kRepo, "ZenClient/ZenClient.dll")),
            MakeZip(with(kRepo, "ZenClient/ZenClient.dll", "")), MakeZip(with(kRepo, "../evil.exe", "x")), MakeZip(with(kRepo, "ZenClient/../../evil.exe", "x")), MakeZip(with(kRepo, "a\\b", "x")), MakeZip(with(kRepo, "C:/x", "x")),
            MakeZip(with(kRepo, "update.json", "{\"version\":\"2.0\"}"))};
        for (auto& b : bad) { err.clear(); CHECK(!upd::InstallZip(d, b, "2.0", &err) && !err.empty()); CHECK(Snap(d) == s); }
    }
    {   // a file that cannot be replaced: everything is put back
        std::wstring d = fresh(); Files s = Snap(d);
        HANDLE h = CreateFileW((d + L"ZenClient\\zen.log").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(!upd::InstallZip(d, zip, "2.0", &err)); printf("  %s\n", err.c_str());
        CloseHandle(h);
        CHECK(Snap(d) == s); CHECK(upd::InstallZip(d, zip, "2.0", &err) && NoWork(Snap(d)) == kResult);
    }
    {   // power cut after any number of moves: the next start restores the old client
        int cuts = 0;
        for (int i = 0; i < 100; ++i) {
            std::wstring d = fresh(); Files s = Snap(d);
            upd::g_cutAfter = i;
            bool done = upd::InstallZip(d, zip, "2.0", &err);
            upd::g_cutAfter = -1;
            if (done) break;
            ++cuts;
            CHECK(!upd::InstallZip(d, zip, "2.0", &err));     // not on top of an unfinished one
            upd::Recover(d); CHECK(Snap(d) == s);
        }
        CHECK(cuts > 15); printf("  %d cuts\n", cuts);
    }
    {   // the running launcher and a loaded DLL can be replaced
        std::wstring d = fresh();
        wchar_t me[MAX_PATH], sys[MAX_PATH]; GetModuleFileNameW(nullptr, me, MAX_PATH); GetSystemDirectoryW(sys, MAX_PATH);
        CopyFileW((std::wstring(sys) + L"\\ping.exe").c_str(), (d + L"ZenClient.exe").c_str(), FALSE);
        CopyFileW((std::wstring(sys) + L"\\version.dll").c_str(), (d + L"ZenClient\\ZenClient.dll").c_str(), FALSE);
        std::wstring cmd = L"ZenClient.exe -n 30 127.0.0.1";
        STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
        CHECK(CreateProcessW((d + L"ZenClient.exe").c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi));
        HMODULE mod = LoadLibraryW((d + L"ZenClient\\ZenClient.dll").c_str());
        CHECK(mod && !DeleteFileW((d + L"ZenClient.exe").c_str()));
        CHECK(upd::InstallZip(d, zip, "2.0", &err) && NoWork(Snap(d)) == kResult);
        TerminateProcess(pi.hProcess, 0); WaitForSingleObject(pi.hProcess, 5000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); if (mod) FreeLibrary(mod);
    }
    {   // the way the launcher uses it: check, install, tidy up
        std::wstring d = fresh();
        const std::string raw = "https://raw.githubusercontent.com/" ZEN_REPO "/", api = "https://api.github.com/repos/" ZEN_REPO "/commits/" ZEN_BRANCH, load = "https://codeload.github.com/" ZEN_REPO "/zip/", sha = "0123456789abcdef0123456789abcdef01234567";
        upd::g_fetch = [](const std::string& url, uint64_t limit, const std::function<void(uint64_t)>& got, std::string& out, int& status) {
            status = g_code;
            if (!g_code) return false;
            auto it = g_server.find(url);
            if (it == g_server.end()) { status = 404; return false; }
            out = it->second; status = 200;
            if (got) got(out.size());
            return out.size() <= limit;
        };
        auto check = [&] { upd::Start(d, 0); return Wait(); };
        auto u = check(); CHECK(u.state == upd::State::Failed && !u.found && !u.required);                  // no connection
        g_code = 200; u = check(); CHECK(u.state == upd::State::Failed && !u.found);                        // no update.json
        g_server[raw + ZEN_BRANCH "/update.json"] = "{\"version\":\"" ZEN_VERSION "\",\"min_version\":\"" ZEN_VERSION "\"}";
        u = check(); CHECK(u.state == upd::State::Latest && !u.required);
        upd::Install(); CHECK(upd::Get().state == upd::State::Latest);
        g_server[raw + ZEN_BRANCH "/update.json"] = "{\"version\":\"9.0\",\"min_version\":\"9.0\"}";
        u = check(); CHECK(u.state == upd::State::Available && u.required);                                   // required
        g_server[api] = sha; g_server[raw + sha + "/update.json"] = kRepo.at("update.json");                // the commit wins over the cached branch
        u = check(); CHECK(u.state == upd::State::Available && u.found && !u.required && u.version == "9.0" && u.notes == "Новое" && u.current == ZEN_VERSION);
        CHECK(NoWork(Snap(d)) == Snap(d) && Slurp(d + L"ZenClient.exe") == "MZ old exe");                   // waits for the button
        upd::Install(); u = Wait(); CHECK(u.state == upd::State::Failed && u.found);                        // the archive is missing
        g_server[load + sha] = zip; upd::Install(); u = Wait(); CHECK(u.state == upd::State::Restart); const Files done = with(kResult, "ZenClient\\launcher.ini", "channel=stable\ninstalled=stable\n"); CHECK(NoWork(Snap(d)) == done);
        upd::Info after; upd::Start(d, 0); after = Wait(); CHECK(after.state == upd::State::Latest && after.current == "9.0"); CHECK(Snap(d) == done);
        CHECK(Slurp(d + L"ZenClient\\launcher.log").find("updated from") != std::string::npos);
    }
    {   // channels
        const std::string sraw = "https://raw.githubusercontent.com/" ZEN_REPO "/" ZEN_BRANCH "/update.json", braw = "https://raw.githubusercontent.com/" ZEN_BETA_REPO "/" ZEN_BRANCH "/update.json",
            sload = "https://codeload.github.com/" ZEN_REPO "/zip/refs/heads/" ZEN_BRANCH, bload = "https://codeload.github.com/" ZEN_BETA_REPO "/zip/refs/heads/" ZEN_BRANCH;
        auto man = [](const std::string& ver, const std::string& min = "0") { return "{\"version\":\"" + ver + "\",\"min_version\":\"" + min + "\",\"notes\":\"n\"}"; };
        auto pack = [&](const std::string& json) { return MakeZip(with(kRepo, "update.json", json)); };
        std::wstring d = fresh(); const std::wstring ini = d + L"ZenClient\\launcher.ini";
        g_server.clear(); g_server[sraw] = man("9.0");
        upd::Start(d, 0); auto u = Wait(); CHECK(u.channel == upd::Stable && u.found && !u.required && !u.back);        // without a choice: stable
        CHECK(!Has(ini));
        CHECK(upd::SetChannel(upd::Beta)); CHECK(upd::Get().state != upd::State::Available); u = Wait();
        CHECK(u.channel == upd::Beta && u.state == upd::State::Failed && !u.found && !u.required && !u.error.empty()); printf("  %s\n", u.error.c_str());   // no repository: the game may start
        CHECK(Slurp(ini) == "channel=beta\ninstalled=stable\n");
        g_server[braw] = man("9.5"); CHECK(upd::Recheck()); u = Wait(); CHECK(u.found && u.required && u.version == "9.5");      // every beta update is required
        g_server[bload] = pack(man("9.5")); upd::Install(); u = Wait(); CHECK(u.state == upd::State::Restart); CHECK(!upd::SetChannel(upd::Stable));
        CHECK(Slurp(ini) == "channel=beta\ninstalled=beta\n" && upd::CurrentVersion(d) == "9.5");
        upd::Start(d, 0); u = Wait(); CHECK(u.channel == upd::Beta && u.state == upd::State::Latest && u.current == "9.5");
        // back to stable: a lower, the same and a higher number
        CHECK(upd::SetChannel(upd::Stable)); u = Wait(); CHECK(u.found && u.back && !u.required && u.version == "9.0");
        g_server[sraw] = man("9.5", "9.5"); upd::Recheck(); u = Wait(); CHECK(u.found && u.back && !u.required);
        g_server[sraw] = man("9.6", "9.6"); upd::Recheck(); u = Wait(); CHECK(u.found && !u.back && u.required);
        g_server[sraw] = man("9.0"); g_server[sload] = pack(man("9.0")); upd::Recheck(); u = Wait(); upd::Install(); u = Wait();
        CHECK(u.state == upd::State::Restart && upd::CurrentVersion(d) == "9.0" && Slurp(ini) == "channel=stable\ninstalled=stable\n");
        CHECK(Slurp(d + L"ZenClient\\config.ini") == "god=1" && Slurp(d + L"ZenClient\\configs\\Мой.json") == "cfg");
        upd::Start(d, 0); u = Wait(); CHECK(u.state == upd::State::Latest && !u.back);
        // a stable version newer than the beta: nothing to install, no way down
        g_server[braw] = man("8.0"); upd::SetChannel(upd::Beta); u = Wait(); CHECK(u.state == upd::State::Latest && !u.found && !u.back);
        // quick changes of the mind: only the last answer counts
        for (int i = 0; i < 40; ++i) upd::SetChannel(i & 1); u = Wait(); Sleep(150); u = upd::Get(); CHECK(u.channel == upd::Beta && u.state == upd::State::Latest && u.version == "8.0");
        // the beta unpacked by hand stays in the beta; damaged files mean stable
        std::wstring h = fresh(); Put(h, {{"update.json", "{\"version\":\"9.5\",\"channel\":\"beta\"}"}}); g_server[braw] = man("9.7");
        upd::Start(h, 0); u = Wait(); CHECK(u.channel == upd::Beta && u.required && u.current == "9.5");
        Put(h, {{"ZenClient\\launcher.ini", "\xFF\x00garbage\nchannel=\ninstalled"}, {"update.json", "{"}}); upd::Start(h, 0); u = Wait(); CHECK(u.channel == upd::Stable);
        Put(h, {{"ZenClient\\launcher.ini", "channel=beta\r\ninstalled=stable\r\n"}}); upd::Start(h, 0); u = Wait(); CHECK(u.channel == upd::Beta);
    }
    {   // the classic channel: 1.0 and the new versions keep their own settings
        const std::string raw = "https://raw.githubusercontent.com/", load = "https://codeload.github.com/", tail = "/" ZEN_BRANCH "/update.json", zipt = "/zip/refs/heads/" ZEN_BRANCH;
        auto man = [](const std::string& ver, const char* ch) { return "{\"version\":\"" + ver + "\",\"channel\":\"" + ch + "\"}"; };
        auto pack = [&](const std::string& json, const char* exe) { return MakeZip(with(with(kRepo, "update.json", json), "ZenClient.exe", exe)); };
        g_server.clear();
        g_server[raw + ZEN_REPO + tail] = man("9.0", "stable"); g_server[load + ZEN_REPO + zipt] = pack(man("9.0", "stable"), "MZ stable");
        g_server[raw + ZEN_BETA_REPO + tail] = man("9.5", "beta"); g_server[load + ZEN_BETA_REPO + zipt] = pack(man("9.5", "beta"), "MZ beta");
        std::wstring d = fresh(); const std::wstring ini = d + L"ZenClient\\launcher.ini", cfg = d + L"ZenClient\\config.ini", kept = d + L"ZenClient\\configs\\versions\\";
        upd::g_classic = false; upd::Start(d, 0); Wait();
        upd::SetChannel(upd::Classic); auto u = Wait(); CHECK(u.state == upd::State::Failed && !u.found && !u.required && !u.error.empty()); printf("  %s\n", u.error.c_str());
        g_server[raw + ZEN_CLASSIC_REPO + tail] = man("1.0", "classic"); g_server[load + ZEN_CLASSIC_REPO + zipt] = pack(man("1.0", "classic"), "MZ classic");
        upd::Recheck(); u = Wait(); CHECK(u.found && u.move && u.required && !u.back && u.version == "1.0");
        upd::Install(); u = Wait(); CHECK(u.state == upd::State::Restart && Slurp(d + L"ZenClient.exe") == "MZ classic" && Slurp(ini) == "channel=classic\ninstalled=classic\n");
        CHECK(!Has(cfg) && Slurp(kept + L"config-new.ini") == "god=1" && Slurp(d + L"ZenClient\\configs\\Мой.json") == "cfg" && Slurp(d + L"ZenClient\\unlock_backup.ini") == "mine");
        // now 1.0 runs
        upd::g_classic = true; Put(d, {{"ZenClient\\config.ini", "old=1"}});
        upd::Start(d, 0); u = Wait(); CHECK(u.channel == upd::Classic && !u.found && !u.move && u.state == (upd::VersionCompare(ZEN_VERSION, "1.0") >= 0 ? upd::State::Latest : upd::State::Available));
        for (int to : {(int)upd::Beta, (int)upd::Stable}) {
            upd::g_classic = true; upd::Start(d, 0); Wait(); upd::SetChannel(to); u = Wait(); CHECK(u.found && u.move && u.required);
            upd::Install(); u = Wait(); CHECK(u.state == upd::State::Restart && Slurp(d + L"ZenClient.exe") == (to == upd::Beta ? "MZ beta" : "MZ stable"));
            CHECK(Slurp(cfg) == "god=1" && Slurp(kept + L"config-1.0.ini") == "old=1" && !Has(kept + L"config-new.ini"));
            upd::g_classic = false; upd::Start(d, 0); u = Wait(); CHECK(u.channel == to && u.state == upd::State::Latest && !u.move);
            upd::SetChannel(upd::Classic); u = Wait(); CHECK(u.move); upd::Install(); u = Wait(); CHECK(u.state == upd::State::Restart && Slurp(cfg) == "old=1" && Slurp(kept + L"config-new.ini") == "god=1");
        }
        // an update inside a channel leaves the settings where they are
        upd::g_classic = true; g_server[raw + ZEN_CLASSIC_REPO + tail] = man("9.9", "classic"); g_server[load + ZEN_CLASSIC_REPO + zipt] = pack(man("9.9", "classic"), "MZ classic2");
        upd::Start(d, 0); u = Wait(); CHECK(u.found && !u.move); upd::Install(); u = Wait(); CHECK(u.state == upd::State::Restart && Slurp(cfg) == "old=1" && Slurp(kept + L"config-new.ini") == "god=1");
        // unpacked by hand over the other line: the running launcher is right, the note is not
        std::wstring h = fresh(); Put(h, {{"update.json", man("1.0", "classic")}, {"ZenClient\\launcher.ini", "channel=beta\ninstalled=beta\n"}});
        upd::Start(h, 0); u = Wait(); CHECK(u.channel == upd::Classic && !u.move);
        upd::g_classic = false; Put(h, {{"update.json", man("9.5", "beta")}, {"ZenClient\\launcher.ini", "channel=classic\ninstalled=classic\n"}});
        upd::Start(h, 0); u = Wait(); CHECK(u.channel == upd::Beta && !u.move && !u.back);
        // the choice made before the installation is remembered
        Put(h, {{"ZenClient\\launcher.ini", "channel=classic\ninstalled=beta\n"}}); upd::Start(h, 0); u = Wait(); CHECK(u.channel == upd::Classic && u.move);
        // power cut at any moment of the way there and back; also with a leftover of the settings
        const std::string z1 = pack(man("1.0", "classic"), "MZ classic");
        for (int left = 0; left < 2; ++left) for (upd::Swap sw : {upd::Swap::ToClassic, upd::Swap::FromClassic}) {
            int cuts = 0;
            for (int i = 0; i < 100; ++i) {
                std::wstring p = fresh(); Put(p, {{sw == upd::Swap::ToClassic ? "ZenClient\\configs\\versions\\config-1.0.ini" : "ZenClient\\configs\\versions\\config-new.ini", "next"}});
                if (left) Put(p, {{sw == upd::Swap::ToClassic ? "ZenClient\\configs\\versions\\config-new.ini" : "ZenClient\\configs\\versions\\config-1.0.ini", "stale"}});
                Files was = Snap(p);
                upd::g_cutAfter = i; bool done = upd::InstallZip(p, z1, "5", &err, true, sw); upd::g_cutAfter = -1;
                if (done) { CHECK(Slurp(p + L"ZenClient\\config.ini") == "next" && Slurp(p + (sw == upd::Swap::ToClassic ? L"ZenClient\\configs\\versions\\config-new.ini" : L"ZenClient\\configs\\versions\\config-1.0.ini")) == "god=1"); break; }
                ++cuts; upd::Recover(p); CHECK(Snap(p) == was);
            }
            CHECK(cuts > 17);
        }
    }
    if (argc > 2) {   // a real (compressed) archive
        std::wstring d = fresh(); std::string z = Slurp(W(argv[2]));
        CHECK(!z.empty() && upd::InstallZip(d, z, "1.0", &err)); printf("  real archive: %s, version %s, %zu entries\n", err.c_str(), Slurp(d + L"update.json").substr(0, 40).c_str(), Snap(d).size());
        CHECK(Slurp(d + L"ZenClient.exe").size() > 500000 && Slurp(d + L"ZenClient\\config.ini") == "god=1" && !Has(d + L"ZenClient\\maps"));
    }
    printf("update: %d checks, %d failed\n", g_all, g_bad);
    fflush(stdout);
    ExitProcess(g_bad != 0);
}
