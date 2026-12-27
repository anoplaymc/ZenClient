#include "update.hpp"
#include "../src/json.hpp"
#include "../src/version.hpp"
#include <windows.h>
#include <tlhelp32.h>
#include <winhttp.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <map>
#include <mutex>
#include <set>
#include <thread>

namespace upd {
namespace {

// Everything of the client in the game folder. The game itself is never listed here.
const wchar_t* const kRootFiles[] = {L".gitignore", L"README.md", L"ZenClient.bat", L"update.json", L"ZenClient.exe"};
const wchar_t kWork[] = L"ZenClient.update\\";      // temporary: new\, old\, journal.txt
const wchar_t kGame[] = L"Granny Legacy.exe";
const uint64_t kMaxZip = 256ull << 20, kMaxUnpacked = 512ull << 20;

struct Shared { std::mutex m; Info info; std::wstring dir; std::string ref; int installed = Stable; unsigned gen = 0; bool busy = false; std::atomic<bool> swapping{false}; };
Shared& G() { static Shared* s = new Shared; return *s; }   // never destroyed: used by detached threads

std::wstring W(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), w.data(), n);
    return w;
}
std::string U8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
std::wstring Lower(std::wstring s) { if (!s.empty()) CharLowerBuffW(s.data(), (DWORD)s.size()); return s; }
bool Fail(std::string* err, const std::string& m) { if (err) *err = m; return false; }
bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool ReadAll(const std::wstring& path, std::string& out) {
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    DWORD n = 0;
    bool ok = GetFileSizeEx(h, &sz) && sz.QuadPart >= 0 && (uint64_t)sz.QuadPart < kMaxZip;
    if (ok) { out.resize((size_t)sz.QuadPart); ok = out.empty() || (ReadFile(h, out.data(), (DWORD)out.size(), &n, nullptr) && n == out.size()); }
    CloseHandle(h);
    return ok;
}
bool WriteAll(const std::wstring& path, const std::string& data) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = (data.empty() || (WriteFile(h, data.data(), (DWORD)data.size(), &n, nullptr) && n == data.size())) && FlushFileBuffers(h);
    CloseHandle(h);
    return ok;
}
void MakeParents(const std::wstring& path, size_t from) {
    for (size_t i = path.find(L'\\', from); i != std::wstring::npos; i = path.find(L'\\', i + 1)) CreateDirectoryW(path.substr(0, i).c_str(), nullptr);
}
void Log(const std::wstring& dir, const char* fmt, ...) {
    char b[1024];
    va_list v;
    va_start(v, fmt);
    vsnprintf(b, sizeof b, fmt, v);
    va_end(v);
    SYSTEMTIME t;
    GetLocalTime(&t);
    static std::mutex m;
    std::lock_guard<std::mutex> lk(m);
    std::wstring p = dir + L"ZenClient\\launcher.log";
    WIN32_FILE_ATTRIBUTE_DATA a{};
    bool big = GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a) && a.nFileSizeLow > 100000;
    if (FILE* f = _wfopen(p.c_str(), big ? L"w" : L"a")) {
        fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d] %s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, b);
        fclose(f);
    }
}

// Calls fn for every file below dir + rel. Links are not followed.
void ForFiles(const std::wstring& dir, const std::wstring& rel, const std::function<void(const std::wstring&)>& fn) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + rel + L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) fn(rel + fd.cFileName);
        else if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) ForFiles(dir, rel + fd.cFileName + L"\\", fn);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
// Removes empty folders, or everything (files = true). A folder with something left in it stays.
void Clear(const std::wstring& path, bool files) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((path + L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        std::wstring p = path + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) Clear(p + L"\\", files);
            else if (files) RemoveDirectoryW(p.c_str());
        } else if (files) {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
            DeleteFileW(p.c_str());
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    RemoveDirectoryW(path.c_str());
}

