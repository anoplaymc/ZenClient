// ZenClient - playing together: the messages, the room and what is shared in it. Pure logic, no Steam, no engine, no UI.
// Steam is steam.cpp, the game side is features_net.inl, the tab and what is drawn is ui_net.inl.
#pragma once
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>
#include "world.hpp"

namespace net {
using world::P3;
using Id = uint64_t;
inline constexpr int kProto = 6;                               // another number: the two clients do not understand each other
inline constexpr int kMostPlayers = 4;
inline constexpr int kFoes = 3;                                 // Granny, Grandpa, the spider mother

// ---- who carries the messages. Everything is called from one thread.
struct Packet { Id from = 0; std::string data; };
class Wire {
public:
    virtual ~Wire() = default;
    virtual Id Me() const = 0;
    virtual Id Host() const = 0;                                // 0: there is no room
    virtual std::vector<Id> Members() const = 0;                // of the room, with me
    virtual std::string NameOf(Id id) const = 0;
    virtual void Send(Id to, const std::string& data, bool sure) = 0;     // sure: comes for certain and in order
    virtual bool Take(Packet& out) = 0;
};

// ---- bytes; a reader never reads past the end, a damaged message ends with ok = false
class Writer {
public:
    void U8(uint8_t v) { s += (char)v; }
    void U16(uint16_t v) { Raw(&v, 2); }
    void U32(uint32_t v) { Raw(&v, 4); }
    void U64(uint64_t v) { Raw(&v, 8); }
    void I32(int32_t v) { Raw(&v, 4); }
    void F(float v) { Raw(&v, 4); }
    void P(P3 p) { F(p.x); F(p.y); F(p.z); }
    void Str(const std::string& t);                             // up to 255 bytes
    std::string s;
private:
    void Raw(const void* p, size_t n) { s.append((const char*)p, n); }
};
class Reader {
public:
    explicit Reader(const std::string& d) : s(d) {}
    uint8_t U8() { uint8_t v = 0; Raw(&v, 1); return v; }
    uint16_t U16() { uint16_t v = 0; Raw(&v, 2); return v; }
    uint32_t U32() { uint32_t v = 0; Raw(&v, 4); return v; }
    uint64_t U64() { uint64_t v = 0; Raw(&v, 8); return v; }
    int32_t I32() { int32_t v = 0; Raw(&v, 4); return v; }
    float F();                                                  // not a number, or far too big: ok = false
    P3 P() { P3 p; p.x = F(); p.y = F(); p.z = F(); return p; }
    std::string Str();
    bool End() const { return ok && at == s.size(); }
    bool ok = true;
private:
    void Raw(void* p, size_t n);
    const std::string& s;
    size_t at = 0;
};
std::string CleanText(const std::string& t, size_t mostChars);  // valid UTF-8 without control characters, spaces cut at the ends
std::string CodeOf(Id room);                                    // "7K2M-9QXA": what a friend types to get in
Id RoomOf(const std::string& code);                             // 0: not a code

// ---- what is told
struct Look { uint8_t shape = 0; uint8_t col[3] = {68, 222, 140}; };                      // shape: what is on the head
enum PoseFlag { PF_Crouch = 1, PF_Hidden = 2, PF_Dead = 4, PF_Paused = 8, PF_Moving = 16, PF_SeenG = 32, PF_SeenD = 64, PF_SeenM = 128 };
struct Pose { P3 p; float yaw = 0; uint8_t flags = 0, held = 255, day = 0; };             // p: the soles; Seen: Granny / Grandpa / the spider mother sees them
struct FoeState { bool on = false, chase = false; P3 p; float yaw = 0; std::string anim; Id target = 0; float pace = 1; bool busy = false; };      // pace: how fast the animation runs; busy: with somebody he has caught, or asleep
// Wake: a guest has woken the spider mother; Caught: somebody is caught (idx: by whom, 255 by the house itself; p, v: where that enemy stands and looks; name: its animation);
// Noise: a noise in the house of a guest that enemy idx would go to
enum EventKind { WE_Door, WE_Flag, WE_Call, WE_ItemGone, WE_ItemDrop, WE_Escape, WE_Wake, WE_Caught, WE_Noise, WE_Count };
struct Event {
    uint64_t uid = 0;
    int kind = WE_Door, idx = 0;                                // flag, call, exit; a door and the owner of a flag are found by p, where it stood in the morning; ItemDrop: 0 an item (v: its number at the one who dropped it), 3 left behind by somebody who has gone, 4 the item has come to rest
    float v = 0; P3 p; float q[4] = {0, 0, 0, 1}; std::string name;
};
enum RuleBit { RB_Doors = 1, RB_Items = 2, RB_Puzzles = 4, RB_Foes = 8, RB_Escape = 16, RB_Days = 32, RB_All = 63 };      // Days: the last day never comes
struct Run { uint32_t id = 0; int seed = 0, rules = RB_All; std::vector<std::pair<std::string, int>> prefs; };

// ---- where somebody is between two messages
class Track {
public:
    // sent: the clock of the sender in milliseconds. The messages come unevenly; laid out by the time they were sent, the way stays even.
    void Push(double now, uint32_t sent, P3 p, float yaw);
    bool At(double now, P3& p, float& yaw) const;               // a little in the past, so that there is something to move between
    float Speed() const;
    void Clear() { s.clear(); began = false; }
    double Lag() const { return lag; }
    static constexpr double kDelay = 0.10;                      // on an even connection; on an uneven one as much more as it needs
private:
    struct S { double t; P3 p; float yaw; };
    std::deque<S> s;
    bool began = false; uint32_t last = 0;
    double clock = 0, fast = 0, late = 0, lag = 0;              // fast: my clock minus theirs for the quickest message; lag: my clock minus the moment that is shown
};
// Takes the edge off a correction: the place jumps, what is seen slides there. A real jump stays one.
struct Glide {
    P3 want, off; float yaw = 0, turn = 0, pace = 4; bool on = false;
    void To(P3& p, float& yaw, float dt);
};

struct Member {
    Id id = 0; std::string name, version; bool hello = false, fits = true;
    Look look; Pose pose; Track track; bool hasPose = false;
    uint32_t run = 0; bool ready = false;                       // the run they are in; ready: the house is loaded there
    double helloAt = -10, seen = 0, beatAt = -10; float ping = -1;
    uint32_t seq = 0;
    double chatT = 0; float chatN = 0, eventN = 0; double eventT = 0;
};

enum NoteKind { NK_Joined, NK_Left, NK_Version, NK_Chat, NK_Ping, NK_Start, NK_Stop, NK_Event, NK_Host, NK_Ready };
struct Note { int kind = 0; Id who = 0; std::string text; P3 p; Event e; };

class Session {
public:
    explicit Session(Wire& w) : wire(w) {}
    void Tick(double now);                                      // reads everything that has come, tells what has to be told
    void Close();                                               // the room is left
    bool InRoom() const { return wire.Host() != 0; }
    bool IsHost() const { return wire.Host() != 0 && wire.Host() == wire.Me(); }

