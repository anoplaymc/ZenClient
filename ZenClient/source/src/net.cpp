#include "net.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace net {
Shared g_net;

// ---------------------------------------------------------------- bytes
void Writer::Str(const std::string& t) {
    const size_t n = std::min<size_t>(t.size(), 255);
    U8((uint8_t)n); s.append(t, 0, n);
}
void Reader::Raw(void* p, size_t n) {
    if (!ok || s.size() - at < n) { ok = false; memset(p, 0, n); return; }
    memcpy(p, s.data() + at, n); at += n;
}
float Reader::F() {
    float v = 0; Raw(&v, 4);
    if (!(v > -1e6f && v < 1e6f)) { ok = false; return 0; }
    return v;
}
std::string Reader::Str() {
    const size_t n = U8();
    if (!ok || s.size() - at < n) { ok = false; return {}; }
    std::string t = s.substr(at, n); at += n;
    return t;
}
std::string CleanText(const std::string& t, size_t most) {
    std::string o; size_t chars = 0;
    for (size_t i = 0; i < t.size() && chars < most;) {
        const unsigned char c = (unsigned char)t[i];
        const int n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        bool fine = n > 0 && i + n <= t.size();
        for (int k = 1; fine && k < n; ++k) fine = ((unsigned char)t[i + k] & 0xC0) == 0x80;
        if (!fine) { ++i; continue; }
        uint32_t u = n == 1 ? c : n == 2 ? c & 0x1F : n == 3 ? c & 0x0F : c & 0x07;
        for (int k = 1; k < n; ++k) u = u << 6 | ((unsigned char)t[i + k] & 0x3F);
        // control characters, and those that turn the direction of the text around or are not seen at all
        const bool shut = u < 0x20 || (u >= 0x7F && u < 0xA0) || (u >= 0x200B && u <= 0x200F) || (u >= 0x2028 && u <= 0x202E) || (u >= 0x2060 && u <= 0x206F) || u == 0xFEFF || (u >= 0xD800 && u < 0xE000);
        if (shut) { if ((u == '\n' || u == '\t') && !o.empty() && o.back() != ' ') { o += ' '; ++chars; } }
        else { o.append(t, i, n); ++chars; }
        i += n;
    }
    size_t a = o.find_first_not_of(' '), b = o.find_last_not_of(' ');
    return a == std::string::npos ? std::string() : o.substr(a, b - a + 1);
}

