// The Steam side (steam.cpp) against an imitation of steam_api64.dll: the same functions, the same structures as Steamworks
// describes them. It says nothing about the network of the real Steam.
//   g++ -O1 -std=c++20 -DNOMINMAX -DUNICODE -Isrc -static tests/steam_test.cpp src/steam.cpp src/net.cpp src/world.cpp src/state.cpp src/log.cpp ... -o steam_test.exe
#include "../src/steam.hpp"
#include "../src/version.hpp"
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>
#include <windows.h>
void Toast(const std::string&, int, int) {}

static int g_checks = 0, g_failed = 0;
#define CHECK(x) do { ++g_checks; if (!(x)) { ++g_failed; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

// ---- the imitation; the layouts are written out by hand, byte by byte, not taken from steam.cpp
struct Bytes { std::string s; Bytes& N(uint64_t v, int n) { for (int i = 0; i < n; ++i) s += (char)(v >> (8 * i)); return *this; } };
struct Cb { int kind; std::string d; };
static std::deque<Cb> g_queue; static Cb g_now; static bool g_held = false;
static std::map<uint64_t, Cb> g_answers;               // call -> answer
static uint64_t g_nextCall = 100; static int g_freed = 0, g_frames = 0, g_left = 0, g_accepted = 0, g_closed = 0;
static bool g_started = true, g_logged = true, g_overlay = true, g_askedOverlay = false, g_ownerMe = false; static uint64_t g_invited = 0;
static std::map<std::string, std::string> g_mine, g_data; static std::vector<uint64_t> g_members; static int g_type = -1, g_size = -1;
struct Sent { uint64_t to; std::string d; int how, channel; }; static std::vector<Sent> g_sent; static std::deque<std::pair<uint64_t, std::string>> g_in;
constexpr uint64_t kMe = 76561198000000001ull, kFriend = 76561198000000002ull, kOther = 76561198000000003ull, kRoom = 0x0186000012345678ull; constexpr uint32_t kApp = 1234560;
static int g_obj, g_asked = 0; static void* Obj() { return g_started ? &g_obj : nullptr; }
struct Msg { int user, kind; void* data; int size; };
static bool Next(int, void* m) { if (g_queue.empty() || g_held) return false; g_now = g_queue.front(); g_queue.pop_front(); g_held = true; Msg x{1, g_now.kind, g_now.d.data(), (int)g_now.d.size()}; memcpy(m, &x, sizeof x); return true; }
static bool Exported(int p, void* m) { return steam::o_Next ? steam::hk_Next(p, m) : Next(p, m); }      // what MinHook makes of it
static void FreeLast(int) { g_held = false; ++g_freed; }
static bool Result(int, uint64_t c, void* out, int n, int kind, bool* bad) { auto it = g_answers.find(c); if (it == g_answers.end() || it->second.kind != kind || (int)it->second.d.size() != n) return false; memcpy(out, it->second.d.data(), n); *bad = false; return true; }
static uint64_t Ask(int kind, const std::string& d) { g_answers[++g_nextCall] = {kind, d}; return g_nextCall; }
static void Post(uint64_t call) { g_queue.push_back({703, Bytes().N(call, 8).N(g_answers[call].kind, 4).N(g_answers[call].d.size(), 4).s}); }
static std::string Entered(uint64_t room, uint32_t answer) { return Bytes().N(room, 8).N(0, 4).N(0, 1).N(0, 3).N(answer, 4).N(0, 4).s; }
static uint32_t g_answer = 1; static bool g_silent = false; static uint64_t g_lastCall = 0;
static const std::map<std::string, void*>& Table() {
#define F(name, ret, args, ...) {name, (void*)+[] args -> ret __VA_ARGS__}
    static const std::map<std::string, void*> t = {
        F("SteamAPI_SteamFriends_v017", void*, (), { return Obj(); }), F("SteamAPI_SteamMatchmaking_v009", void*, (), { return Obj(); }), F("SteamAPI_SteamNetworking_v006", void*, (), { return Obj(); }), F("SteamAPI_SteamUser_v020", void*, (), { return Obj(); }), F("SteamAPI_SteamUtils_v009", void*, (), { return Obj(); }),
        F("SteamAPI_GetHSteamUser", int, (), { return g_started; }), F("SteamAPI_GetHSteamPipe", int, (), { return 1; }), F("SteamAPI_ManualDispatch_RunFrame", void, (int), { ++g_frames; }),
        {"SteamAPI_ManualDispatch_GetNextCallback", (void*)&Exported}, {"SteamAPI_ManualDispatch_FreeLastCallback", (void*)&FreeLast}, {"SteamAPI_ManualDispatch_GetAPICallResult", (void*)&Result},
        F("SteamAPI_ISteamUser_GetSteamID", uint64_t, (void*), { return kMe; }), F("SteamAPI_ISteamUser_BLoggedOn", bool, (void*), { return g_logged; }), F("SteamAPI_ISteamUtils_GetAppID", uint32_t, (void*), { return kApp; }),
        F("SteamAPI_ISteamUtils_IsAPICallCompleted", bool, (void*, uint64_t c, bool* bad), { *bad = false; return !g_silent && g_answers.count(c); }), F("SteamAPI_ISteamUtils_GetAPICallResult", bool, (void*, uint64_t c, void* o, int n, int k, bool* bad), { return Result(1, c, o, n, k, bad); }),
        F("SteamAPI_ISteamUtils_IsOverlayEnabled", bool, (void*), { return g_overlay; }), F("SteamAPI_ISteamFriends_GetPersonaName", const char*, (void*), { return "Me\n"; }), F("SteamAPI_ISteamFriends_GetFriendCount", int, (void*, int f), { return f == 4 ? 3 : 0; }),
        F("SteamAPI_ISteamFriends_GetFriendByIndex", uint64_t, (void*, int i, int), { return i == 0 ? 5ull : i == 1 ? kOther : kFriend; }), F("SteamAPI_ISteamFriends_GetFriendPersonaName", const char*, (void*, uint64_t id), { return id == kFriend ? "Friend" : id == kOther ? "Other" : "Off"; }),
        F("SteamAPI_ISteamFriends_GetFriendPersonaState", int, (void*, uint64_t id), { return id == kFriend ? 1 : id == kOther ? 3 : 0; }),
        F("SteamAPI_ISteamFriends_GetFriendGamePlayed", bool, (void*, uint64_t id, void* o), { const std::string d = Bytes().N(id == kFriend ? kApp : 10, 8).N(0, 4).N(0, 2).N(0, 2).N(0, 8).s; memcpy(o, d.data(), d.size()); return true; }),
        F("SteamAPI_ISteamFriends_SetRichPresence", bool, (void*, const char* k, const char* v), { if (v && *v) g_mine[k] = v; else g_mine.erase(k); return true; }),
        F("SteamAPI_ISteamFriends_GetFriendRichPresence", const char*, (void*, uint64_t id, const char* k), { static std::string s; s = id != kFriend ? "" : !strcmp(k, "zen") ? "3.1.6" : !strcmp(k, "zenroom") ? std::to_string(kRoom) : ""; return s.c_str(); }),
        F("SteamAPI_ISteamFriends_RequestFriendRichPresence", void, (void*, uint64_t), {}), F("SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog", void, (void*, uint64_t), { g_askedOverlay = true; }),
        F("SteamAPI_ISteamMatchmaking_CreateLobby", uint64_t, (void*, int type, int size), { g_type = type; g_size = size; g_members = {kMe}; g_ownerMe = true; g_data.clear(); return g_lastCall = Ask(513, Bytes().N(1, 4).N(0, 4).N(kRoom, 8).s); }),
        F("SteamAPI_ISteamMatchmaking_JoinLobby", uint64_t, (void*, uint64_t r), { if (g_answer == 1) { g_members = {kFriend, kMe}; g_ownerMe = false; } return g_lastCall = Ask(504, Entered(r, g_answer)); }),
        F("SteamAPI_ISteamMatchmaking_LeaveLobby", void, (void*, uint64_t), { ++g_left; g_members.clear(); }), F("SteamAPI_ISteamMatchmaking_InviteUserToLobby", bool, (void*, uint64_t, uint64_t who), { g_invited = who; return true; }),
        F("SteamAPI_ISteamMatchmaking_GetNumLobbyMembers", int, (void*, uint64_t), { return (int)g_members.size(); }), F("SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex", uint64_t, (void*, uint64_t, int i), { return g_members[i]; }),
        F("SteamAPI_ISteamMatchmaking_GetLobbyOwner", uint64_t, (void*, uint64_t), { ++g_asked; return g_ownerMe ? kMe : kFriend; }),
        F("SteamAPI_ISteamFriends_GetMediumFriendAvatar", int, (void*, uint64_t id), { return id == kFriend ? 3 : 0; }), F("SteamAPI_ISteamUtils_GetImageSize", bool, (void*, int, uint32_t* w, uint32_t* h), { *w = *h = 2; return true; }), F("SteamAPI_ISteamUtils_GetImageRGBA", bool, (void*, int, uint8_t* d, int n), { memset(d, 9, n); return n == 16; }), F("SteamAPI_ISteamMatchmaking_SetLobbyData", bool, (void*, uint64_t, const char* k, const char* v), { g_data[k] = v; return true; }),
        F("SteamAPI_ISteamMatchmaking_GetLobbyData", const char*, (void*, uint64_t, const char* k), { static std::string s; s = g_data[k]; return s.c_str(); }),
        F("SteamAPI_ISteamNetworking_SendP2PPacket", bool, (void*, uint64_t to, const void* d, uint32_t n, int how, int ch), { g_sent.push_back({to, std::string((const char*)d, n), how, ch}); return true; }),
        F("SteamAPI_ISteamNetworking_IsP2PPacketAvailable", bool, (void*, uint32_t* n, int ch), { if (g_in.empty() || ch != 7) return false; *n = (uint32_t)g_in.front().second.size(); return true; }),
        F("SteamAPI_ISteamNetworking_ReadP2PPacket", bool, (void*, void* o, uint32_t most, uint32_t* n, uint64_t* from, int), { auto p = g_in.front(); g_in.pop_front(); *n = std::min<uint32_t>(most, (uint32_t)p.second.size()); memcpy(o, p.second.data(), *n); *from = p.first; return true; }),
        F("SteamAPI_ISteamNetworking_AcceptP2PSessionWithUser", bool, (void*, uint64_t), { ++g_accepted; return true; }), F("SteamAPI_ISteamNetworking_CloseP2PSessionWithUser", bool, (void*, uint64_t), { ++g_closed; return true; }),
    };
    return t;
}
static std::string g_hide;
static void* Find(const char* n) { auto it = Table().find(n); return it == Table().end() || g_hide == n ? nullptr : it->second; }
static double g_t = 1; static bool g_game = true;
static void Run(double sec) { for (double e = g_t + sec; g_t < e; g_t += 0.05) { if (g_game) { Msg m; for (int i = 0; i < 50 && Exported(1, &m); ++i) FreeLast(1); } steam::Tick(g_t); } }
static std::vector<net::FriendView> List() { std::vector<net::FriendView> v; while (!steam::Friends(v, 100)) {} return v; }
static steam::Event Ev() { steam::Event e; e.kind = -1; steam::Take(e); return e; }