// ------------------------------------------------------------------ zip
struct Inflate {   // RFC 1951
    const uint8_t* in; size_t n, pos = 0; uint32_t buf = 0; int cnt = 0;
    std::string& out; size_t limit; bool bad = false;
    struct Huff { uint16_t count[16], sym[288]; };
    int Bits(int need) {
        while (cnt < need) { if (pos >= n) { bad = true; return 0; } buf |= (uint32_t)in[pos++] << cnt; cnt += 8; }
        int v = (int)(buf & ((1u << need) - 1));
        buf >>= need; cnt -= need;
        return v;
    }
    static bool Build(Huff& h, const uint8_t* len, int n) {
        memset(h.count, 0, sizeof h.count);
        for (int i = 0; i < n; ++i) h.count[len[i]]++;
        int left = 1;
        for (int l = 1; l < 16; ++l) { left = left * 2 - h.count[l]; if (left < 0) return false; }
        uint16_t off[16]; off[1] = 0;
        for (int l = 1; l < 15; ++l) off[l + 1] = off[l] + h.count[l];
        for (int i = 0; i < n; ++i) if (len[i]) h.sym[off[len[i]]++] = (uint16_t)i;
        return true;
    }
    int Decode(const Huff& h) {
        int code = 0, first = 0, index = 0;
        for (int l = 1; l < 16; ++l) {
            code |= Bits(1);
            if (bad) return -1;
            int c = h.count[l];
            if (code - c < first) return h.sym[index + (code - first)];
            index += c; first = (first + c) << 1; code <<= 1;
        }
        return -1;
    }
    bool Codes(const Huff& lh, const Huff& dh) {
        static const uint16_t lb[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
        static const uint8_t le[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
        static const uint16_t db[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
        static const uint8_t de[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
        for (;;) {
            int s = Decode(lh);
            if (s < 0 || bad) return false;
            if (s == 256) return true;
            if (s < 256) { if (out.size() >= limit) return false; out += (char)s; continue; }
            s -= 257;
            if (s >= 29) return false;
            size_t len = lb[s] + Bits(le[s]);
            int d = Decode(dh);
            if (d < 0 || d >= 30) return false;
            size_t dist = db[d] + Bits(de[d]);
            if (bad || dist > out.size() || out.size() + len > limit) return false;
            for (size_t i = 0, from = out.size() - dist; i < len; ++i) out += out[from + i];
        }
    }
    bool Run() {
        for (int last = 0; !last;) {
            last = Bits(1);
            int type = Bits(2);
            if (bad) return false;
            if (type == 0) {
                buf = 0; cnt = 0;
                if (n - pos < 4) return false;
                size_t len = in[pos] | in[pos + 1] << 8, inv = in[pos + 2] | in[pos + 3] << 8;
                pos += 4;
                if ((len ^ 0xFFFF) != inv || n - pos < len || out.size() + len > limit) return false;
                out.append((const char*)in + pos, len);
                pos += len;
            } else if (type == 1) {
                uint8_t l[320];
                for (int i = 0; i < 288; ++i) l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                for (int i = 288; i < 318; ++i) l[i] = 5;
                Huff lh, dh;
                Build(lh, l, 288); Build(dh, l + 288, 30);
                if (!Codes(lh, dh)) return false;
            } else if (type == 2) {
                static const uint8_t ord[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
                int nl = Bits(5) + 257, nd = Bits(5) + 1, nc = Bits(4) + 4;
                if (bad || nl > 286 || nd > 30) return false;
                uint8_t l[320] = {};
                for (int i = 0; i < nc; ++i) l[ord[i]] = (uint8_t)Bits(3);
                Huff ch, lh, dh;
                if (!Build(ch, l, 19)) return false;
                memset(l, 0, sizeof l);
                for (int i = 0; i < nl + nd;) {
                    int s = Decode(ch);
                    if (s < 0) return false;
                    if (s < 16) { l[i++] = (uint8_t)s; continue; }
                    int prev = 0, rep;
                    if (s == 16) { if (!i) return false; prev = l[i - 1]; rep = 3 + Bits(2); }
                    else rep = s == 17 ? 3 + Bits(3) : 11 + Bits(7);
                    if (bad || i + rep > nl + nd) return false;
                    while (rep--) l[i++] = (uint8_t)prev;
                }
                if (!l[256] || !Build(lh, l, nl) || !Build(dh, l + nl, nd) || !Codes(lh, dh)) return false;
            } else return false;
        }
        return true;
    }
};

struct Zip {
    const std::string& z;
    struct Item { size_t local; uint32_t csize, size, crc; int method; };
    std::map<std::string, Item> items;      // without the "ZenClient-main/" folder GitHub puts everything into
    uint32_t U32(size_t p) const { return (uint8_t)z[p] | (uint8_t)z[p + 1] << 8 | (uint8_t)z[p + 2] << 16 | (uint32_t)(uint8_t)z[p + 3] << 24; }
    uint32_t U16(size_t p) const { return (uint8_t)z[p] | (uint8_t)z[p + 1] << 8; }
    bool Open() {
        if (z.size() < 22) return false;
        size_t e = z.size() - 22, stop = z.size() > 65557 ? z.size() - 65557 : 0;
        while (U32(e) != 0x06054b50) { if (e == stop) return false; --e; }
        size_t count = U16(e + 10), p = U32(e + 16);
        std::string root;
        uint64_t total = 0;
        for (size_t i = 0; i < count; ++i) {
            if (p > z.size() || z.size() - p < 46 || U32(p) != 0x02014b50) return false;
            size_t nl = U16(p + 28), skip = 46 + nl + U16(p + 30) + U16(p + 32);
            if (z.size() - p < skip || (U16(p + 8) & 1)) return false;
            std::string name = z.substr(p + 46, nl);
            size_t s = name.find('/');
            if (s == std::string::npos) return false;
            if (root.empty()) root = name.substr(0, s + 1);
            if (name.compare(0, root.size(), root) != 0) return false;
            name.erase(0, root.size());
            total += U32(p + 24);
            if (!name.empty() && name.back() != '/') items[name] = {U32(p + 42), U32(p + 20), U32(p + 24), U32(p + 16), (int)U16(p + 10)};
            p += skip;
        }
        return !items.empty() && total <= kMaxUnpacked;
    }
    bool Read(const std::string& name, std::string& out) const {
        out.clear();
        auto it = items.find(name);
        if (it == items.end()) return false;
        const Item& f = it->second;
        size_t p = f.local;
        if (p > z.size() || z.size() - p < 30 || U32(p) != 0x04034b50) return false;
        p += 30 + U16(p + 26) + U16(p + 28);
        if (p > z.size() || z.size() - p < f.csize) return false;
        if (f.method == 0) out = z.substr(p, f.csize);
        else if (f.method == 8) {
            out.reserve(f.size);
            Inflate i{(const uint8_t*)z.data() + p, f.csize, 0, 0, 0, out, f.size};
            if (!i.Run()) return false;
        } else return false;
        return out.size() == f.size && Crc32(out) == f.crc;
    }
};

// A path of the archive must stay inside the game folder.
bool GoodPath(const std::string& p) {
    if (p.size() > 180) return false;
    for (size_t a = 0; a <= p.size();) {
        size_t b = std::min(p.find('/', a), p.size());
        std::string part = p.substr(a, b - a);
        if (part.empty() || part.back() == '.' || part.back() == ' ') return false;     // also "." and ".."
        for (unsigned char c : part) if (c < 0x20 || strchr("\\:*?\"<>|", c)) return false;
        a = b + 1;
    }
    return true;
}

// ------------------------------------------------------------------ replacing the files
// What belongs to the player inside ZenClient\ and is never replaced or deleted.
bool Personal(const std::wstring& rel) {
    std::wstring l = Lower(rel);
    return l == L"zenclient\\config.ini" || l == L"zenclient\\unlock_backup.ini" || l == L"zenclient\\launcher.log" || l == L"zenclient\\launcher.ini" || l == L"zenclient\\launcher_ui.ini" ||
           l.rfind(L"zenclient\\configs\\", 0) == 0 || l.rfind(L"zenclient\\themes\\", 0) == 0;
}

struct Lock {   // one launcher at a time
    HANDLE h = CreateMutexW(nullptr, FALSE, L"Local\\ZenClientUpdate");
    bool ok;
    explicit Lock(DWORD ms) { DWORD r = WaitForSingleObject(h, ms); ok = r == WAIT_OBJECT_0 || r == WAIT_ABANDONED; }
    ~Lock() { if (ok) ReleaseMutex(h); CloseHandle(h); }
};

using Moves = std::vector<std::pair<std::wstring, std::wstring>>;    // from, to; relative to the game folder

bool Move(const std::wstring& a, const std::wstring& b, int tries) {
    for (;;) {
        if (MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
        DWORD e = GetLastError();     // an antivirus may hold a new file for a moment
        if ((e != ERROR_SHARING_VIOLATION && e != ERROR_ACCESS_DENIED) || --tries <= 0) { SetLastError(e); return false; }
        Sleep(150);
    }
}
bool Undo(const std::wstring& dir, const Moves& mv) {
    bool ok = true;
    for (size_t i = mv.size(); i-- > 0;) {
        std::wstring a = dir + mv[i].first, b = dir + mv[i].second;
        if (Exists(a) || !Exists(b)) continue;       // this move was not made
        MakeParents(a, dir.size());
        ok = Move(b, a, 20) && ok;
        // folders the update had created; one that is not empty stays
        for (size_t p; (p = b.find_last_of(L'\\')) != std::wstring::npos && p >= dir.size() && RemoveDirectoryW(b.substr(0, p).c_str());) b.resize(p);
    }
    for (auto& m : mv) {     // created for a move that did not happen any more
        std::wstring b = dir + m.second;
        for (size_t p; (p = b.find_last_of(L'\\')) != std::wstring::npos && p >= dir.size() && RemoveDirectoryW(b.substr(0, p).c_str());) b.resize(p);
    }
    Clear(dir + L"ZenClient\\", false);
    if (ok) Clear(dir + kWork, true);                // otherwise tried again at the next start
    return ok;
}

bool GameRunning(const std::wstring& dir) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof pe;
    bool run = false;
    for (BOOL ok = Process32FirstW(snap, &pe); ok && !run; ok = Process32NextW(snap, &pe)) {
        if (_wcsicmp(pe.szExeFile, kGame)) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
        wchar_t p[1024];
        DWORD n = 1024;
        run = !h || !QueryFullProcessImageNameW(h, 0, p, &n) || Lower(p) == Lower(dir + kGame);
        if (h) CloseHandle(h);
    }
    CloseHandle(snap);
    return run;
}

// ------------------------------------------------------------------ network
bool HttpGet(const std::string& url, uint64_t limit, const std::function<void(uint64_t)>& got, std::string& out, int& status) {
    out.clear();
    status = 0;
    std::wstring w = W(url);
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
        WinHttpSetTimeouts(s, 8000, 8000, 15000, 30000);
        c = WinHttpConnect(s, host, uc.nPort, 0);
    }
    // certificates are verified by WinHTTP; redirects from https to http are refused by default
    if (c) r = WinHttpOpenRequest(c, L"GET", path, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH);
    // the GitHub API answers with the bare commit id
    if (r && wcscmp(host, L"api.github.com") == 0) WinHttpAddRequestHeaders(r, L"Accept: application/vnd.github.sha", (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
        DWORD code = 0, n = sizeof code;
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr);
        status = (int)code;
        ok = code == 200;
        std::string buf(1 << 16, 0);
        while (ok) {
            DWORD rd = 0;
            if (!WinHttpReadData(r, buf.data(), (DWORD)buf.size(), &rd)) { ok = false; status = 0; break; }
            if (!rd) break;
            if (out.size() + rd > limit) { ok = false; break; }
            out.append(buf.data(), rd);
            if (got) got(out.size());
        }
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    if (s) WinHttpCloseHandle(s);
    return ok;
}
std::string NetError(int status) { return status == 0 ? "Нет связи с GitHub" : "GitHub ответил ошибкой " + std::to_string(status); }

// gen: the check this result belongs to; an outdated one (the channel was changed meanwhile) is dropped.
void Finish(unsigned gen, State st, const std::string& err = "") {
    {
        std::lock_guard<std::mutex> lk(G().m);
        if (gen != G().gen) return;
        G().info.state = st; G().info.error = err; G().busy = false;
    }
    if (!err.empty()) Log(G().dir, "%s", err.c_str());
}
const char* Repo(int channel) { return channel == Classic ? ZEN_CLASSIC_REPO : channel == Beta ? ZEN_BETA_REPO : ZEN_REPO; }
const char* ChannelName(int channel) { return channel == Classic ? "classic" : channel == Beta ? "beta" : "stable"; }
void ChannelOf(const std::string& s, int& v) {
    for (int c : {Stable, Beta, Classic}) if (s.rfind(ChannelName(c), 0) == 0) v = c;
}

// ---- ZenClient\launcher.ini. Without it the channel is the one update.json was made for: whoever unpacked the beta
// by hand stays with the beta.
void LoadChannels(const std::wstring& dir, int& chosen, int& installed) {
    std::string text;
    chosen = installed = Stable;
    if (ReadAll(dir + L"update.json", text)) {
        JParser ps{text.data(), text.data() + text.size(), {}};
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) ps.p += 3;
        JVal root;
        if (ps.Value(root) && root.t == JVal::Obj)
            if (const JVal* v = root.Get("channel"); v && v->t == JVal::Str) ChannelOf(v->s, installed);
    }
    if ((installed == Classic) != g_classic) installed = g_classic ? Classic : Stable;
    const int own = chosen = installed;
    if (!ReadAll(dir + L"ZenClient\\launcher.ini", text)) return;
    text = "\n" + text;
    auto get = [&](const char* key, int& v) {
        size_t p = text.find(std::string("\n") + key + "=");
        if (p == std::string::npos) return;
        ChannelOf(text.substr(p + strlen(key) + 2, 7), v);
    };
    get("channel", chosen);
    get("installed", installed);
    // the note is about other files (1.0 was unpacked by hand, or the power went off): believe the launcher that runs
    if ((installed == Classic) != g_classic) chosen = installed = own;
}
void SaveChannels(const std::wstring& dir, int chosen, int installed) {
    if (!WriteAll(dir + L"ZenClient\\launcher.ini", std::string("channel=") + ChannelName(chosen) + "\ninstalled=" + ChannelName(installed) + "\n"))
        Log(dir, "launcher.ini cannot be written, error %lu", GetLastError());
}

void DoCheck(unsigned gen, int ch) {
    const std::wstring dir = G().dir;
    const std::string repo = Repo(ch);
    std::string text, err, ref = ZEN_BRANCH, ver, min, notes, cur = CurrentVersion(dir);
    int status = 0;
    // Everything is read from one commit: files of a branch are cached by GitHub for some minutes. Without the
    // commit id (the API allows 60 requests an hour) the branch itself is used.
    if (g_fetch("https://api.github.com/repos/" + repo + "/commits/" ZEN_BRANCH, 4096, nullptr, text, status) && text.size() == 40 &&
        text.find_first_not_of("0123456789abcdef") == std::string::npos) ref = text;
    if (!g_fetch("https://raw.githubusercontent.com/" + repo + "/" + ref + "/update.json", 256 << 10, nullptr, text, status))
        return Finish(gen, State::Failed, status != 404 ? NetError(status) : ch == Beta ? "Бета-канал пока пуст" : ch == Classic ? "Ветка 1.0 пока пуста" : "В репозитории нет update.json");
    if (!ParseManifest(text, ver, min, notes, &err)) return Finish(gen, State::Failed, "Ошибка в update.json: " + err);
    bool found, back, move;
    {
        std::lock_guard<std::mutex> lk(G().m);
        if (gen != G().gen) return;
        Info& i = G().info;
        const bool newer = VersionCompare(ver, cur) > 0;
        move = (ch == Classic) != (G().installed == Classic);
        back = !move && ch == Stable && G().installed == Beta && !newer;
        found = newer || back || move;
        i.version = ver; i.notes = notes; i.found = found; i.back = back; i.move = move;
        i.required = move || (newer && (ch == Beta || VersionCompare(cur, min) < 0));
        G().ref = ref;
    }
    Log(dir, "launcher " ZEN_VERSION ", installed %s, channel %s, newest %s, required for versions below %s, %s", cur.c_str(), ChannelName(ch), ver.c_str(), ch == Beta ? ver.c_str() : min.c_str(), ref.c_str());
    Finish(gen, found ? State::Available : State::Latest);
}

void DoInstall(unsigned gen) {
    const std::wstring dir = G().dir;
    std::string ref, cur, zip, err;
    int ch;
    bool back, move;
    { std::lock_guard<std::mutex> lk(G().m); ref = G().ref; cur = G().info.current; ch = G().info.channel; back = G().info.back; move = G().info.move; }
    if (GameRunning(dir)) return Finish(gen, State::Failed, "Сначала закройте игру");
    int status = 0;
    auto got = [](uint64_t n) { std::lock_guard<std::mutex> lk(G().m); G().info.bytes = n; };
    if (ref == ZEN_BRANCH) ref = "refs/heads/" ZEN_BRANCH;
    if (!g_fetch(std::string("https://codeload.github.com/") + Repo(ch) + "/zip/" + ref, kMaxZip, got, zip, status)) return Finish(gen, State::Failed, NetError(status));
    { std::lock_guard<std::mutex> lk(G().m); G().info.state = State::Installing; }
    G().swapping = true;
    bool ok = InstallZip(dir, zip, cur, &err, back || move, !move ? Swap::None : ch == Classic ? Swap::ToClassic : Swap::FromClassic);
    if (ok) SaveChannels(dir, ch, ch);
    G().swapping = false;
    if (!ok) return Finish(gen, State::Failed, err);
    Log(dir, "updated from %s to %s, channel %s", cur.c_str(), CurrentVersion(dir).c_str(), ChannelName(ch));
    Finish(gen, State::Restart);
}

bool GoodVersion(const std::string& v) {
    if (v.empty() || v.size() > 20 || v.front() == '.' || v.back() == '.' || v.find("..") != std::string::npos) return false;
    return v.find_first_not_of("0123456789.") == std::string::npos;
}

} // namespace

Fetch g_fetch = HttpGet;
int g_cutAfter = -1;
#ifdef ZEN_CLASSIC_BUILD
bool g_classic = true;
#else
bool g_classic = false;
#endif

uint32_t Crc32(const std::string& s) {
    static const auto t = [] {
        std::vector<uint32_t> v(256);
        for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; v[i] = c; }
        return v;
    }();
    uint32_t c = ~0u;
    for (unsigned char b : s) c = t[(c ^ b) & 255] ^ (c >> 8);
    return ~c;
}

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

bool ParseManifest(const std::string& json, std::string& version, std::string& minVersion, std::string& notes, std::string* err) {
    JParser ps{json.data(), json.data() + json.size(), {}};
    if (json.compare(0, 3, "\xEF\xBB\xBF") == 0) ps.p += 3;
    JVal root;
    if (!ps.Value(root) || root.t != JVal::Obj) return Fail(err, "файл не читается");
    auto str = [&](const char* k) { const JVal* v = root.Get(k); return v && v->t == JVal::Str ? v->s : std::string(); };
    version = str("version");
    minVersion = str("min_version");
    notes = str("notes").substr(0, 4000);
    if (minVersion.empty()) minVersion = "0";
    if (!GoodVersion(version) || !GoodVersion(minVersion)) return Fail(err, "неверный номер версии");
    if (VersionCompare(minVersion, version) > 0) return Fail(err, "min_version больше version");
    return true;
}

// update.json is installed together with the client, so it tells the installed version even when the number inside
// the EXE was not raised: such an update is installed once and not offered again and again.
std::string CurrentVersion(const std::wstring& dir) {
    std::string text, v, m, n;
    if (ReadAll(dir + L"update.json", text) && ParseManifest(text, v, m, n, nullptr) && VersionCompare(v, ZEN_VERSION) > 0) return v;
    return ZEN_VERSION;
}

bool InstallZip(const std::wstring& dir, const std::string& data, const std::string& current, std::string* err, bool anyVersion, Swap swap) {
    // the client's files are deleted below, among them a README.md: never do that outside the game folder
    if (!Exists(dir + kGame)) return Fail(err, "Рядом с лаунчером нет Granny Legacy.exe");
    Lock lock(0);
    if (!lock.ok) return Fail(err, "Обновление уже идёт в другом окне лаунчера");
    const std::wstring work = dir + kWork;
    if (Exists(work + L"journal.txt")) return Fail(err, "Прошлое обновление не завершено, перезапустите лаунчер");
    Zip zip{data, {}};
    if (!zip.Open()) return Fail(err, "Архив с GitHub повреждён, попробуйте ещё раз");
    std::string text, ver, min, notes;
    if (!zip.Read("update.json", text) || !ParseManifest(text, ver, min, notes, nullptr)) return Fail(err, "В репозитории неверный update.json");
    if (!anyVersion && VersionCompare(ver, current) <= 0) return Fail(err, "GitHub отдал старую версию, попробуйте через 5 минут");
    for (const char* need : {"ZenClient.exe", "ZenClient/ZenClient.dll"})
        if (!zip.Read(need, text) || text.compare(0, 2, "MZ") != 0) return Fail(err, std::string("В репозитории нет файла ") + need);

    // 1. unpack everything next to the client; nothing is replaced until all of it is there
    Clear(work, true);
    std::vector<std::wstring> files;
    for (auto& [name, item] : zip.items) {
        if (!GoodPath(name)) { Clear(work, true); return Fail(err, "Недопустимое имя файла в репозитории"); }
        std::wstring rel = W(name);
        std::replace(rel.begin(), rel.end(), L'/', L'\\');
        std::wstring low = Lower(rel);
        if (Personal(rel) || low == L"zenclient\\zen.log") continue;     // the author's own settings and logs
        std::wstring to = work + L"new\\" + rel;
        MakeParents(to, dir.size());
        if (!zip.Read(name, text)) { Clear(work, true); return Fail(err, "Архив с GitHub повреждён, попробуйте ещё раз"); }
        if (!WriteAll(to, text)) { Clear(work, true); return Fail(err, "Не удалось записать файлы: нет места или прав"); }
        files.push_back(rel);
    }

    // 2. the plan: old files step aside, new ones take their places. ZenClient.exe goes last: until then the launcher
    // is there to undo everything after a power cut. A running EXE can be renamed.
    Moves mv, exe;
    std::set<std::wstring> aside;
    auto away = [&](const std::wstring& rel) {
        if (Personal(rel) || !Exists(dir + rel) || !aside.insert(Lower(rel)).second) return;
        (Lower(rel) == L"zenclient.exe" ? exe : mv).push_back({rel, std::wstring(kWork) + L"old\\" + rel});
    };
    ForFiles(dir, L"ZenClient\\", away);
    for (auto* f : kRootFiles) away(f);
    for (auto& f : files) away(f);
    for (auto& f : files) (Lower(f) == L"zenclient.exe" ? exe : mv).push_back({std::wstring(kWork) + L"new\\" + f, f});
    if (swap != Swap::None) {       // the settings change places in the same all-or-nothing step
        const std::wstring cfg = L"ZenClient\\config.ini", kept = L"ZenClient\\configs\\versions\\", now = kept + (swap == Swap::ToClassic ? L"config-new.ini" : L"config-1.0.ini"),
            next = kept + (swap == Swap::ToClassic ? L"config-1.0.ini" : L"config-new.ini");
        if (Exists(dir + cfg)) {
            if (Exists(dir + now)) mv.push_back({now, std::wstring(kWork) + L"old\\" + now});
            mv.push_back({cfg, now});
        }
        if (Exists(dir + next)) mv.push_back({next, cfg});
    }
    mv.insert(mv.end(), exe.begin(), exe.end());
    std::string journal;
    for (auto& [a, b] : mv) journal += U8(a) + "\t" + U8(b) + "\n";
    if (!WriteAll(work + L"journal.txt", journal)) { Clear(work, true); return Fail(err, "Не удалось записать файлы: нет места или прав"); }

    // 3. all or nothing
    int n = 0;
    for (auto& [a, b] : mv) {
        if (n++ == g_cutAfter) return Fail(err, "cut");
        MakeParents(dir + b, dir.size());
        if (Move(dir + a, dir + b, 20)) continue;
        DWORD e = GetLastError();
        bool back = Undo(dir, mv);
        Log(dir, "cannot move %s: error %lu, previous files %s", U8(a).c_str(), e, back ? "restored" : "NOT restored");
        return Fail(err, "Файл занят или нет прав: " + U8(a.substr(a.find_last_of(L'\\') + 1)));
    }
    DeleteFileW((work + L"journal.txt").c_str());
    Clear(work + L"new\\", true);
    Clear(dir + L"ZenClient\\", false);
    return true;      // old\ still holds the running EXE; the next launcher deletes it
}

void Recover(const std::wstring& dir) {
    std::string text;
    Lock lock(0);
    if (!lock.ok || !ReadAll(dir + kWork + L"journal.txt", text)) return;
    Moves mv;
    for (size_t a = 0, b; (b = text.find('\n', a)) != std::string::npos; a = b + 1) {
        size_t t = text.find('\t', a);
        if (t < b) mv.push_back({W(text.substr(a, t - a)), W(text.substr(t + 1, b - t - 1))});
    }
    bool ok = Undo(dir, mv);
    Log(dir, "unfinished update undone: %s", ok ? "ok" : "failed");
}

Info Get() { std::lock_guard<std::mutex> lk(G().m); return G().info; }
bool Busy() { State s = Get().state; return s == State::Downloading || s == State::Installing || s == State::Restart; }
bool Swapping() { return G().swapping; }

void Start(const std::wstring& dir, unsigned long waitPid) {
    unsigned gen;
    int ch;
    {
        std::lock_guard<std::mutex> lk(G().m);
        if (G().busy) return;
        G().busy = true;
        G().dir = dir;
        G().info = Info{};
        G().info.current = CurrentVersion(dir);
        LoadChannels(dir, ch, G().installed);
        G().info.channel = ch;
        gen = ++G().gen;
    }
    std::thread([dir, waitPid, gen, ch] {
        if (waitPid)
            if (HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, waitPid)) { WaitForSingleObject(h, 10000); CloseHandle(h); }
        {
            Lock lock(0);
            if (lock.ok && !Exists(dir + kWork + L"journal.txt")) Clear(dir + kWork, true);
        }
        DoCheck(gen, ch);
    }).detach();
}
bool SetChannel(int ch) {
    unsigned gen;
    {
        std::lock_guard<std::mutex> lk(G().m);
        State s = G().info.state;
        if (s == State::Downloading || s == State::Installing || s == State::Restart || G().dir.empty()) return false;
        if (ch != G().info.channel) SaveChannels(G().dir, ch, G().installed);
        Info i;
        i.current = G().info.current;
        i.channel = ch;
        G().info = i;
        G().busy = true;
        gen = ++G().gen;
    }
    std::thread(DoCheck, gen, ch).detach();
    return true;
}
bool Recheck() { return SetChannel(Get().channel); }
void Install() {
    unsigned gen;
    {
        std::lock_guard<std::mutex> lk(G().m);
        if (G().busy || !G().info.found) return;
        gen = G().gen;
        G().busy = true;
        G().info.state = State::Downloading; G().info.error.clear(); G().info.bytes = 0;
    }
    std::thread(DoInstall, gen).detach();
}

} // namespace upd
