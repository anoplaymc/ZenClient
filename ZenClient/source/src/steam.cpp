#include "steam.hpp"
#include "log.hpp"
#include "version.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>

namespace steam {
namespace {
// ---- the flat interface of Steamworks: the first argument is the interface, an id is a 64-bit number
#define STEAM_API(X) \
    X(void*, SteamFriends, "SteamAPI_SteamFriends_v017", ()) \
    X(void*, SteamRooms, "SteamAPI_SteamMatchmaking_v009", ()) \
    X(void*, SteamLine, "SteamAPI_SteamNetworking_v006", ()) \
    X(void*, SteamUser, "SteamAPI_SteamUser_v020", ()) \
    X(void*, SteamUtils, "SteamAPI_SteamUtils_v009", ()) \
    X(int, UserHandle, "SteamAPI_GetHSteamUser", ()) \
    X(int, PipeHandle, "SteamAPI_GetHSteamPipe", ()) \
    X(void, RunFrame, "SteamAPI_ManualDispatch_RunFrame", (int)) \
    X(bool, NextCallback, "SteamAPI_ManualDispatch_GetNextCallback", (int, void*)) \
    X(void, FreeCallback, "SteamAPI_ManualDispatch_FreeLastCallback", (int)) \
    X(bool, CallResult, "SteamAPI_ManualDispatch_GetAPICallResult", (int, uint64_t, void*, int, int, bool*)) \
    X(uint64_t, MyId, "SteamAPI_ISteamUser_GetSteamID", (void*)) \
    X(bool, LoggedOn, "SteamAPI_ISteamUser_BLoggedOn", (void*)) \
    X(uint32_t, AppId, "SteamAPI_ISteamUtils_GetAppID", (void*)) \
    X(bool, CallDone, "SteamAPI_ISteamUtils_IsAPICallCompleted", (void*, uint64_t, bool*)) \
    X(bool, CallTake, "SteamAPI_ISteamUtils_GetAPICallResult", (void*, uint64_t, void*, int, int, bool*)) \
    X(bool, OverlayOn, "SteamAPI_ISteamUtils_IsOverlayEnabled", (void*)) \
    X(const char*, PersonaName, "SteamAPI_ISteamFriends_GetPersonaName", (void*)) \
    X(int, FriendCount, "SteamAPI_ISteamFriends_GetFriendCount", (void*, int)) \
    X(uint64_t, FriendAt, "SteamAPI_ISteamFriends_GetFriendByIndex", (void*, int, int)) \
    X(const char*, FriendName, "SteamAPI_ISteamFriends_GetFriendPersonaName", (void*, uint64_t)) \
    X(int, FriendState, "SteamAPI_ISteamFriends_GetFriendPersonaState", (void*, uint64_t)) \
    X(bool, FriendGame, "SteamAPI_ISteamFriends_GetFriendGamePlayed", (void*, uint64_t, void*)) \
    X(bool, SetPresence, "SteamAPI_ISteamFriends_SetRichPresence", (void*, const char*, const char*)) \
    X(const char*, Presence, "SteamAPI_ISteamFriends_GetFriendRichPresence", (void*, uint64_t, const char*)) \
    X(void, AskPresence, "SteamAPI_ISteamFriends_RequestFriendRichPresence", (void*, uint64_t)) \
    X(void, InviteDialog, "SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog", (void*, uint64_t)) \
    X(uint64_t, CreateLobby, "SteamAPI_ISteamMatchmaking_CreateLobby", (void*, int, int)) \
    X(uint64_t, JoinLobby, "SteamAPI_ISteamMatchmaking_JoinLobby", (void*, uint64_t)) \
    X(void, LeaveLobby, "SteamAPI_ISteamMatchmaking_LeaveLobby", (void*, uint64_t)) \
    X(bool, InviteUser, "SteamAPI_ISteamMatchmaking_InviteUserToLobby", (void*, uint64_t, uint64_t)) \
    X(int, MemberCount, "SteamAPI_ISteamMatchmaking_GetNumLobbyMembers", (void*, uint64_t)) \
    X(uint64_t, MemberAt, "SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex", (void*, uint64_t, int)) \
    X(uint64_t, Owner, "SteamAPI_ISteamMatchmaking_GetLobbyOwner", (void*, uint64_t)) \
    X(bool, SetData, "SteamAPI_ISteamMatchmaking_SetLobbyData", (void*, uint64_t, const char*, const char*)) \
    X(const char*, GetData, "SteamAPI_ISteamMatchmaking_GetLobbyData", (void*, uint64_t, const char*)) \
    X(bool, SendPacket, "SteamAPI_ISteamNetworking_SendP2PPacket", (void*, uint64_t, const void*, uint32_t, int, int)) \
    X(bool, HasPacket, "SteamAPI_ISteamNetworking_IsP2PPacketAvailable", (void*, uint32_t*, int)) \
    X(bool, ReadPacket, "SteamAPI_ISteamNetworking_ReadP2PPacket", (void*, void*, uint32_t, uint32_t*, uint64_t*, int)) \
    X(bool, AcceptLine, "SteamAPI_ISteamNetworking_AcceptP2PSessionWithUser", (void*, uint64_t)) \
    X(bool, CloseLine, "SteamAPI_ISteamNetworking_CloseP2PSessionWithUser", (void*, uint64_t))
// ---- not needed to play together: the pictures of the accounts
#define STEAM_EXTRA(X) \
    X(int, Avatar, "SteamAPI_ISteamFriends_GetMediumFriendAvatar", (void*, uint64_t)) \
    X(bool, ImageSize, "SteamAPI_ISteamUtils_GetImageSize", (void*, int, uint32_t*, uint32_t*)) \
    X(bool, ImageData, "SteamAPI_ISteamUtils_GetImageRGBA", (void*, int, uint8_t*, int))
struct Api {
#define X(ret, name, exp, args) ret (*name) args = nullptr;
    STEAM_API(X)
    STEAM_EXTRA(X)
#undef X
} f;

struct Message { int user; int kind; uint8_t* data; int size; };                                   // CallbackMsg_t
struct CallDoneMsg { uint64_t call; int kind; uint32_t size; };                                    // SteamAPICallCompleted_t
struct LobbyCreated { int result; uint64_t room; };
struct LobbyEntered { uint64_t room; uint32_t rights; bool locked; uint32_t answer; };
struct LobbyInvited { uint64_t who, room, game; };
struct JoinAsked { uint64_t room, who; };
struct LineAsked { uint64_t who; };
struct GamePlayed { uint64_t game; uint32_t ip; uint16_t port, query; uint64_t room; };
static_assert(sizeof(Message) == 24 && sizeof(LobbyCreated) == 16 && sizeof(LobbyEntered) == 24 && sizeof(GamePlayed) == 24 && offsetof(GamePlayed, room) == 16);
enum { CB_JoinAsked = 333, CB_Invited = 503, CB_Entered = 504, CB_Members = 506, CB_Created = 513, CB_CallDone = 703, CB_LineAsked = 1202, CB_LineFailed = 1203 };
constexpr int kChannel = 7;                         // the game itself does not talk to anybody; a channel of our own all the same

struct Raw { int kind; std::string data; uint64_t call; bool failed; };
std::mutex g_m;                                     // the queue and the pending call: the game may empty its queue on another thread
std::deque<Raw> g_raw;
uint64_t g_call = 0; int g_expect = 0;              // our question to Steam that is not answered yet
long long g_seen = 0;

bool g_ok = false, g_own = false, g_told = false;
int g_state = net::SS_Wait; std::string g_why = "Steam ещё не готов";
uint64_t g_me = 0; uint32_t g_app = 0; std::string g_name;
double g_now = 0, g_callAt = 0, g_quiet = 0; long long g_last = -1; int g_ticks = 0;
Id g_room = 0, g_want = 0; bool g_creating = false; int g_access = 0;
std::deque<Event> g_events;
double g_askAt = -100;
// Every question to Steam goes to another program and back, and the game asks hundreds of times a second who the host is
// (PlayerPrefs.GetInt in the eyes of the enemies). So the answers are kept and refreshed four times a second.
Id g_host = 0; std::vector<Id> g_list; double g_listAt = -100, g_meAt = -100; int g_limit = net::kMostPlayers;
bool g_on = false;
void LookRoom() {
    g_listAt = g_now; g_list.clear(); g_host = 0;
    if (!g_room) return;
    void* r = f.SteamRooms(); const int n = std::min(f.MemberCount(r, g_room), net::kMostPlayers);
    for (int i = 0; i < n; ++i) if (Id id = f.MemberAt(r, g_room, i)) g_list.push_back(id);
    g_host = f.Owner(r, g_room);
}

const char* Str(const char* s) { return s ? s : ""; }
void Look(int pipe, const Message& m) {
    std::lock_guard<std::mutex> lk(g_m);
    if (!m.data || m.size <= 0 || m.size > 4096) return;
    if (m.kind == CB_CallDone && m.size >= (int)sizeof(CallDoneMsg)) {
        CallDoneMsg d; memcpy(&d, m.data, sizeof d);
        if (!g_call || d.call != g_call || d.size > 4096) return;
        Raw r{d.kind, std::string(d.size, '\0'), d.call, false};
        if (!f.CallResult(pipe, d.call, r.data.data(), (int)d.size, d.kind, &r.failed)) return;      // asked again in Tick
        g_call = 0; g_raw.push_back(std::move(r));
        return;
    }
    if (m.kind == CB_JoinAsked || m.kind == CB_Invited || m.kind == CB_Entered || m.kind == CB_Members || m.kind == CB_LineAsked || m.kind == CB_LineFailed)
        g_raw.push_back({m.kind, std::string((const char*)m.data, m.size), 0, false});
}
template <typename T> bool As(const Raw& r, T& out) { if (r.data.size() < sizeof(T)) return false; memcpy(&out, r.data.data(), sizeof(T)); return true; }

void Say(int kind, Id who = 0, Id room = 0, const std::string& text = "") { g_events.push_back({kind, who, room, text}); }
void Tell() {                                       // what the friends see about us
    void* fr = f.SteamFriends(); if (!fr) return;
    f.SetPresence(fr, "zen", ZEN_VERSION);
    f.SetPresence(fr, "zenroom", g_room && g_access != AC_Invite ? std::to_string(g_room).c_str() : nullptr);
}
bool Member(Id id) {
    if (!g_room) return false;
    void* r = f.SteamRooms(); const int n = std::min(f.MemberCount(r, g_room), 250);
    for (int i = 0; i < n; ++i) if (f.MemberAt(r, g_room, i) == id) return true;
    return false;
}
const char* Answer(uint32_t a) {
    switch (a) {
    case 2: return "Комнаты больше нет";
    case 3: case 6: case 10: case 11: return "Войти в эту комнату нельзя";
    case 4: return "Комната заполнена";
    case 8: return "Аккаунт Steam ограничен, поэтому комнаты для него закрыты";
    }
    return "Steam не пустил в комнату";
}
void Entered(Id room, uint32_t answer) {
    const bool mine = g_creating;
    if (!g_creating && (!g_want || room != g_want)) return;                      // not our doing
    if (g_room == room) return;
    g_creating = false; g_want = 0;
    void* r = f.SteamRooms();
    if (answer != 1) { LOG("net: the room said %u", answer); Say(EV_Failed, 0, room, Answer(answer)); return; }
    if (mine) {
        f.SetData(r, room, "zen", std::to_string(net::kProto).c_str()); f.SetData(r, room, "ver", ZEN_VERSION); f.SetData(r, room, "access", std::to_string(g_access).c_str());
        f.SetData(r, room, "size", std::to_string(g_limit).c_str());
    } else {
        const std::string have = Str(f.GetData(r, room, "zen"));
        if (have != std::to_string(net::kProto)) {
            f.LeaveLobby(r, room); LOG("net: room without us, zen='%s'", have.c_str());
            Say(EV_Failed, 0, room, have.empty() ? "Это не комната ZenClient" : "В комнате другая версия ZenClient: обновитесь оба");
            return;
        }
        g_access = std::clamp(atoi(Str(f.GetData(r, room, "access"))), 0, 2);
        if (const int n = atoi(Str(f.GetData(r, room, "size"))); n >= 2 && n <= net::kMostPlayers) g_limit = n; else g_limit = net::kMostPlayers;
    }
    g_room = room; LookRoom();
    LOG("net: in the room, owner %d, %d inside, access %d", f.Owner(r, room) == g_me, f.MemberCount(r, room), g_access);
    Tell(); Say(EV_Entered, 0, room);
}
void Handle(const Raw& r) {
    if (r.call) {
        if (r.failed) { if (g_creating || g_want) { g_creating = false; g_want = 0; Say(EV_Failed, 0, 0, "Steam не ответил: проверьте подключение"); } return; }
        if (r.kind == CB_Created) {
            LobbyCreated d; if (!As(r, d)) return;
            LOG("net: room opened, result %d", d.result);
            if (d.result == 1 && d.room) Entered(d.room, 1);
            else { g_creating = false; Say(EV_Failed, 0, 0, d.result == 3 ? "Нет связи со Steam" : "Steam не открыл комнату (код " + std::to_string(d.result) + ")"); }
            return;
        }
    }
    switch (r.kind) {
    case CB_Entered: { LobbyEntered d; if (As(r, d)) Entered(d.room, d.answer); break; }
    case CB_Invited: { LobbyInvited d; if (As(r, d) && (uint32_t)(d.game & 0xFFFFFF) == g_app) Say(EV_Invited, d.who, d.room, net::CleanText(Str(f.FriendName(f.SteamFriends(), d.who)), 32)); break; }
    case CB_Members: g_listAt = -100; break;         // somebody came or went
    case CB_JoinAsked: { JoinAsked d; if (As(r, d)) Say(EV_Accepted, d.who, d.room); break; }
    case CB_LineAsked: { LineAsked d; if (As(r, d)) { const bool in = Member(d.who); if (in) f.AcceptLine(f.SteamLine(), d.who); LOG("net: line asked, member %d", in); } break; }
    case CB_LineFailed: LOG("net: a line did not open, error %d", r.data.size() > 8 ? (int)(uint8_t)r.data[8] : -1); break;
    }
}

class SteamWire : public net::Wire {
public:
    Id Me() const override { return g_me; }
    Id Host() const override { return g_room ? g_host : 0; }
    std::vector<Id> Members() const override {
        return g_room ? g_list : std::vector<Id>();
    }
    std::string NameOf(Id id) const override { return Str(f.FriendName(f.SteamFriends(), id)); }
    void Send(Id to, const std::string& d, bool sure) override { f.SendPacket(f.SteamLine(), to, d.data(), (uint32_t)d.size(), sure ? 2 : 1, kChannel); }
    bool Take(net::Packet& o) override {
        uint32_t size = 0;
        if (g_state != net::SS_Ready || !f.HasPacket(f.SteamLine(), &size, kChannel)) return false;
        std::string d(std::max(size, 1u), '\0'); uint32_t got = 0; uint64_t from = 0;
        if (!f.ReadPacket(f.SteamLine(), d.data(), (uint32_t)d.size(), &got, &from, kChannel)) return false;
        if (got > 8192) got = 0;                    // nothing of ours is that long
        d.resize(std::min<size_t>(got, d.size())); o = {from, std::move(d)};
        return true;
    }
} g_wire;
} // namespace

bool (*o_Next)(int pipe, void* msg) = nullptr;
bool hk_Next(int pipe, void* msg) {
    const bool more = o_Next(pipe, msg);
    { std::lock_guard<std::mutex> lk(g_m); ++g_seen; }                       // it was asked, whether there is news or not
    if (more && msg) Look(pipe, *static_cast<Message*>(msg));
    return more;
}
bool Attach(Finder find, std::string& missing) {
    missing.clear();
#define X(ret, name, exp, args) if (!(f.name = reinterpret_cast<ret (*) args>(find(exp))) && missing.empty()) missing = exp;
    STEAM_API(X)
#undef X
#define X(ret, name, exp, args) f.name = reinterpret_cast<ret (*) args>(find(exp));
    STEAM_EXTRA(X)
#undef X
    g_ok = missing.empty();
    if (!g_ok) { g_state = net::SS_NoSteam; g_why = "Эта версия Steam API не подходит"; }
    return g_ok;
}
void* NextTarget() { return reinterpret_cast<void*>(f.NextCallback); }
int State() { return g_state; }
int Size() { return g_limit; }
std::string Why() { return g_why; }
std::string MyName() { return g_name; }
Id Room() { return g_room; }
bool Busy() { return g_creating || g_want; }
net::Wire& Line() { return g_wire; }
Counts Stats() { std::lock_guard<std::mutex> lk(g_m); return {g_seen, g_own}; }
bool Take(Event& e) { if (g_events.empty()) return false; e = g_events.front(); g_events.pop_front(); return true; }

void Tick(double now) {
    g_now = now;
    if (!g_ok) return;
    if (!f.UserHandle() || !f.SteamUser() || !f.SteamFriends() || !f.SteamRooms() || !f.SteamLine() || !f.SteamUtils()) {
        g_state = net::SS_NoSteam; g_why = "Игра запущена без Steam"; g_room = 0; return;
    }
    if (!g_me) {
        g_me = f.MyId(f.SteamUser()); g_app = f.AppId(f.SteamUtils());
        LOG("net: Steam is here, app %u, logged on %d, overlay %d", g_app, f.LoggedOn(f.SteamUser()), f.OverlayOn(f.SteamUtils()));
    }
    if (now - g_meAt > 1) { g_meAt = now; g_on = f.LoggedOn(f.SteamUser()); g_name = net::CleanText(Str(f.PersonaName(f.SteamFriends())), 32); }
    const bool on = g_on;
    g_state = on ? net::SS_Ready : net::SS_Offline; g_why = on ? "" : "Steam не в сети";
    if (on && !g_told) { g_told = true; Tell(); }

    // ---- nobody empties the queue: then it is done here, on the same thread as everything else of the game
    long long seen; { std::lock_guard<std::mutex> lk(g_m); seen = g_seen; }
    const int pipe = f.PipeHandle();
    if (!g_own) {
        if (seen != g_last) { g_last = seen; g_quiet = now; g_ticks = 0; }
        else if (++g_ticks > 200 && now - g_quiet > 8) { g_own = true; LOG("net: the game does not ask Steam for news, it is done here (asked %lld times, hook %d)", seen, o_Next != nullptr); }
    }
    if (g_own) {
        f.RunFrame(pipe);
        Message m{};
        for (int i = 0; i < 200 && f.NextCallback(pipe, &m); ++i) { if (!o_Next) Look(pipe, m); f.FreeCallback(pipe); }
    }
    // ---- the answer to our question, if it did not come by the queue
    { std::unique_lock<std::mutex> lk(g_m);
      if (const uint64_t c = g_call) {
          bool failed = false; const int size = g_expect == CB_Created ? sizeof(LobbyCreated) : sizeof(LobbyEntered);
          if (now - g_callAt > 0.3 && f.CallDone(f.SteamUtils(), c, &failed)) {
              Raw r{g_expect, std::string(size, '\0'), c, false};
              const bool got = f.CallTake(f.SteamUtils(), c, r.data.data(), size, g_expect, &r.failed);
              if (got || failed) { r.failed |= failed; g_call = 0; g_raw.push_back(std::move(r)); }
          }
      }
      std::deque<Raw> todo; todo.swap(g_raw); lk.unlock();
      for (auto& r : todo) Handle(r); }
    if ((g_creating || g_want) && now - g_callAt > 20) {
        { std::lock_guard<std::mutex> lk(g_m); g_call = 0; }
        g_creating = false; g_want = 0; LOG("net: no answer from Steam"); Say(EV_Failed, 0, 0, "Steam не ответил за 20 секунд");
    }
    // ---- thrown out, or the connection was lost for long
    if (g_room && now - g_listAt > 0.25) {
        LookRoom();
        if (g_list.empty()) { LOG("net: the room is gone"); g_room = 0; Tell(); Say(EV_Left, 0, 0, "Связь с комнатой потеряна"); }
    }
}

static void Ask(uint64_t call, int expect) { std::lock_guard<std::mutex> lk(g_m); g_call = call; g_expect = expect; g_callAt = g_now; }
bool Create(int access, int size) {
    if (g_state != net::SS_Ready || Busy()) return false;
    Leave();
    static const int kType[] = {1, 0, 2};           // friends only, private, public
    g_access = std::clamp(access, 0, 2);
    const uint64_t c = f.CreateLobby(f.SteamRooms(), kType[g_access], g_limit = std::clamp(size, 2, net::kMostPlayers));
    if (!c) return false;
    g_creating = true; Ask(c, CB_Created);
    return true;
}
bool Join(Id room) {
    if (g_state != net::SS_Ready || !room || Busy()) return false;
    if (room == g_room) return true;
    Leave();
    const uint64_t c = f.JoinLobby(f.SteamRooms(), room);
    if (!c) return false;
    g_want = room; Ask(c, CB_Entered);
    return true;
}
void Leave() {
    if (!g_room) return;
    for (Id id : g_wire.Members()) if (id != g_me) f.CloseLine(f.SteamLine(), id);
    f.LeaveLobby(f.SteamRooms(), g_room);
    LOG("net: the room is left");
    g_room = 0; Tell();
}
bool Invite(Id who) { return g_room && f.InviteUser(f.SteamRooms(), g_room, who); }
bool InviteWindow() { if (!g_room || !f.OverlayOn(f.SteamUtils())) return false; f.InviteDialog(f.SteamFriends(), g_room); return true; }

bool Friends(std::vector<net::FriendView>& out, int most) {
    static std::vector<net::FriendView> v; static int at = -1, n = 0; static bool ask = false;
    if (g_state != net::SS_Ready) { at = -1; out.clear(); return true; }
    void* fr = f.SteamFriends(); constexpr int kPlain = 4;       // k_EFriendFlagImmediate
    if (at < 0) { at = 0; v.clear(); n = std::min(f.FriendCount(fr, kPlain), 1000); ask = g_now - g_askAt > 10; if (ask) g_askAt = g_now; }
    for (const int end = std::min(n, at + most); at < end; ++at) {
        const int i = at;
        net::FriendView x; x.id = f.FriendAt(fr, i, kPlain); if (!x.id) continue;
        x.name = net::CleanText(Str(f.FriendName(fr, x.id)), 32);
        const int st = f.FriendState(fr, x.id); x.state = st <= 0 || st == 7 ? 0 : st == 1 || st == 5 || st == 6 ? 1 : 2;
        GamePlayed g{};
        if (x.state && f.FriendGame(fr, x.id, &g)) x.here = (uint32_t)(g.game & 0xFFFFFF) == g_app;
        if (x.here) {
            if (ask) f.AskPresence(fr, x.id);
            x.zen = *Str(f.Presence(fr, x.id, "zen")) != 0;
            x.room = strtoull(Str(f.Presence(fr, x.id, "zenroom")), nullptr, 10);
        }
        v.push_back(std::move(x));
    }
    if (at < n) return false;
    at = -1;
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) {
        auto w = [](auto& x) { return x.room ? 0 : x.zen ? 1 : x.here ? 2 : x.state == 1 ? 3 : x.state == 2 ? 4 : 5; };
        return w(a) != w(b) ? w(a) < w(b) : a.name < b.name;
    });
    out = std::move(v); v.clear();
    return true;
}
std::shared_ptr<const net::Picture> PictureOf(Id who) {
    if (g_state != net::SS_Ready || !f.Avatar || !f.ImageSize || !f.ImageData) return nullptr;
    const int h = f.Avatar(f.SteamFriends(), who); uint32_t w = 0, t = 0;
    if (h <= 0 || !f.ImageSize(f.SteamUtils(), h, &w, &t) || !w || !t || w > 256 || t > 256) return nullptr;      // Steam has not loaded it yet
    auto p = std::make_shared<net::Picture>(); p->w = (int)w; p->h = (int)t; p->rgba.resize((size_t)w * t * 4);
    if (!f.ImageData(f.SteamUtils(), h, p->rgba.data(), (int)p->rgba.size())) return nullptr;
    return p;
}
} // namespace steam