int main() {
    SetConsoleOutputCP(CP_UTF8);
    std::string miss; g_hide = "SteamAPI_ISteamNetworking_SendP2PPacket"; CHECK(!steam::Attach(Find, miss) && miss == g_hide && steam::State() == net::SS_NoSteam); g_hide.clear();
    CHECK(steam::Attach(Find, miss) && miss.empty() && steam::NextTarget() == (void*)&Exported);
    steam::o_Next = &Next;                              // as MinHook would leave it
    g_started = false; Run(0.2); CHECK(steam::State() == net::SS_NoSteam && !steam::Create(0, 4) && List().empty()); g_started = true;
    g_logged = false; Run(1.2); CHECK(steam::State() == net::SS_Offline && !steam::Join(kRoom)); g_logged = true;
    Run(1.2); CHECK(steam::State() == net::SS_Ready && steam::MyName() == "Me" && steam::Line().Me() == kMe && steam::Line().Host() == 0 && g_mine["zen"] == ZEN_VERSION && !g_mine.count("zenroom"));
    // ---- friends: those in a room first
    { std::vector<net::FriendView> q; CHECK(!steam::Friends(q, 2) && q.empty() && steam::Friends(q, 2) && q.size() == 3); }
    { auto f = List(); CHECK(f.size() == 3 && f[0].id == kFriend && f[0].here && f[0].zen && f[0].room == kRoom && f[0].state == 1 && f[1].id == kOther && !f[1].here && f[1].state == 2 && f[2].state == 0); }
    // ---- a room of my own, the answer by the queue of the game
    static const int kType[] = {1, 0, 2};
    for (int access = 0; access < 3; ++access) {
        CHECK(steam::Create(access, 9) && steam::Busy() && !steam::Create(0, 2) && g_type == kType[access] && g_size == 4); Post(g_lastCall); Run(0.1);
        CHECK(!steam::Busy() && steam::Room() == kRoom && Ev().kind == steam::EV_Entered && Ev().kind == -1 && g_data["zen"] == std::to_string(net::kProto) && g_data["access"] == std::to_string(access) && steam::Line().Host() == kMe);
        CHECK(g_mine.count("zenroom") == (access != steam::AC_Invite));
        g_queue.push_back({504, Entered(kRoom, 1)}); Run(0.1); CHECK(Ev().kind == -1);                                       // Steam tells the one who opened it as well
        g_members.push_back(kFriend); Run(0.4); CHECK(steam::Line().Members().size() == 2 && steam::Line().NameOf(kFriend) == "Friend");
        const int was = g_accepted; g_queue.push_back({1202, Bytes().N(kOther, 8).s}); Run(0.1); CHECK(g_accepted == was); g_queue.push_back({1202, Bytes().N(kFriend, 8).s}); Run(0.1); CHECK(g_accepted == was + 1);      // only the members
        CHECK(steam::Invite(kOther) && g_invited == kOther && steam::InviteWindow() && g_askedOverlay); g_overlay = false; CHECK(!steam::InviteWindow()); g_overlay = true;
        steam::Line().Send(kFriend, "abc", true); steam::Line().Send(kFriend, "de", false); CHECK(g_sent.size() == 2 && g_sent[0].how == 2 && g_sent[1].how == 1 && g_sent[0].channel == 7 && g_sent[0].d == "abc" && g_sent[1].to == kFriend); g_sent.clear();
        g_in = {{kFriend, "hello"}, {kFriend, std::string(20000, 'x')}, {kFriend, ""}}; net::Packet p; CHECK(steam::Line().Take(p) && p.from == kFriend && p.data == "hello"); CHECK(steam::Line().Take(p) && p.data.empty()); CHECK(steam::Line().Take(p) && p.data.empty()); CHECK(!steam::Line().Take(p));
        const int c = g_closed, l = g_left; steam::Leave(); CHECK(!steam::Room() && g_closed == c + 1 && g_left == l + 1 && !g_mine.count("zenroom") && steam::Line().Host() == 0 && !steam::Invite(kOther));
    }
    // ---- a room of a friend; the queue says nothing about the answer: it is asked for
    g_data = {{"zen", std::to_string(net::kProto)}, {"access", "2"}}; CHECK(steam::Join(kRoom)); Run(0.6); CHECK(steam::Room() == kRoom && Ev().kind == steam::EV_Entered && steam::Line().Host() == kFriend && steam::Join(kRoom)); steam::Leave();
    g_data = {}; CHECK(steam::Join(kRoom)); Run(0.6); CHECK(!steam::Room() && Ev().kind == steam::EV_Failed); g_data = {{"zen", "99"}}; CHECK(steam::Join(kRoom)); Run(0.6); CHECK(!steam::Room() && Ev().kind == steam::EV_Failed);      // not ours, another version
    for (uint32_t a : {2u, 4u, 8u, 5u}) { g_answer = a; CHECK(steam::Join(kRoom)); Run(0.6); auto e = Ev(); CHECK(!steam::Room() && e.kind == steam::EV_Failed && !e.text.empty() && !steam::Busy()); } g_answer = 1;
    // ---- no answer at all
    g_silent = true; CHECK(steam::Create(0, 4)); Run(19); CHECK(steam::Busy()); Run(2); CHECK(!steam::Busy() && Ev().kind == steam::EV_Failed && !steam::Room()); g_silent = false;
    // ---- invitations: of this game only; accepted in Steam
    g_queue.push_back({503, Bytes().N(kFriend, 8).N(kRoom, 8).N(10, 8).s}); Run(0.1); CHECK(Ev().kind == -1);
    g_queue.push_back({503, Bytes().N(kFriend, 8).N(kRoom, 8).N(kApp, 8).s}); Run(0.1); { auto e = Ev(); CHECK(e.kind == steam::EV_Invited && e.room == kRoom && e.who == kFriend && e.text == "Friend"); }
    g_queue.push_back({333, Bytes().N(kRoom, 8).N(kFriend, 8).s}); Run(0.1); { auto e = Ev(); CHECK(e.kind == steam::EV_Accepted && e.room == kRoom && e.who == kFriend); }
    // ---- nonsense in the queue
    for (int k : {333, 503, 504, 703, 1202, 1203, 513}) for (size_t n : {0, 1, 7, 12, 5000}) g_queue.push_back({k, std::string(n, '\x7f')}); Run(0.2); while (Ev().kind != -1) {} CHECK(!steam::Room() && !steam::Busy());
    // ---- the game never empties the queue: it is done here, every message is given back
    CHECK(!steam::Stats().own && g_frames == 0); g_game = false; Run(12); CHECK(steam::Stats().own && g_frames > 0);
    g_data = {{"zen", std::to_string(net::kProto)}}; const int fr = g_freed; g_silent = true; CHECK(steam::Join(kRoom)); Post(g_lastCall); Run(0.2); CHECK(steam::Room() == kRoom && g_freed > fr && !g_held); g_silent = false; while (Ev().kind != -1) {}
    // ---- the room disappears
    g_asked = 0; for (int i = 0; i < 1000; ++i) steam::Line().Host(), steam::Line().Members(); CHECK(g_asked == 0); Run(1); CHECK(g_asked <= 5 && steam::Size() == net::kMostPlayers);      // Steam is not asked every time
    { auto p = steam::PictureOf(kFriend); CHECK(p && p->w == 2 && p->h == 2 && p->rgba.size() == 16 && p->rgba[5] == 9 && !steam::PictureOf(kOther)); }
    g_members.clear(); Run(0.4); CHECK(!steam::Room() && Ev().kind == steam::EV_Left && !g_mine.count("zenroom"));
    printf("steam: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed != 0;
}
