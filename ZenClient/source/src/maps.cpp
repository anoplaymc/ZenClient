#include "maps.hpp"
#include "state.hpp"
#include "json.hpp"
#include "log.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <wincodec.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <thread>

namespace {

const size_t kMaxFile = 32u << 20, kMaxTotal = 64u << 20, kMaxFiles = 256;
const char* kManifest = "manifest.json";

std::wstring W(const std::string& s) { return WidePath(s); }
bool Fail(std::string* err, const std::string& m) { if (err) *err = m; return false; }
std::string Lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }

bool ReadAll(const std::string& path, std::string& out, size_t limit) {
    out.clear();
    HANDLE h = CreateFileW(W(path).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    bool ok = GetFileSizeEx(h, &sz) && sz.QuadPart >= 0 && (uint64_t)sz.QuadPart <= limit;
    if (ok) {
        out.resize((size_t)sz.QuadPart);
        DWORD n = 0;
        ok = out.empty() || (ReadFile(h, out.data(), (DWORD)out.size(), &n, nullptr) && n == out.size());
    }
    CloseHandle(h);
    return ok;
}
bool WriteAll(const std::string& path, const std::string& data) {
    HANDLE h = CreateFileW(W(path).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0;
    bool ok = WriteFile(h, data.data(), (DWORD)data.size(), &n, nullptr) && n == data.size();
    CloseHandle(h);
    return ok;
}
bool IsDir(const std::string& p) { DWORD a = GetFileAttributesW(W(p).c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }

// Ids become folder names, resource paths become file names: both are restricted to a safe subset.
bool GoodId(const std::string& s) {
    if (s.size() < 2 || s.size() > 40) return false;
    for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    static const char* dev[] = {"con", "prn", "aux", "nul"};
    for (auto d : dev) if (s == d) return false;
    return !(s.size() == 4 && (s.rfind("com", 0) == 0 || s.rfind("lpt", 0) == 0));
}
bool GoodPath(const std::string& p) {
    if (p.empty() || p.size() > 120 || p.front() == '/' || p.back() == '/') return false;
    size_t a = 0;
    int parts = 0;
    while (a <= p.size()) {
        size_t b = p.find('/', a);
        if (b == std::string::npos) b = p.size();
        std::string part = p.substr(a, b - a);
        if (part.empty() || part.front() == '.' || part.back() == '.' || part.back() == ' ' || ++parts > 6) return false;
        for (unsigned char c : part) if (c < 0x20 || strchr("\\:*?\"<>|", c)) return false;
        std::string stem = Lower(part.substr(0, part.find('.')));
        if (stem == "con" || stem == "prn" || stem == "aux" || stem == "nul" || (stem.size() == 4 && (stem.rfind("com", 0) == 0 || stem.rfind("lpt", 0) == 0))) return false;
        a = b + 1;
    }
    size_t dot = p.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = Lower(p.substr(dot + 1));
    return ext == "json" || ext == "png" || ext == "jpg" || ext == "txt" || ext == "md";   // data only, nothing executable
}

// Removes a folder created by ZenClient. Links inside are removed, never followed.
bool DeleteTree(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            std::wstring p = dir + L"\\" + fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW(p.c_str());
            else if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) RemoveDirectoryW(p.c_str());
            else DeleteTree(p);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return RemoveDirectoryW(dir.c_str()) != 0;
}

// "1.10" > "1.9"
int CompareVersions(const std::string& a, const std::string& b) {
    const char *p = a.c_str(), *q = b.c_str();
    while (*p || *q) {
        char *pe, *qe;
        unsigned long x = strtoul(p, &pe, 10), y = strtoul(q, &qe, 10);
        if (x != y) return x < y ? -1 : 1;
        p = pe; q = qe;
        while (*p && !isdigit((unsigned char)*p)) ++p;
        while (*q && !isdigit((unsigned char)*q)) ++q;
    }
    return 0;
}

// ---------------------------------------------------------------- inflate (RFC 1951)
struct Inflate {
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

uint32_t Crc32(const std::string& s) {
    static uint32_t t[256];
    static std::once_flag once;
    std::call_once(once, [] { for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; } });
    uint32_t c = ~0u;
    for (unsigned char b : s) c = t[(c ^ b) & 255] ^ (c >> 8);
    return ~c;
}

// ---------------------------------------------------------------- package source: a folder or a zip archive
struct Package {
    std::string dir;                                     // folder source
    std::string zip;                                     // archive bytes
    struct Item { size_t local; uint32_t csize, size, crc; int method; };
    std::map<std::string, Item> items;
    uint32_t U32(size_t p) const { return (uint8_t)zip[p] | (uint8_t)zip[p + 1] << 8 | (uint8_t)zip[p + 2] << 16 | (uint32_t)(uint8_t)zip[p + 3] << 24; }
    uint32_t U16(size_t p) const { return (uint8_t)zip[p] | (uint8_t)zip[p + 1] << 8; }

    bool OpenZip(const std::string& path, std::string* err) {
        if (!ReadAll(path, zip, kMaxTotal)) return Fail(err, "Архив не читается или больше 64 МБ");
        if (zip.size() < 22) return Fail(err, "Это не архив ZenMap");
        size_t e = zip.size() - 22, stop = zip.size() > 65557 ? zip.size() - 65557 : 0;
        while (U32(e) != 0x06054b50) { if (e == stop) return Fail(err, "Это не архив ZenMap"); --e; }
        size_t count = U16(e + 10), p = U32(e + 16);
        if (count > kMaxFiles * 2) return Fail(err, "В архиве слишком много файлов");
        for (size_t i = 0; i < count; ++i) {
            if (p > zip.size() || zip.size() - p < 46 || U32(p) != 0x02014b50) return Fail(err, "Архив повреждён");
            size_t nl = U16(p + 28), skip = 46 + nl + U16(p + 30) + U16(p + 32);
            if (zip.size() - p < skip) return Fail(err, "Архив повреждён");
            std::string name = zip.substr(p + 46, nl);
            std::replace(name.begin(), name.end(), '\\', '/');   // written by old Compress-Archive versions
            if (U16(p + 8) & 1) return Fail(err, "Зашифрованные архивы не поддерживаются");
            if (!name.empty() && name.back() != '/') items[name] = {U32(p + 42), U32(p + 20), U32(p + 24), U32(p + 16), (int)U16(p + 10)};
            p += skip;
        }
        // the map may be inside one top-level folder
        if (!items.count(kManifest)) {
            std::string root;
            for (auto& [n, it] : items) {
                size_t s = n.find('/');
                if (s != std::string::npos && n.substr(s + 1) == kManifest) { if (!root.empty()) return Fail(err, "В архиве несколько карт"); root = n.substr(0, s + 1); }
            }
            if (root.empty()) return Fail(err, "В архиве нет manifest.json");
            std::map<std::string, Item> in;
            for (auto& [n, it] : items) if (n.rfind(root, 0) == 0) in[n.substr(root.size())] = it;
            items.swap(in);
        }
        return true;
    }
    bool Read(const std::string& name, std::string& out, size_t limit) const {
        if (!dir.empty()) { std::string p = name; std::replace(p.begin(), p.end(), '/', '\\'); return ReadAll(dir + "\\" + p, out, limit); }
        auto it = items.find(name);
        if (it == items.end()) return false;
        const Item& f = it->second;
        size_t p = f.local;
        if (f.size > limit || p > zip.size() || zip.size() - p < 30 || U32(p) != 0x04034b50) return false;
        p += 30 + U16(p + 26) + U16(p + 28);
        if (p > zip.size() || zip.size() - p < f.csize) return false;
        out.clear();
        if (f.method == 0) out = zip.substr(p, f.csize);
        else if (f.method == 8) {
            Inflate z{(const uint8_t*)zip.data() + p, f.csize, 0, 0, 0, out, f.size};
            if (!z.Run()) return false;
        } else return false;
        return out.size() == f.size && Crc32(out) == f.crc;
    }
};

// Compares every listed resource with its checksum.
bool Verify(const Package& pk, const MapInfo& m, uint64_t* bytes, std::string* err, std::map<std::string, std::string>* keep = nullptr) {
    uint64_t total = 0;
    for (auto& f : m.files) {
        std::string data;
        if (!pk.Read(f.path, data, kMaxFile)) return Fail(err, "Нет файла или он не читается: " + f.path);
        if (MapSha256(data) != f.sha256) return Fail(err, "Контрольная сумма не совпадает: " + f.path);
        total += data.size();
        if (total > kMaxTotal) return Fail(err, "Карта больше 64 МБ");
        if (keep) (*keep)[f.path] = std::move(data);
    }
    if (bytes) *bytes = total;
    return true;
}

// Decodes a PNG/JPG preview, scaled to fit 480x270.
bool DecodePreview(const std::string& data, MapInfo& m) {
    IWICImagingFactory* fac = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) return false;
    IWICStream* st = nullptr; IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr;
    IWICBitmapScaler* sc = nullptr; IWICFormatConverter* cv = nullptr;
    bool ok = false;
    UINT w = 0, h = 0;
    if (SUCCEEDED(fac->CreateStream(&st)) && SUCCEEDED(st->InitializeFromMemory((BYTE*)data.data(), (DWORD)data.size())) &&
        SUCCEEDED(fac->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr)) &&
        SUCCEEDED(fr->GetSize(&w, &h)) && w && h && w <= 8192 && h <= 8192) {
        double k = std::min({1.0, 480.0 / w, 270.0 / h});
        UINT tw = std::max(1u, (UINT)(w * k)), th = std::max(1u, (UINT)(h * k));
        if (SUCCEEDED(fac->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(fr, tw, th, WICBitmapInterpolationModeFant)) &&
            SUCCEEDED(fac->CreateFormatConverter(&cv)) &&
            SUCCEEDED(cv->Initialize(sc, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
            auto px = std::make_shared<std::vector<uint8_t>>(tw * th * 4);
            if (SUCCEEDED(cv->CopyPixels(nullptr, tw * 4, (UINT)px->size(), px->data()))) { m.previewRgba = px; m.previewW = tw; m.previewH = th; ok = true; }
        }
    }
    if (cv) cv->Release();
    if (sc) sc->Release();
    if (fr) fr->Release();
    if (dec) dec->Release();
    if (st) st->Release();
    fac->Release();
    return ok;
}

// ---------------------------------------------------------------- json helpers
std::string Str(const JVal& o, const char* k, size_t max) { const JVal* v = o.Get(k); return v && v->t == JVal::Str ? v->s.substr(0, max) : std::string(); }
bool Vec(const JVal& o, const char* k, float* out, int n, float lim) {
    const JVal* v = o.Get(k);
    if (!v || v->t != JVal::Arr || (int)v->a.size() < n) return false;
    for (int i = 0; i < n; ++i) if (v->a[i].t != JVal::Num) return false;
    for (int i = 0; i < n; ++i) out[i] = (float)std::clamp(v->a[i].n, (double)-lim, (double)lim);
    return true;
}
float Num(const JVal& o, const char* k, float def, float lo, float hi) { const JVal* v = o.Get(k); return v && v->t == JVal::Num ? (float)std::clamp(v->n, (double)lo, (double)hi) : def; }
bool Flag(const JVal& o, const char* k, bool def) { const JVal* v = o.Get(k); return v && v->t == JVal::Bool ? v->b : def; }
MapPose Pose(const JVal& o, const char* scaleKey) {
    MapPose p;
    p.hasPos = Vec(o, "pos", p.pos, 3, 5000.f);
    p.hasRot = Vec(o, "rot", p.rot, 3, 3600.f);
    p.hasScale = Vec(o, scaleKey, p.scale, 3, 1000.f);
    return p;
}

std::mutex g_mtx;
MapList g_list = std::make_shared<const std::vector<MapInfo>>();
std::atomic<int> g_jobs{0};
std::mutex g_work;   // one file operation at a time

template <class F> void Async(F f) {
    ++g_jobs;
    std::thread([f] {
        {
            std::lock_guard<std::mutex> lk(g_work);
            HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            f();
            auto l = std::make_shared<const std::vector<MapInfo>>(MapScan(true));
            { std::lock_guard<std::mutex> lk2(g_mtx); g_list = l; }
            if (SUCCEEDED(co)) CoUninitialize();
        }
        --g_jobs;
    }).detach();
}

} // namespace

std::string MapSha256(const std::string& data) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    unsigned char d[32];
    bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0;
    BCRYPT_HASH_HANDLE h = nullptr;
    ok = ok && BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) >= 0 &&
         BCryptHashData(h, (PUCHAR)data.data(), (ULONG)data.size(), 0) >= 0 && BCryptFinishHash(h, d, sizeof d, 0) >= 0;
    if (h) BCryptDestroyHash(h);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) return {};
    std::string o;
    char b[3];
    for (unsigned char c : d) { snprintf(b, sizeof b, "%02x", c); o += b; }
    return o;
}

