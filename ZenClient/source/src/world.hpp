// ZenClient - the map, the rewind, the automation rules and the log of the runs: pure logic, no engine and no UI.
// The game side is features_world.inl, the tabs are ui_world.inl.
#pragma once
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace world {

struct P3 { float x = 0, y = 0, z = 0; };          // y: the soles, not the middle of the body
float Dist(P3 a, P3 b);
inline constexpr int kWorldTab = 12;                // the menu tab with the map: only then the items are collected

// ---- map: squares of half a metre where somebody has walked
inline constexpr float kCell = 0.5f, kStorey = 1.f;
struct Cell { P3 p; int visits = 0; bool mine = false; };      // mine: the player stood there, p is that exact spot
struct Mark { std::string name; P3 p; };
class Map {
public:
    bool Add(P3 p, bool mine);                                 // true: something new to draw
    bool Nearest(P3 to, float reach, P3& out) const;           // a spot where the player has stood
    bool Save(const std::string& path) const;
    bool Load(const std::string& path);                        // a damaged file leaves the map empty
    void Clear() { cells.clear(); }
    std::unordered_map<uint64_t, Cell> cells;
    std::vector<Mark> marks;
};
std::vector<float> Floors(const std::vector<Cell>& cells);     // heights of the storeys, from the lowest
int FloorOf(const std::vector<float>& floors, float y);

// ---- rewind
struct Foe { uintptr_t id; P3 p; };
struct Sample { P3 p; float t = 0, danger = -1; std::vector<Foe> foes; };
class History {
public:
    static constexpr float kStep = 0.1f, kKeep = 60.f;
    void Push(float dt, P3 p, float danger, std::vector<Foe> foes);      // every frame, keeps one sample per kStep
    bool Back(float seconds, Sample& out);                               // drops what is newer; false: nothing left
    float Length() const { return s.empty() ? 0.f : now - s.front().t; }
    void Clear() { s.clear(); now = 0; }
    std::deque<Sample> s;
    float now = 0;
};

// ---- automation
enum Cond { WC_Near, WC_Far, WC_Rush, WC_Still, WC_Time, WC_Day, WC_Count };
enum Act { WD_Invisible, WD_Freeze, WD_God, WD_Slow, WD_Speed, WD_HoldCount, WD_Tell = WD_HoldCount, WD_Rewind, WD_Return, WD_Count };
struct Rule { bool on = true; int cond = WC_Near, who = 0; float val = 5; int act = WD_Invisible; };      // who: 0 anybody, NPC type + 1
inline constexpr int kMaxRules = 12;
void CondRange(int cond, float& lo, float& hi, float& def);
std::string RulesText(const std::vector<Rule>& r);
std::vector<Rule> RulesParse(const std::string& s);            // always valid rules
struct Senses { std::vector<float> dist; float still = 0, time = 0; int day = 0; };      // dist: by NPC type, < 0 nobody
class Brain {
public:
    void Set(const std::vector<Rule>& r) { rules = r; st.assign(r.size(), {}); }
    unsigned Step(float dt, const Senses& s, std::vector<int>& fired);      // bits of the held actions; fired: indices of rules
    void Reset() { st.assign(rules.size(), {}); }
    unsigned Active() const;                                                // bit per rule
    std::vector<Rule> rules;
private:
    struct St { bool on = false; float hold = 0, cool = 0, last = -1, rush = 0; };
    std::vector<St> st;
};

// ---- runs
inline constexpr int kGraph = 48;
struct Run {
    long long start = 0;
    float time = 0, dist = 0, nearest = -1;
    int meets = 0, caught = 0, day = 0, rewinds = 0, jumps = 0;
    int graph[kGraph] = {};                                    // nearest enemy, decimetres; -1 nobody
};
class Log {
public:
    void Begin(long long now);
    void Step(float dt, P3 p, float danger, int day);          // danger: distance to Granny, Grandpa or Slendrina
    void Jumped() { has = false; }                             // a teleport is not a walk
    void Caught() { ++cur.caught; }
    bool End();                                                // true: long enough to be kept
    bool Save(const std::string& path) const;
    void Load(const std::string& path);
    std::vector<float> Curve(int n) const;
    std::vector<Run> runs;                                     // the newest first
    Run cur;
    bool on = false;
private:
    std::vector<float> curve;
    float step = 1, wait = 0;
    P3 at;
    bool has = false, close = false;
};

// ---- what the interface sees
struct Seen { P3 p; std::string label; int type = 0; };
struct Shared {
    std::mutex m;
    bool live = false, control = false;                        // in a run; the player can move (not in bed, not caught)
    P3 me; float yaw = 0;
    std::vector<Seen> foes, items;
    std::vector<Cell> cells; int cellsRev = 0;
    std::vector<Mark> marks;
    std::vector<float> danger; float history = 0;
    bool rewinding = false; float rewound = 0;
    unsigned hold = 0, active = 0;                             // actions held by the rules; rules at work
    Run cur; std::vector<float> curve; bool runOn = false;
    std::vector<Run> runs;
};
extern Shared g_world;
bool WriteAll(const std::string& path, const std::string& text);      // creates the folder
std::string Dir();                                             // ...\ZenClient\configs\world\  (updates keep it)

} // namespace world
