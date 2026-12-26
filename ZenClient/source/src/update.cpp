#include "update.hpp"
#include "json.hpp"
#include "log.hpp"
#include "state.hpp"
#include "version.hpp"
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <mutex>
#include <thread>

namespace {

// The only files an update can touch. Settings, configs, themes and the game itself are out of reach.
const char* const kTargets[] = {"ZenClient.exe", "ZenClient.bat", "ZenClient/ZenClient.dll", "ZenClient/README.txt",
                                "ZenClient/fonts/Inter-Medium.ttf", "ZenClient/fonts/Inter-SemiBold.ttf", "ZenClient/fonts/Inter-Bold.ttf"};
const uint64_t kMaxFile = 64ull << 20;

struct Shared { std::mutex m; UpInfo info; UpManifest man; bool busy = false; };
Shared& G() { static Shared* s = new Shared; return *s; }   // never destroyed: a download may outlive the game's shutdown

std::string StageDir() { return g_baseDir + "update\\"; }
std::string Base(const std::string& p) { size_t i = p.find_last_of('/'); return i == std::string::npos ? p : p.substr(i + 1); }
// "ZenClient/..." of the repository is the folder ZenClient.dll was loaded from, wherever it is and whatever its name;
// the other files (the launcher) lie one level above it.
bool InClient(const std::string& p) { return p.compare(0, 10, "ZenClient/") == 0; }
std::string Target(std::string p) {
    p = InClient(p) ? p.substr(10) : "..\\" + p;
    for (char& c : p) if (c == '/') c = '\\';
    return g_baseDir + p;
}
bool Exists(const std::string& p) { return GetFileAttributesW(WidePath(p).c_str()) != INVALID_FILE_ATTRIBUTES; }
bool Move(const std::string& a, const std::string& b) { return MoveFileExW(WidePath(a).c_str(), WidePath(b).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0; }

bool HttpGet(const std::string& url, uint64_t limit, const std::function<void(uint64_t)>& got, std::string& out, int& status) {
    out.clear();
    status = 0;
    std::wstring w = WidePath(url);
    wchar_t host[256] = {}, path[2048] = {};
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof uc;
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(w.c_str(), 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) return false;
    HINTERNET s = WinHttpOpen(L"ZenClient", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!s) s = WinHttpOpen(L"ZenClient", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    HINTERNET c = nullptr, r = nullptr;
    bool ok = false;
    if (s) {
        WinHttpSetTimeouts(s, 10000, 10000, 15000, 30000);
        c = WinHttpConnect(s, host, uc.nPort, 0);
    }
    // certificates are verified by WinHTTP; redirects from https to http are refused by default
    if (c) r = WinHttpOpenRequest(c, L"GET", path, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH);
    DWORD error = 0;
    // the GitHub API answers with the bare commit id
    if (r && wcscmp(host, L"api.github.com") == 0) WinHttpAddRequestHeaders(r, L"Accept: application/vnd.github.sha", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
        DWORD code = 0, n = sizeof code;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr);
        status = (int)code;
        ok = code == 200;
        std::vector<char> buf(1 << 16);
        while (ok) {
            DWORD rd = 0;
            if (!WinHttpReadData(r, buf.data(), (DWORD)buf.size(), &rd)) { error = GetLastError(); ok = false; status = 0; break; }
            if (!rd) break;
            if (out.size() + rd > limit) { ok = false; break; }
            out.append(buf.data(), rd);
            if (got) got(out.size());
        }
    } else error = GetLastError();
    if (!ok) LOG("update: %s -> http %d, error %lu", url.c_str(), status, error);
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok;
}

void Finish(UpState st, const std::string& err = "") {
    std::lock_guard<std::mutex> lk(G().m);
    G().info.state = st;
    G().info.error = err;
    G().busy = false;
}
std::string RawUrl(const std::string& ref, const std::string& path) { return "https://raw.githubusercontent.com/" ZEN_REPO "/" + ref + "/" + path; }
std::string NetError(int status) { return status == 0 ? "Нет связи с GitHub" : status == 200 ? "Файл на сервере больше заявленного" : "GitHub ответил ошибкой " + std::to_string(status); }

void DoInstall() {
    UpManifest man;
    { std::lock_guard<std::mutex> lk(G().m); man = G().man; }
    CreateDirectoryW(WidePath(StageDir()).c_str(), nullptr);
    std::vector<UpFile> changed;
    uint64_t total = 0, done = 0;
    std::string text, err;
    // update.json may promise a version that the DLL next to it does not have: installing it would change nothing
    auto stale = [&](const UpFile& f) {
        if (f.path != "ZenClient/ZenClient.dll" || text.find("ZenClient " + man.version + " starting") != std::string::npos) return false;
        LOG("update: ZenClient.dll of the repository is not version %s", man.version.c_str());
        { std::lock_guard<std::mutex> lk(G().m); G().info.required = false; }
        Finish(UpState::Failed, "В репозитории лежит ZenClient.dll другой версии, не " + man.version);
        return true;
    };
    for (auto& f : man.files) {
        if (!InClient(f.path) && !Exists(Target(f.path))) continue;    // the client is started without the launcher: do not litter
        if (!ReadFileU8(Target(f.path), text) || Sha256Hex(text) != f.sha256) { changed.push_back(f); total += f.size; }
        else if (stale(f)) return;
    }
    for (auto& f : changed) {
        int status = 0;
        auto got = [&](uint64_t n) { std::lock_guard<std::mutex> lk(G().m); G().info.progress = (float)((double)(done + n) / total); };
        std::string url = RawUrl(man.ref, f.path);
        if (!g_updateFetch(url, f.size, got, text, status)) { Finish(UpState::Failed, status == 404 ? "В репозитории нет файла " + f.path : NetError(status)); return; }
        if (text.size() != f.size || Sha256Hex(text) != f.sha256) {
            LOG("update: %s does not match update.json (%zu bytes)", f.path.c_str(), text.size());
            Finish(UpState::Failed, Base(f.path) + " не совпал с update.json. Попробуйте через 5 минут");
            return;
        }
        if (stale(f)) return;
        if (!WriteFileUtf8(StageDir() + Base(f.path), text)) { Finish(UpState::Failed, "Не удалось записать файл: нет места или прав на папку игры"); return; }
        done += f.size;
    }
    if (!UpdateApply(changed, &err)) { Finish(UpState::Failed, err); return; }
    WriteFileUtf8(StageDir() + "installed.txt", man.version);
    LOG("update: %s installed to %s, %zu files", man.version.c_str(), g_baseDir.c_str(), changed.size());
    Finish(UpState::Ready);
}

void DoCheck() {
    std::string text, err, ref = ZEN_BRANCH;
    int status = 0;
    // Everything is read from one commit: files of a branch are cached by GitHub for some minutes, so just after a
    // push a new update.json could come with an old DLL. Without the commit id the branch itself is used.
    if (g_updateFetch("https://api.github.com/repos/" ZEN_REPO "/commits/" ZEN_BRANCH, 4096, nullptr, text, status) && text.size() == 40 &&
        text.find_first_not_of("0123456789abcdef") == std::string::npos) ref = text;
    if (!g_updateFetch(RawUrl(ref, "update.json"), 256 << 10, nullptr, text, status)) {
        Finish(UpState::Failed, status == 404 ? "В репозитории пока нет обновлений" : NetError(status));
        return;
    }
    UpManifest man;
    if (!UpdateParse(text, man, &err)) {
        LOG("update: bad update.json: %s", err.c_str());
        Finish(UpState::Failed, "Ошибка в update.json: " + err);
        return;
    }
    man.ref = ref;
    LOG("update: installed %s, newest %s, required for versions below %s", ZEN_VERSION, man.version.c_str(), man.minVersion.c_str());
    if (VersionCompare(man.version, ZEN_VERSION) <= 0) { Finish(UpState::Latest); return; }
    bool required = VersionCompare(ZEN_VERSION, man.minVersion) < 0;
    // Installed before, yet the client is still older: the repository contains a wrong file. Forcing it again would
    // never end, so it is only offered.
    std::string last;
    if (required && ReadFileU8(StageDir() + "installed.txt", last) && last == man.version) {
        required = false;
        LOG("update: %s was already installed but the client still reports %s", last.c_str(), ZEN_VERSION);
    }
    {
        std::lock_guard<std::mutex> lk(G().m);
        G().man = man;
        UpInfo& i = G().info;
        i.version = man.version; i.notes = man.notes; i.required = required; i.found = true; i.progress = 0.f; i.bytes = 0;
        for (auto& f : man.files) i.bytes += f.size;
        i.state = required ? UpState::Downloading : UpState::Available;
        i.error.clear();
        if (!required) G().busy = false;
    }
    if (required) DoInstall();
}

void Run(void (*job)(), UpState st) {
    {
        std::lock_guard<std::mutex> lk(G().m);
        UpInfo& i = G().info;
        if (G().busy || i.state == UpState::Ready || (st == UpState::Downloading && !i.found)) return;
        G().busy = true;
        i.state = st; i.error.clear(); i.progress = 0.f;
        if (st == UpState::Checking) i.found = i.required = false;
    }
    std::thread(job).detach();
}

bool GoodVersion(const std::string& v) {
    if (v.empty() || v.size() > 20 || v.front() == '.' || v.back() == '.' || v.find("..") != std::string::npos) return false;
    return v.find_first_not_of("0123456789.") == std::string::npos;
}

} // namespace

UpFetch g_updateFetch = HttpGet;

UpInfo UpdateGet() { std::lock_guard<std::mutex> lk(G().m); return G().info; }
void UpdateCheck() { Run(DoCheck, UpState::Checking); }
void UpdateInstall() { Run(DoInstall, UpState::Downloading); }
void UpdateStart() { UpdateTidy(); UpdateCheck(); }

int VersionCompare(const std::string& a, const std::string& b) {
    size_t i = 0, j = 0;
    while (i < a.size() || j < b.size()) {
        unsigned long long x = 0, y = 0;
        for (; i < a.size() && a[i] != '.'; ++i) x = x * 10 + (a[i] - '0');
        for (; j < b.size() && b[j] != '.'; ++j) y = y * 10 + (b[j] - '0');
        if (x != y) return x < y ? -1 : 1;
        ++i; ++j;
    }
    return 0;
}

bool UpdateParse(const std::string& json, UpManifest& out, std::string* err) {
    auto fail = [&](const char* m) { if (err) *err = m; return false; };
    out = UpManifest{};
    JParser ps{json.data(), json.data() + json.size(), {}};
    if (json.compare(0, 3, "\xEF\xBB\xBF") == 0) ps.p += 3;
    JVal root;
    if (!ps.Value(root) || root.t != JVal::Obj) return fail("update.json не читается");
    auto str = [](const JVal& o, const char* k) { const JVal* v = o.Get(k); return v && v->t == JVal::Str ? v->s : std::string(); };
    out.version = str(root, "version");
    out.minVersion = str(root, "min_version");
    out.notes = str(root, "notes");
    if (out.notes.size() > 4000) return fail("слишком длинное описание");
    if (out.minVersion.empty()) out.minVersion = "0";
    if (!GoodVersion(out.version) || !GoodVersion(out.minVersion)) return fail("неверный номер версии");
    if (VersionCompare(out.minVersion, out.version) > 0) return fail("min_version больше version");
    const JVal* fs = root.Get("files");
    if (!fs || fs->t != JVal::Arr || fs->a.empty()) return fail("нет списка файлов");
    for (auto& f : fs->a) {
        if (f.t != JVal::Obj) return fail("неверный список файлов");
        UpFile u;
        u.path = str(f, "path");
        u.sha256 = str(f, "sha256");
        bool known = false;
        for (auto* t : kTargets) known = known || u.path == t;
        for (auto& o : out.files) known = known && o.path != u.path;
        if (!known) return fail("недопустимый файл в списке");
        if (u.sha256.size() != 64 || u.sha256.find_first_not_of("0123456789abcdef") != std::string::npos) return fail("неверная контрольная сумма");
        const JVal* n = f.Get("size");
        if (!n || n->t != JVal::Num || !(n->n >= 1 && n->n <= (double)kMaxFile)) return fail("неверный размер файла");
        u.size = (uint64_t)n->n;
        out.files.push_back(u);
    }
    return true;
}

std::string Sha256Hex(const std::string& data) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    unsigned char d[32];
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) >= 0 &&
              BCryptHashData(h, (PUCHAR)data.data(), (ULONG)data.size(), 0) >= 0 && BCryptFinishHash(h, d, sizeof d, 0) >= 0;
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) return {};
    std::string o;
    char b[3];
    for (unsigned char c : d) { snprintf(b, sizeof b, "%02x", c); o += b; }
    return o;
}