// ---------------------------------------------------------------- the code of a room
// Rooms of Steam differ in the lower 32 bits only: seven signs, and one more that finds a slip of the finger.
static const char kSigns[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
static constexpr uint64_t kUsual = 0x01860000ull;
static int SumOf(uint32_t v) { uint32_t h = v * 2654435761u; return (int)(h >> 27); }
std::string CodeOf(Id room) {
    if (room >> 32 != kUsual) return {};
    const uint32_t v = (uint32_t)room; std::string s;
    for (int i = 6; i >= 0; --i) s += kSigns[(v >> (i * 5)) & 31];
    s += kSigns[SumOf(v)];
    return s.substr(0, 4) + "-" + s.substr(4);
}
Id RoomOf(const std::string& code) {
    uint64_t v = 0; int n = 0, last = 0;
    for (char c : code) {
        if (c == '-' || c == ' ') continue;
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if (c == 'O') c = '0'; if (c == 'I' || c == 'L') c = '1';
        const char* p = c ? strchr(kSigns, c) : nullptr;
        if (!p || n == 8) return 0;
        if (n < 7) v = v << 5 | (uint64_t)(p - kSigns); else last = (int)(p - kSigns);
        ++n;
    }
    if (n != 8 || v > 0xFFFFFFFFull || v == 0 || SumOf((uint32_t)v) != last) return 0;
    return kUsual << 32 | v;
}

// ---------------------------------------------------------------- movement
static float Turn(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
void Track::Push(double now, uint32_t sent, P3 p, float yaw) {
    if (began) { const int32_t d = (int32_t)(sent - last); if (d <= 0) return; clock += d / 1000.0; } else clock = 0;
    last = sent;
    const double took = now - clock;
    if (!began) { began = true; fast = took; late = 0; lag = took + kDelay; }
    fast = std::min(took, fast + 0.0005);                                        // creeps back: the clocks of two computers do not run quite alike
    late = std::min(std::max(took - fast, late * 0.985), 0.35);                  // how late the late ones are
    const double want = fast + kDelay + late;
    if (std::fabs(want - lag) > 1) lag = want; else lag += std::clamp(want - lag, -0.003, 0.006);      // time runs a little slower or faster, nothing jumps
    if (!s.empty()) {
        const float way = world::Dist(s.back().p, p), dt = (float)(clock - s.back().t);
        if (way > 3.f && way > 40.f * dt) s.clear();                             // a jump is shown as a jump
        else if (dt > 0.6f) { const S was = s.back(); s.clear(); s.push_back({clock - 0.1, was.p, was.yaw}); }     // stood still: no slow slide
    }
    s.push_back({clock, p, yaw});
    while (s.size() > 32) s.pop_front();
}
void Glide::To(P3& p, float& y, float dt) {
    if (on) {
        const float jump = world::Dist(want, p);
        if (jump > 3.5f) { off = {}; turn = 0; }
        else if (jump > 1.6f * pace * dt + 0.03f) {                                // more than the usual step: the rest of it comes little by little
            const float k = 1 - pace * dt / jump; off = {off.x + (want.x - p.x) * k, off.y + (want.y - p.y) * k, off.z + (want.z - p.z) * k}; turn = Turn(turn + yaw - y);
        }
        if (dt > 0) pace += (std::min(jump / dt, 40.f) - pace) * std::min(1.f, dt * 5);
        if (world::Dist(off, {}) > 3.5f) { off = {}; turn = 0; }
    }
    on = true; want = p; yaw = y;
    const float k = std::exp(-9.f * dt); off = {off.x * k, off.y * k, off.z * k}; turn *= k;
    p = {p.x + off.x, p.y + off.y, p.z + off.z}; y += turn;
}
bool Track::At(double now, P3& p, float& yaw) const {
    if (s.empty()) return false;
    const double t = now - lag;
    if (t <= s.front().t) { p = s.front().p; yaw = s.front().yaw; return true; }
    for (size_t i = 1; i < s.size(); ++i) if (t < s[i].t) {
        const S &a = s[i - 1], &b = s[i]; const float k = (float)((t - a.t) / (b.t - a.t));
        p = {a.p.x + (b.p.x - a.p.x) * k, a.p.y + (b.p.y - a.p.y) * k, a.p.z + (b.p.z - a.p.z) * k};
        yaw = a.yaw + Turn(b.yaw - a.yaw) * k;
        return true;
    }
    p = s.back().p; yaw = s.back().yaw;
    return true;
}
float Track::Speed() const {
    if (s.size() < 2) return 0;
    const S &b = s.back(), &a = s[s.size() >= 5 ? s.size() - 5 : 0];
    return b.t - a.t < 0.02 ? 0.f : (float)(std::hypot(b.p.x - a.p.x, b.p.z - a.p.z) / (b.t - a.t));
}

// ---------------------------------------------------------------- the messages
enum Msg { MS_Hello = 1, MS_Pose, MS_Chat, MS_Ping, MS_Start, MS_Stop, MS_Ready, MS_Event, MS_Foes, MS_Beat, MS_Echo, MS_Want };
static constexpr size_t kMostLog = 4000, kMostWaiting = 4000;

static void Put(Writer& w, const Event& e) {
    w.U64(e.uid); w.U8((uint8_t)e.kind); w.U16((uint16_t)e.idx); w.F(e.v); w.P(e.p);
    for (float f : e.q) w.F(f);
    w.Str(e.name);
}
static bool Get(Reader& r, Event& e) {
    e.uid = r.U64(); e.kind = r.U8(); e.idx = r.U16(); e.v = r.F(); e.p = r.P();
    for (float& f : e.q) f = r.F();
    e.name = CleanText(r.Str(), 80);
    return r.ok && e.kind < WE_Count;
}

static uint32_t Ms(double now) { return (uint32_t)(uint64_t)(now * 1000); }
void Session::All(const std::string& d, bool sure) { for (auto& [k, m] : members) if (m.fits) { wire.Send(k, d, sure); ++sent; } }
void Session::Chat(const std::string& text) {
    const std::string t = CleanText(text, 160);
    if (t.empty()) return;
    Writer w; w.U8(MS_Chat); w.Str(t); All(w.s, true);
}
void Session::Ping(P3 p) { Writer w; w.U8(MS_Ping); w.P(p); All(w.s, true); }
void Session::Move(const Pose& p) {
    if (now - moveAt < 1.0 / kRate) return;
    moveAt = now;
    Writer w; w.U8(MS_Pose); w.U32(++moveSeq); w.U32(Ms(now)); w.U32(mine); w.P(p.p); w.F(p.yaw); w.U8(p.flags); w.U8(p.held); w.U8(p.day);
    All(w.s, false);
}
void Session::Foes(const FoeState (&f)[kFoes]) {
    if (!IsHost() || now - foeAt < 1.0 / kRate) return;
    foeAt = now;
    Writer w; w.U8(MS_Foes); w.U32(++foeSeq); w.U32(Ms(now)); w.U32(run.id);
    for (auto& x : f) { w.U8((uint8_t)(x.on | x.chase << 1 | x.busy << 2)); w.P(x.p); w.F(x.yaw); w.Str(x.anim); w.F(x.pace); w.U64(x.target); }
    for (auto& [k, m] : members) if (m.fits && m.ready && m.run == run.id) { wire.Send(k, w.s, false); ++sent; }
}
void Session::SendRun(Id to) {
    Writer w; w.U8(MS_Start); w.U32(run.id); w.I32(run.seed); w.U8((uint8_t)run.rules); w.U8((uint8_t)std::min<size_t>(run.prefs.size(), 60));
    for (size_t i = 0; i < run.prefs.size() && i < 60; ++i) { w.Str(run.prefs[i].first); w.I32(run.prefs[i].second); }
    wire.Send(to, w.s, true); ++sent;
}
void Session::Begin(const Run& r) {
    if (!IsHost()) return;
    run = r; log.clear(); known.clear(); waiting.clear();
    for (auto& [k, m] : members) { m.ready = false; if (m.fits) SendRun(k); }
}
void Session::Stop() {
    if (IsHost() && run.id) { Writer w; w.U8(MS_Stop); w.U32(run.id); All(w.s, true); }
    run = {}; mine = 0; log.clear(); known.clear(); waiting.clear();
}
void Session::Ready(uint32_t id) {
    const bool fresh = id && id == run.id;
    mine = id;
    Writer w; w.U8(MS_Ready); w.U32(id); All(w.s, true);
    if (!fresh) { waiting.clear(); return; }
    // The house starts as new. What has happened in the meantime is here already, what is missing the host tells.
    for (auto& [from, e] : waiting) if (!known.count(e.uid)) Keep(e);
    waiting.clear();
    for (auto& e : log) notes.push_back({NK_Event, 0, {}, {}, e});
    if (!IsHost()) { Writer q; q.U8(MS_Want); q.U32(id); wire.Send(wire.Host(), q.s, true); ++sent; }
}
void Session::Keep(const Event& e) {
    known.insert(e.uid);
    if (e.kind == WE_Escape || e.kind == WE_Wake || e.kind == WE_Caught || e.kind == WE_Noise) return;
    if (e.kind == WE_Call && (e.idx < 0 || e.idx >= kCallCount || !kCalls[e.idx].stays)) return;
    // only the last word about a door or a flag is worth keeping
    if (e.kind == WE_Door || e.kind == WE_Flag) log.erase(std::remove_if(log.begin(), log.end(), [&](auto& x) { return x.kind == e.kind && x.idx == e.idx && world::Dist(x.p, e.p) < 0.3f; }), log.end());
    if (log.size() < kMostLog) log.push_back(e);
}
void Session::Tell(Event e) {
    if (!run.id || mine != run.id) return;
    e.uid = (wire.Me() & 0xFFFFFFFFull) << 32 | ++count;
    e.name = CleanText(e.name, 80);
    Keep(e);
    Writer w; w.U8(MS_Event); w.U32(run.id); Put(w, e);
    All(w.s, true);
}
void Session::SendLog(Id to) {
    for (auto& e : log) { Writer w; w.U8(MS_Event); w.U32(run.id); Put(w, e); wire.Send(to, w.s, true); ++sent; }
}
void Session::Take(const Event& e, Id from) {
    if (known.count(e.uid)) return;
    if (mine != run.id) { if (waiting.size() < kMostWaiting) waiting.push_back({from, e}); return; }
    Keep(e);
    notes.push_back({NK_Event, from, {}, {}, e});
}

void Session::Read(const Packet& p) {
    auto it = members.find(p.from);
    if (it == members.end()) { ++bad; return; }                 // not of this room
    Member& m = it->second; const bool fromHost = p.from == wire.Host();
    m.seen = now; ++got;
    Reader r(p.data);
    const int type = r.U8();
    if (type == MS_Hello) {
        const int proto = r.U16(); Look k; std::string ver = CleanText(r.Str(), 24), nick = CleanText(r.Str(), 32);
        const uint32_t in = r.U32(); const bool ready = r.U8() != 0;
        k.shape = r.U8(); for (auto& c : k.col) c = r.U8();
        if (proto != kProto) {                                  // the rest of the message can be anything
            if (m.fits || !m.hello) { m.fits = false; m.hello = true; m.version = r.ok ? ver : ""; notes.push_back({NK_Version, p.from, m.version}); }
            return;
        }
        if (!r.ok) { ++bad; return; }
        const bool first = !m.hello;
        m.hello = m.fits = true; m.version = ver; m.look = k; m.run = in; m.ready = ready;
        if (!nick.empty()) m.name = nick;
        if (first) { m.helloAt = -10; notes.push_back({NK_Joined, p.from}); if (IsHost() && run.id) SendRun(p.from); }
        return;
    }
    if (!m.fits) return;
    switch (type) {
    case MS_Pose: {
        const uint32_t seq = r.U32(), sent = r.U32(), in = r.U32(); Pose q; q.p = r.P(); q.yaw = r.F(); q.flags = r.U8(); q.held = r.U8(); q.day = r.U8();
        if (!r.End()) { ++bad; return; }
        if (m.hasPose && (int32_t)(seq - m.seq) <= 0) return;   // an old one that was late
        m.seq = seq; m.hasPose = true; m.pose = q; m.run = in;
        m.track.Push(now, sent, q.p, q.yaw);
        break;
    }
    case MS_Chat: {
        const std::string t = CleanText(r.Str(), 160);
        if (!r.End() || t.empty()) { ++bad; return; }
        m.chatN = std::max(0.f, m.chatN - (float)(now - m.chatT)); m.chatT = now;
        if (m.chatN > 6) return;                                // a flood
        m.chatN += 1; notes.push_back({NK_Chat, p.from, t});
        break;
    }
    case MS_Ping: {
        const P3 q = r.P(); if (!r.End()) { ++bad; return; }
        m.chatN = std::max(0.f, m.chatN - (float)(now - m.chatT)); m.chatT = now;
        if (m.chatN > 6) return;
        m.chatN += 1; Note n; n.kind = NK_Ping; n.who = p.from; n.p = q; notes.push_back(n);
        break;
    }
    case MS_Start: {
        Run q; q.id = r.U32(); q.seed = r.I32(); q.rules = r.U8() & RB_All; const int n = r.U8();
        for (int i = 0; i < n && r.ok; ++i) { std::string k = r.Str(); int v = r.I32(); for (int j = 0; j < kRunPrefCount; ++j) if (k == kRunPrefs[j]) q.prefs.push_back({k, v}); }     // nothing else can be set from outside
        if (!r.End() || !q.id) { ++bad; return; }
        if (!fromHost) return;
        if (q.id == run.id) return;
        run = q; log.clear(); known.clear(); waiting.clear(); foesAt = -10; foeSeen = 0;
        for (auto& t : foeTrack) t.Clear();
        notes.push_back({NK_Start, p.from});
        break;
    }
    case MS_Stop: if (const uint32_t id = r.U32(); fromHost && r.End() && id == run.id) { run = {}; log.clear(); known.clear(); waiting.clear(); foesAt = -10; notes.push_back({NK_Stop, p.from}); } break;
    case MS_Ready: { const uint32_t id = r.U32(); if (!r.End()) { ++bad; return; } m.run = id; m.ready = id != 0; m.track.Clear(); if (id && id == run.id) notes.push_back({NK_Ready, p.from}); break; }
    case MS_Event: {
        const uint32_t id = r.U32(); Event e;
        if (!Get(r, e) || !r.End()) { ++bad; return; }
        if (!run.id || id != run.id) return;
        if (!fromHost) {                                        // the host can send the whole log at once
            m.eventN = std::max(0.f, m.eventN - 40.f * (float)(now - m.eventT)); m.eventT = now;
            if (m.eventN > 200) return;
            m.eventN += 1;
        }
        Take(e, p.from);
        break;
    }
    case MS_Foes: {
        const uint32_t seq = r.U32(), sent = r.U32(), id = r.U32(); FoeState f[kFoes];
        for (auto& x : f) { const int b = r.U8(); x.on = b & 1; x.chase = b & 2; x.busy = b & 4; x.p = r.P(); x.yaw = r.F(); x.anim = CleanText(r.Str(), 60); x.pace = std::clamp(r.F(), -10.f, 10.f); x.target = r.U64(); }
        if (!r.End()) { ++bad; return; }
        if (!fromHost || id != run.id || (foeSeen && (int32_t)(seq - foeSeen) <= 0)) return;
        foeSeen = seq; foesAt = now;
        for (int i = 0; i < kFoes; ++i) { if (!f[i].on) foeTrack[i].Clear(); else foeTrack[i].Push(now, sent, f[i].p, f[i].yaw); foes[i] = f[i]; }
        break;
    }
    case MS_Beat: { const uint32_t t = r.U32(); if (!r.End()) { ++bad; return; } Writer w; w.U8(MS_Echo); w.U32(t); wire.Send(p.from, w.s, false); ++sent; break; }
    case MS_Echo: {
        const uint32_t t = r.U32(); if (!r.End()) { ++bad; return; }
        const float ms = (float)(uint32_t)((uint32_t)(uint64_t)(now * 1000) - t);
        if (ms < 5000) m.ping = m.ping < 0 ? ms : m.ping + (ms - m.ping) * 0.3f;
        break;
    }
    case MS_Want: if (const uint32_t id = r.U32(); r.End() && IsHost() && id == run.id) { m.run = id; m.ready = true; SendLog(p.from); } break;
    default: ++bad;
    }
}

void Session::Tick(double t) {
    now = t;
    const Id h = wire.Host();
    if (!h) { if (host) Close(); return; }
    // ---- who is here
    const std::vector<Id> list = wire.Members();
    for (Id id : list) if (id != wire.Me() && !members.count(id)) { Member m; m.id = id; m.name = CleanText(wire.NameOf(id), 32); m.seen = now; members[id] = m; }
    for (auto it = members.begin(); it != members.end();) {
        if (std::find(list.begin(), list.end(), it->first) != list.end()) { ++it; continue; }
        Note n; n.kind = NK_Left; n.who = it->first; n.text = it->second.name; notes.push_back(n);
        it = members.erase(it);
    }
    if (host && host != h) { for (auto& t : foeTrack) t.Clear(); foesAt = -10; foeSeen = 0; foeSeq = 0; notes.push_back({NK_Host, h}); }
    host = h;
    // ---- hello until it is answered, then the time of the way there and back
    for (auto& [k, m] : members) {
        if (now - m.helloAt >= (m.hello ? 30.0 : 1.5)) {
            m.helloAt = now;
            Writer w; w.U8(MS_Hello); w.U16(kProto); w.Str(version); w.Str(name); w.U32(mine); w.U8(mine != 0); w.U8(look.shape); for (uint8_t c : look.col) w.U8(c);
            wire.Send(k, w.s, true); ++sent;
        }
        if (m.hello && m.fits && now - m.beatAt >= kBeat) { m.beatAt = now; Writer w; w.U8(MS_Beat); w.U32((uint32_t)(uint64_t)(now * 1000)); wire.Send(k, w.s, false); ++sent; }
    }
    Packet p;
    for (int i = 0; i < 6000 && wire.Take(p); ++i) Read(p);
}
void Session::Close() {
    members.clear(); run = {}; mine = 0; log.clear(); known.clear(); waiting.clear(); host = 0; foesAt = -10; foeSeen = 0;
    for (auto& t : foeTrack) t.Clear();
}

// ---------------------------------------------------------------- what is shared
// Checked against the classes of Granny Legacy (Unity 2022.3.62): the method makes the change, the field tells that it has been made.
const FlagDef kFlags[] = {
    // ---- the front door
    {"HandlePuzzles", "PlankHit", 'n', "HitPlankDoor", nullptr, nullptr},
    {"HandlePuzzles", "UsedPadlockKey", 'b', "UsePadlockKey", nullptr, nullptr},
    {"HandlePuzzles", "CutWire1", 'b', "CuttingWire1", nullptr, nullptr},
    {"HandlePuzzles", "CutWire2", 'b', "CuttingWire2", nullptr, nullptr},
    {"HandlePuzzles", "UsedCode", 'b', "UseCode", nullptr, nullptr},
    {"HandlePuzzles", "UsedBattery", 'b', "UseBattery", nullptr, nullptr},
    {"HandlePuzzles", "ScrewsSwitchEX", 'n', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "OpenedExLock", 'b', "ExtremeUnlock", nullptr, nullptr},
    // ---- the car
    {"HandlePuzzles", "PlacedEnginePart", 'b', "EnginePlace", nullptr, nullptr},
    {"HandlePuzzles", "SkruvEngine", 'n', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "PlacedCarBattery", 'b', "CarBatteryPlace", nullptr, nullptr},
    {"HandlePuzzles", "usedSparkPlug", 'b', "UseSparkplug", nullptr, nullptr},
    {"HandlePuzzles", "FuelMeter", 'n', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "TankFuelled", 'b', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "usedPadlockForPort", 'b', "UsePadlockKey2", nullptr, nullptr},
    {"HandlePuzzles", "openedPort", 'b', "OpenPort", nullptr, nullptr},
    {"HandlePuzzles", "UsedCarKey", 'b', "OpenTrunkCarKey", nullptr, nullptr},
    // ---- the robot
    {"HandlePuzzles", "usedElecKey", 'b', "UseElecKey", nullptr, nullptr},
    {"HandlePuzzles", "fuseInPlace", 'b', "PlaceFusePanel", nullptr, nullptr},
    {"HandlePuzzles", "RechargedSites", 'n', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "PlacedUSB", 'b', "PlaceUSB", nullptr, nullptr},
    {"HandlePuzzles", "IsRecharging", 'b', "StartRecharging", nullptr, nullptr},
    // ---- the cellar of the spiders
    {"HandlePuzzles", "SpiderCellarDone", 'b', "OpenHatchSpiderCellar", nullptr, nullptr},
    {"HandlePuzzles", "WheelCrankPlaced", 'b', "WheelCrankRotate", nullptr, nullptr},
    {"HandlePuzzles", "ScrewsPLSpiderCellar", 'n', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "PlacedStick", 'b', "WoodenStickPlaced", nullptr, nullptr},
    {"HandlePuzzles", "UsedChainCutter", 'b', "CutChains", nullptr, nullptr},
    {"HandlePuzzles", "UsedRustyPadlock", 'b', "UseRustyPadlock", nullptr, nullptr},
    {"HandlePuzzles", "OpenedIronDoors", 'b', "OpenIronDoors", nullptr, nullptr},
    // ---- the hiding places of the things
    {"HandlePuzzles", "UsedWPKey", 'b', "UseWPKey", nullptr, nullptr},
    {"HandlePuzzles", "UsedSafeKey", 'b', "OpenSafe", nullptr, nullptr},
    {"HandlePuzzles", "usedPlayhouseKey", 'b', "UsePlayhouse", nullptr, nullptr},
    {"HandlePuzzles", "UsedSpecialKey", 'b', "UseSpecialKey", nullptr, nullptr},
    {"HandlePuzzles", "usedRemote", 'b', "OpenRemote", nullptr, nullptr},
    {"HandlePuzzles", "PlacedMelon", 'b', "PlaceMelon", nullptr, nullptr},
    {"HandlePuzzles", "usedPlank", 'b', "PlacePlank", nullptr, nullptr},
    {"HandlePuzzles", "CutAtticWire", 'b', "CutAtticWires", nullptr, nullptr},
    {"HandlePuzzles", "BookPlaced", 'g', "PutBook", nullptr, nullptr},
    {"HandlePuzzles", "Cogwheel1", 'g', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "Cogwheel2", 'g', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "ScrewsOldHouse", 'n', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "Pic1", 'g', "PlaceP1", nullptr, nullptr},
    {"HandlePuzzles", "Pic2", 'g', "PlaceP2", nullptr, nullptr},
    {"HandlePuzzles", "Pic3", 'g', "PlaceP3", nullptr, nullptr},
    {"HandlePuzzles", "Pic4", 'g', "PlaceP4", nullptr, nullptr},
    {"HandlePuzzles", "P1", 'g', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "P2", 'g', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "P3", 'g', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "WinchHandleThere", 'g', nullptr, nullptr, nullptr},
    {"HandlePuzzles", "ValueWireY", 'v', nullptr, nullptr, "RotatingWinch"},
    {"HandlePuzzles", "ValueWinchZ", 'v', nullptr, nullptr, "RotatingWinch"},
    {"HandlePuzzles", "ScaleBarbWire", 'v', nullptr, nullptr, "RotatingWinch"},
    {"HandlePuzzles", "Tilling1", 'v', nullptr, nullptr, "RotatingWinch"},
    {"HandlePuzzles", "IsUpFully", 'b', nullptr, nullptr, nullptr},
    // ---- the rest of the house
    {"Elevator", "ClosedLift", 'b', "CloseElevator", "OpenElevator", nullptr},
    {"Sauna", "PutHandle", 'b', "HandleModify", "HandleModify", nullptr},
    {"Sauna", "Closed", 'b', "OpenDoor", "OpenDoor", nullptr},
    {"Sauna", "SwitchOn", 'b', "ModifySwitch", "ModifySwitch", nullptr},
    {"StealDoorHit", "Hit", 'b', "OpenIt", nullptr, nullptr},
    {"AtticSpider", "MeatGoes", 'b', "MeatIsThere", nullptr, nullptr},
    {"AtticSpider", "Died", 'b', "Dies", nullptr, nullptr},
    {"CrowManage", "Killed", 'b', "KillAssBird", nullptr, nullptr},
    {"EnemyController", "MomKilled", 'b', "MomShoot", nullptr, nullptr},
};
const int kFlagCount = (int)(sizeof kFlags / sizeof *kFlags);

const CallDef kCalls[] = {
    {"EnemyController", "GrannyDeathS", "GrannyKilled", false}, {"EnemyController", "GrandpaDeathS", "GrandpaKilled", false},      // told by features_pvp.inl, which has these two already
    {"EnemyController", "GrandpaDeathSBed", "GrandpaKilled", false}, {"EnemyController", "GrannyFrozeDeath", "GrannyKilled", false}, {"EnemyController", "GrandpaFrozeDeath", "GrandpaKilled", false},
    {"AI_Granny", "PepperHit", "PepperedEnemy", false}, {"AI_Grandpa", "PepperHit", "PepperedEnemy", false},
    {"AI_Granny", "ShootDart", "IsDying", false}, {"AI_Grandpa", "ShootDart", "IsDying", false}, {"AI_Granny", "FrozenEnemy", "IsDying", false}, {"AI_Grandpa", "FrozenEnemy", "IsDying", false}, {"AI_MomSpider", "HitMom", "IsHit", false},
    {"Elevator", "AttemptUseElevator", nullptr, false}, {"Elevator", "DownNow", nullptr, false}, {"PushSecretDoorTrigger", "ClickButton", nullptr, true}, {"HandlePuzzles", "PullBookshelf", nullptr, true},
    {"CrowManage", "FillPlate", nullptr, true}, {"PrisondoorGranny", "GrannySmackDoor", nullptr, true}, {"AtticDoorManage", "OpenDoor", nullptr, false}, {"BackdoorManage", "OpenDoor", nullptr, false},
    {"MonitorSubBasement", "HitSwitch", nullptr, true}, {"PlankFall", "BreakPlank", nullptr, true}, {"GuillotineAnim", "Start1", nullptr, false}, {"ChargeBulb", "ZapIT", nullptr, true},
};
const int kCallCount = (int)(sizeof kCalls / sizeof *kCalls);

const char* const kRunPrefs[] = {"Diff", "Granny", "Grandpa", "GrannyWP", "SlendrinaEnemy", "Extras", "MoreTraps", "PoisonTrap", "GlitchesAndShit", "Dark", "CURVERSION", "EL", "FlashL", "FlashLUnable",
                                 "LightsHouse", "PresetChoosin", "Preset", "Arachno", "Chase", "Holiday", "RoboDesigns", "VARIETYOFF"};
const int kRunPrefCount = (int)(sizeof kRunPrefs / sizeof *kRunPrefs);
const char* const kExits[4] = {"EscapeDoor", "EscapeCar", "EscapeRobo", "EscapeCellar"};
const char* const kExitNames[4] = {"через дверь", "на машине", "с роботом", "через логово паучихи"};

std::string PlainName(const std::string& n) { const size_t p = n.find("(Clone)"); std::string s = p == std::string::npos ? n : n.substr(0, p); while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
int NearestNamed(const std::vector<std::pair<std::string, P3>>& items, const std::string& name, P3 p) {
    int best = -1, same = 0; float bd = 1e9f; const std::string want = PlainName(name);
    for (size_t i = 0; i < items.size(); ++i) if (PlainName(items[i].first) == want) { ++same; const float d = world::Dist(items[i].second, p); if (d < bd) { bd = d; best = (int)i; } }
    return best >= 0 && (same == 1 || bd < 3.f) ? best : -1;     // the only one of its kind may have rolled away
}
} // namespace net