std::string MapsFolder() { return g_baseDir + "maps\\"; }

std::string MapsGameBuild() {
    static std::string cached;
    static std::once_flag once;
    std::call_once(once, [] {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(W(g_baseDir + "..\\*_Data").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        std::string t;
        if (ReadAll(g_baseDir + "..\\" + Utf8Path(fd.cFileName) + "\\boot.config", t, 1 << 16)) {
            size_t p = t.find("build-guid=");
            if (p != std::string::npos) { p += 11; size_t e = p; while (e < t.size() && isxdigit((unsigned char)t[e])) ++e; cached = Lower(t.substr(p, e - p)); }
        }
        FindClose(h);
    });
    return cached;
}

bool MapParseManifest(const std::string& json, MapInfo& m, std::string* err) {
    JVal r;
    JParser ps{json.data(), json.data() + json.size(), {}};
    if (!ps.Value(r)) return Fail(err, "manifest.json: " + ps.err);
    if (r.t != JVal::Obj) return Fail(err, "manifest.json: ожидался объект");
    const JVal* fmt = r.Get("zenmap");
    if (!fmt || fmt->t != JVal::Num) return Fail(err, "manifest.json: это не карта ZenMap");
    if (fmt->n != 1) return Fail(err, "Формат карты новее, чем поддерживает этот ZenClient");
    m.id = Str(r, "id", 64); m.name = Str(r, "name", 80); m.author = Str(r, "author", 80);
    m.version = Str(r, "version", 24); m.description = Str(r, "description", 600); m.preview = Str(r, "preview", 120);
    if (std::string l = Str(r, "layout", 120); !l.empty()) m.layout = l;
    if (!GoodId(m.id)) return Fail(err, "manifest.json: неверный id (a-z, 0-9, - и _, от 2 до 40 символов)");
    if (m.name.empty()) return Fail(err, "manifest.json: не указано название");
    if (m.version.empty()) return Fail(err, "manifest.json: не указана версия");
    if (const JVal* g = r.Get("game"); g && g->t == JVal::Obj)
        if (const JVal* b = g->Get("builds"); b && b->t == JVal::Arr) for (auto& x : b->a) if (x.t == JVal::Str && x.s != "*") m.builds.push_back(Lower(x.s));
    const JVal* f = r.Get("files");
    if (!f || f->t != JVal::Obj || f->o.empty()) return Fail(err, "manifest.json: нет списка files");
    if (f->o.size() > kMaxFiles) return Fail(err, "manifest.json: слишком много файлов");
    bool layout = false, preview = m.preview.empty();
    for (auto& [p, h] : f->o) {
        if (!GoodPath(p) || p == kManifest) return Fail(err, "manifest.json: недопустимый путь «" + p.substr(0, 80) + "»");
        if (h.t != JVal::Str || h.s.size() != 64 || h.s.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
            return Fail(err, "manifest.json: неверная контрольная сумма для " + p);
        m.files.push_back({p, Lower(h.s)});
        layout |= p == m.layout; preview |= p == m.preview;
    }
    if (!layout) return Fail(err, "manifest.json: в files нет " + m.layout);
    if (!preview) return Fail(err, "manifest.json: в files нет " + m.preview);
    if (const JVal* d = r.Get("dependencies"); d && d->t == JVal::Arr)
        for (auto& x : d->a) {
            if (x.t != JVal::Obj) continue;
            MapDep dep{Str(x, "id", 64), Str(x, "version", 24)};
            if (!GoodId(dep.id) || dep.id == m.id) return Fail(err, "manifest.json: неверная зависимость");
            m.deps.push_back(dep);
        }
    return true;
}

bool MapParseLayout(const std::string& json, MapLayout& out, std::string* err) {
    JVal r;
    JParser ps{json.data(), json.data() + json.size(), {}};
    if (!ps.Value(r)) return Fail(err, "layout.json: " + ps.err);
    if (r.t != JVal::Obj) return Fail(err, "layout.json: ожидался объект");
    out.fromPlayer = Str(r, "origin", 16) == "player";
    Vec(r, "offset", out.offset, 3, 5000.f);
    auto arr = [&](const char* k) -> const std::vector<JVal>& { static const std::vector<JVal> none; const JVal* v = r.Get(k); return v && v->t == JVal::Arr ? v->a : none; };
    static const struct { const char* n; int t; } shapes[] = {{"sphere", 0}, {"capsule", 1}, {"cylinder", 2}, {"box", 3}, {"plane", 4}, {"quad", 5}};
    size_t i = 0;
    for (auto& v : arr("objects")) {
        ++i;
        MapObject o;
        std::string s = v.t == JVal::Obj ? Str(v, "shape", 16) : std::string();
        bool known = false;
        for (auto& sh : shapes) if (s == sh.n) { o.shape = sh.t; known = true; }
        if (!known) return Fail(err, "layout.json: objects[" + std::to_string(i) + "]: неизвестная форма «" + s + "»");
        o.pose = Pose(v, "size");
        if (!o.pose.hasPos) return Fail(err, "layout.json: objects[" + std::to_string(i) + "]: нет pos");
        Vec(v, "color", o.color, 3, 1.f);
        o.collider = Flag(v, "collider", true);
        o.navBlock = Flag(v, "navBlock", false);
        out.objects.push_back(o);
    }
    for (auto& v : arr("clones")) {
        MapClone c;
        if (v.t == JVal::Obj) { c.source = Str(v, "source", 200); c.pose = Pose(v, "scale"); }
        if (c.source.empty() || !c.pose.hasPos) return Fail(err, "layout.json: clones: нужны source и pos");
        out.clones.push_back(c);
    }
    for (auto& v : arr("moves")) {
        MapEdit e;
        if (v.t == JVal::Obj) { e.target = Str(v, "target", 200); e.pose = Pose(v, "scale"); }
        if (e.target.empty()) return Fail(err, "layout.json: moves: нужен target");
        out.moves.push_back(e);
    }
    for (auto& v : arr("hide")) if (v.t == JVal::Str && !v.s.empty()) out.hide.push_back(v.s.substr(0, 200));
    for (auto& v : arr("lights")) {
        MapLight l;
        if (v.t != JVal::Obj || !Vec(v, "pos", l.pos, 3, 5000.f)) return Fail(err, "layout.json: lights: нет pos");
        Vec(v, "color", l.color, 3, 1.f);
        l.range = Num(v, "range", 10.f, 0.1f, 200.f);
        l.intensity = Num(v, "intensity", 1.f, 0.f, 20.f);
        out.lights.push_back(l);
    }
    if (out.objects.size() > 2000 || out.clones.size() > 500 || out.moves.size() > 1000 || out.hide.size() > 1000 || out.lights.size() > 32)
        return Fail(err, "layout.json: слишком много объектов (до 2000 фигур, 500 копий, 32 источников света)");
    if (const JVal* e = r.Get("environment"); e && e->t == JVal::Obj) {
        if (const JVal* f = e->Get("fog"); f && f->t == JVal::Bool) { out.hasFog = true; out.fog = f->b; }
        Vec(*e, "fogColor", out.fogColor, 3, 1.f);
        out.fogStart = Num(*e, "fogStart", 5.f, 0.f, 1000.f);
        out.fogEnd = std::max(out.fogStart + 0.1f, Num(*e, "fogEnd", 40.f, 0.1f, 2000.f));
        out.hasAmbient = Vec(*e, "ambient", out.ambient, 3, 2.f);
    }
    out.hasSpawn = Vec(r, "spawn", out.spawn, 3, 5000.f);
    if (out.objects.empty() && out.clones.empty() && out.moves.empty() && out.hide.empty() && out.lights.empty() && !out.hasFog && !out.hasAmbient && !out.hasSpawn)
        return Fail(err, "layout.json: карта ничего не меняет");
    return true;
}

static bool CheckLayout(const Package& pk, const MapInfo& m, std::string* err) {
    std::string text;
    MapLayout l;
    return pk.Read(m.layout, text, kMaxFile) ? MapParseLayout(text, l, err) : Fail(err, "Нет файла " + m.layout);
}

std::vector<MapInfo> MapScan(bool previews) {
    std::vector<MapInfo> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(W(MapsFolder() + "*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::string dir = Utf8Path(fd.cFileName);
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || dir[0] == '.') continue;
        MapInfo m;
        Package pk;
        pk.dir = MapsFolder() + dir;
        std::string text;
        if (!pk.Read(kManifest, text, 1 << 20)) m.problem = "Нет manifest.json";
        else if (!MapParseManifest(text, m, &m.problem)) {}
        else if (m.id != dir) m.problem = "Папка должна называться «" + m.id + "»";
        else if (!Verify(pk, m, &m.bytes, &m.problem) || !CheckLayout(pk, m, &m.problem)) m.status = MapStatus::Corrupt;
        else {
            m.status = MapStatus::Ok;
            if (!m.builds.empty() && std::find(m.builds.begin(), m.builds.end(), MapsGameBuild()) == m.builds.end()) {
                m.status = MapStatus::Incompatible;
                m.problem = "Карта сделана для другой сборки игры";
            }
            if (previews && !m.preview.empty() && pk.Read(m.preview, text, 8 << 20)) DecodePreview(text, m);
        }
        if (m.name.empty()) m.name = dir;
        if (m.status == MapStatus::Invalid) m.id = dir;
        out.push_back(std::move(m));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    // dependencies; repeated so that a chain with a missing link is reported on every level
    for (bool again = true; again;) {
        again = false;
        for (auto& m : out) {
            if (m.status != MapStatus::Ok) continue;
            for (auto& d : m.deps) {
                auto it = std::find_if(out.begin(), out.end(), [&](const MapInfo& x) { return x.id == d.id; });
                if (it != out.end() && it->status == MapStatus::Ok && CompareVersions(it->version, d.version) >= 0) continue;
                m.status = MapStatus::MissingDeps;
                m.problem = "Нужна карта «" + d.id + "»" + (d.version.empty() ? "" : " версии " + d.version + " или новее");
                again = true;
                break;
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const MapInfo& a, const MapInfo& b) { return a.name < b.name; });
    return out;
}

bool MapInstall(const std::string& path, std::string* id, std::string* err) {
    Package pk;
    size_t sl = path.find_last_of("\\/");
    if (sl != std::string::npos && Lower(path.substr(sl + 1)) == kManifest) pk.dir = path.substr(0, sl);
    else if (!pk.OpenZip(path, err)) return false;
    std::string manifest;
    if (!pk.Read(kManifest, manifest, 1 << 20)) return Fail(err, "manifest.json не читается");
    MapInfo m;
    std::map<std::string, std::string> data;
    if (!MapParseManifest(manifest, m, err) || !Verify(pk, m, nullptr, err, &data) || !CheckLayout(pk, m, err)) return false;
    // Unpacked next to the final place and renamed at the end: an interrupted import never leaves half a map.
    // Only files listed in the manifest are written.
    CreateDirectoryW(W(MapsFolder()).c_str(), nullptr);
    std::string tmp = MapsFolder() + ".new-" + std::to_string(GetTickCount64()), dst = MapsFolder() + m.id, old = MapsFolder() + ".old-" + std::to_string(GetTickCount64());
    bool ok = CreateDirectoryW(W(tmp).c_str(), nullptr) && WriteAll(tmp + "\\" + kManifest, manifest);
    for (auto it = data.begin(); ok && it != data.end(); ++it) {
        std::string p = it->first;
        for (size_t s = p.find('/'); s != std::string::npos; s = p.find('/', s + 1)) { p[s] = '\\'; CreateDirectoryW(W(tmp + "\\" + p.substr(0, s)).c_str(), nullptr); }
        ok = WriteAll(tmp + "\\" + p, it->second);
    }
    if (!ok) { DeleteTree(W(tmp)); return Fail(err, "Не удалось записать файлы карты"); }
    bool had = IsDir(dst);
    if (had && !MoveFileW(W(dst).c_str(), W(old).c_str())) { DeleteTree(W(tmp)); return Fail(err, "Старая версия карты занята другой программой"); }
    if (!MoveFileW(W(tmp).c_str(), W(dst).c_str())) {
        if (had) MoveFileW(W(old).c_str(), W(dst).c_str());
        DeleteTree(W(tmp));
        return Fail(err, "Не удалось установить карту");
    }
    if (had) DeleteTree(W(old));
    if (id) *id = m.id;
    LOG("map installed: %s %s", m.id.c_str(), m.version.c_str());
    return true;
}

bool MapDelete(const std::string& id, std::string* err) {
    if (id.empty() || id[0] == '.' || id.find_first_of("\\/:") != std::string::npos || !IsDir(MapsFolder() + id)) return Fail(err, "Карта не найдена");
    if (!DeleteTree(W(MapsFolder() + id))) return Fail(err, "Не удалось удалить все файлы карты");
    LOG("map removed: %s", id.c_str());
    return true;
}

bool MapLoadLayout(const std::string& id, MapLayout& out, std::string* err) {
    if (!GoodId(id)) return Fail(err, "Карта не найдена");
    for (auto& m : MapScan(false)) {
        if (m.id != id) continue;
        if (m.status != MapStatus::Ok) return Fail(err, m.problem);
        Package pk;
        pk.dir = MapsFolder() + id;
        std::string text;
        if (!pk.Read(m.layout, text, kMaxFile)) return Fail(err, "Нет файла " + m.layout);
        out = MapLayout{};
        out.id = id; out.name = m.name;
        return MapParseLayout(text, out, err);
    }
    return Fail(err, "Карта не найдена");
}

MapList MapsGet() { std::lock_guard<std::mutex> lk(g_mtx); return g_list; }
bool MapsBusy() { return g_jobs > 0; }
void MapsRefresh() { Async([] {}); }
void MapsImport(const std::string& path) {
    Async([path] {
        std::string id, err;
        if (MapInstall(path, &id, &err)) Toast("Карта установлена: " + id, TK_Success, TC_Maps);
        else Toast("Карта не установлена. " + err, TK_Error, TC_Maps);
    });
}
void MapsRemove(const std::string& id) {
    Async([id] {
        std::string err;
        if (MapDelete(id, &err)) Toast("Карта удалена: " + id, TK_Info, TC_Maps); else Toast(err, TK_Error, TC_Maps);
    });
}