// Windows does not let a loaded DLL or a running EXE be overwritten, but it can be renamed: the old file steps
// aside as *.old and is deleted at the next launch.
bool UpdateApply(const std::vector<UpFile>& files, std::string* err) {
    std::vector<std::pair<std::string, bool>> done;    // target, had an old file
    DWORD error = 0;
    for (auto& f : files) {
        std::string dst = Target(f.path), src = StageDir() + Base(f.path);
        bool had = Exists(dst);
        if (had && !Move(dst, dst + ".old")) { error = GetLastError(); break; }
        if (!Move(src, dst)) { error = GetLastError(); if (had) Move(dst + ".old", dst); break; }
        done.push_back({dst, had});
    }
    if (done.size() == files.size()) return true;
    for (size_t i = done.size(); i-- > 0;) {
        if (done[i].second) Move(done[i].first + ".old", done[i].first); else DeleteFileW(WidePath(done[i].first).c_str());
    }
    LOG("update: replacing files failed, error %lu, previous files restored", error);
    if (err) *err = "Не удалось заменить файлы: они заняты или нет прав на папку игры";
    return false;
}

void UpdateTidy() {
    for (auto* t : kTargets) {
        DeleteFileW(WidePath(Target(t) + ".old").c_str());
        DeleteFileW(WidePath(StageDir() + Base(t)).c_str());   // left by an interrupted download
    }
}