    void Chat(const std::string& text);
    void Ping(P3 p);
    void Move(const Pose& p);                                   // to everybody, at most kRate times a second
    void Foes(const FoeState (&f)[kFoes]);                        // the host
    void Begin(const Run& r);                                   // the host: a new run, everybody has to load it
    void Stop();                                                // the host: back in the menu
    void Ready(uint32_t id);                                    // my house of this run is loaded; 0: I am not in it any more
    void Tell(Event e);                                         // something has changed in my house

    std::vector<Note> TakeNotes() { std::vector<Note> v; v.swap(notes); return v; }
    std::string name, version; Look look;                       // mine; a change is told by Hello()
    void Hello() { for (auto& [k, m] : members) m.helloAt = -10; }
    std::map<Id, Member> members;                               // the others
    Run run;                                                    // id 0: nothing is played
    uint32_t mine = 0;                                          // the run my house belongs to
    FoeState foes[kFoes]; Track foeTrack[kFoes]; double foesAt = -10;   // from the host
    std::vector<Event> log;                                     // everything that has changed in this run
    static constexpr double kRate = 20, kBeat = 1.0;
    size_t sent = 0, got = 0, bad = 0;
private:
    void Read(const Packet& p);
    void All(const std::string& d, bool sure);
    void SendRun(Id to);
    void SendLog(Id to);
    void Keep(const Event& e);
    void Take(const Event& e, Id from);
    Wire& wire;
    std::vector<Note> notes;
    std::vector<std::pair<Id, Event>> waiting;                  // came while my house was still loading
    std::unordered_set<uint64_t> known;
    Id host = 0;
    double now = 0, moveAt = -10, foeAt = -10;
    uint32_t moveSeq = 0, foeSeq = 0, foeSeen = 0, count = 0;
};

// ---- what is the same for everybody in the house: a field of the game that changes, and the method that makes the same change
struct FlagDef {
    const char *cls, *field;
    char type;                                                  // b: a bool; n: a number that only grows; g: an object that is switched on; v: a number that follows whoever moves it
    const char *on, *off;                                       // methods without arguments; none: the field itself is written
    const char* gate;                                           // v: a bool of the same class, true while I am the one who moves it
};
extern const FlagDef kFlags[];
extern const int kFlagCount;
struct CallDef { const char *cls, *method; const char* guard; bool stays; };      // guard: a bool that is already true when there is nothing left to do; stays: kept for those who come later
extern const CallDef kCalls[];
extern const int kCallCount;
extern const char* const kRunPrefs[];                           // the settings of the game that make the run what it is
extern const int kRunPrefCount;
extern const char* const kExits[4];                             // methods of Escapes
extern const char* const kExitNames[4];
int NearestNamed(const std::vector<std::pair<std::string, P3>>& items, const std::string& name, P3 p);      // the thing that is gone, -1
std::string PlainName(const std::string& name);                 // without "(Clone)"

// ---- what the interface sees
enum SteamState { SS_Wait, SS_NoSteam, SS_Offline, SS_Ready };
struct FriendView { Id id = 0, room = 0; std::string name; int state = 0; bool here = false, zen = false; };      // state: 0 offline, 1 online, 2 away; here: plays this very game; zen: in a room of ZenClient
struct MemberView { Id id = 0; std::string name, version; bool me = false, host = false, fits = true, hello = false, inRun = false, ready = false; int ping = -1, held = -1, day = 0; uint8_t flags = 0; Look look; float dist = -1; };
struct Figure { std::string name; P3 p; float yaw = 0; uint8_t flags = 0; int held = -1; Look look; bool solid = false; float k = 1; };      // solid: a body of the game stands there; k: the size, 1 is a man of 1.8
struct PingView { P3 p; std::string name; uint8_t col[3] = {255, 255, 255}; double until = 0; };
struct ChatLine { std::string name, text; uint8_t col[3] = {255, 255, 255}; double at = 0; bool mine = false, sys = false; };
struct Picture { int w = 0, h = 0; std::vector<uint8_t> rgba; };                 // of an account of Steam
struct Shared {
    std::mutex m;
    int rev = 0;                                                // of the members, the friends and the pictures
    bool wantFriends = false;                                   // the interface shows the list
    int size = 4; Id meId = 0; bool endless = false; std::map<Id, std::shared_ptr<const Picture>> pictures;
    int steam = SS_Wait; std::string why, me;
    bool room = false, host = false, busy = false; Id roomId = 0; int access = 0; std::string code;
    std::vector<MemberView> members; std::vector<FriendView> friends; std::vector<ChatLine> chat; int chatRev = 0;
    bool run = false, inRun = false, starting = false, waits = false, able = true, differs = false;      // run: the host plays; waits: I could join; differs: the things lie in other places
    std::vector<Figure> figures; std::vector<PingView> pings; double clock = 0; bool foes = false;
    Id inviteRoom = 0; std::string inviteFrom;
    int shared = 0;                                             // how many changes of the house were carried over
};
extern Shared g_net;

} // namespace net
