// ZenClient - the way through the house, the escapes, the ghost of a run: pure logic, no engine and no UI.
// The game side is features_nav.inl, the tabs and what is drawn in the world are ui_nav.inl, the widgets are ui_hud.inl.
#pragma once
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "guide.hpp"
#include "world.hpp"

namespace nav {
using world::P3;

// ---- the floor of the level: squares of 0.7 m, each linked with the neighbours one can step to
inline constexpr float kStep = 0.7f, kLayer = 0.9f;
inline constexpr int kMaxNodes = 60000;
struct Node { P3 p; int link[8] = {-1, -1, -1, -1, -1, -1, -1, -1}; bool more = false; };      // link: by direction, kDirs
class Grid {
public:
    void Clear();
    int Find(int ix, int iz, float y) const;                    // the node of a square at this height, -1
    int Add(P3 p, bool& fresh);                                 // the node of this place, -1: full
    int Near(P3 p, float reach) const;                          // where one stands next to this place (it can be on a table)
    void Link(int a, int b);                                    // both ways
    void Walked(P3 a, P3 b);                                    // the player went from a to b: that is possible
    bool Clear(P3 a, P3 b) const;                               // a straight walk, all the squares between are linked
    std::vector<Node> n;
    std::unordered_map<int, std::vector<int>> extra;            // links that are not to a neighbour square
    int rev = 0;
private:
    std::unordered_map<uint64_t, std::vector<int>> at;
};
int Square(float v);

// Finds the squares by asking the game about points around the known ones.
using Probe = std::function<bool(P3 from, float radius, P3& hit)>;
class Flood {
public:
    void Clear() { open.clear(); }
    bool Seed(Grid& g, const Probe& ask, P3 p);
    bool Step(Grid& g, const Probe& ask);                       // one square; false: nothing left
    bool Busy() const { return !open.empty(); }
private:
    std::deque<int> open;
};

// Distances from the goals to every square, counted little by little. The way from any place is then known at once.
struct Danger { P3 p; float reach = 6, k = 6; };                // squares near an enemy cost up to k + 1 times more
class Field {
public:
    void Begin(const Grid& g, const std::vector<P3>& goals, const std::vector<Danger>& foes, int stopAt = -1);
    bool Step(const Grid& g, int budget);                       // true: finished
    bool Reached(int node) const { return node >= 0 && node < (int)cost.size() && cost[node] < 1e8f; }
    // From the node to the nearest goal, straightened. which: index of the goal.
    std::vector<P3> Path(const Grid& g, P3 from, int node, int* which = nullptr) const;
    bool done = false;
private:
    std::vector<float> cost, risk;
    std::vector<int> next;
    std::vector<char> shut;
    std::vector<std::pair<float, int>> heap;
    std::vector<P3> goals; std::vector<int> goalNode;
    int stop = -1;
};
float Length(const std::vector<P3>& path);
std::vector<P3> Resample(const std::vector<P3>& path, float step, float most);

enum TurnKind { TN_None, TN_Ahead, TN_Left, TN_Right, TN_Back, TN_Up, TN_Down, TN_Here };
struct Turn { int kind = TN_None; float in = 0; };
Turn NextTurn(const std::vector<P3>& path, float yaw);          // yaw: 0 along z, clockwise from above

// ---- from the world to the screen, with parts behind the camera cut off
struct Camera {
    bool ok = false;
    P3 pos, r, u, f; float tx = 1, ty = 1;                      // tangents of half the view
    P3 View(P3 p) const;                                        // right, up, forward
    bool Point(P3 p, float& x, float& y) const;                 // 0..1 of the screen; false: behind
    int Poly(const P3* in, int n, float (*out)[2]) const;       // a convex polygon; out holds n + 1 points
};

// ---- the escapes
enum Exit { EX_Door, EX_Car, EX_Robot, EX_Spider, EX_Stash, EX_Count };
extern const char* const kExitNames[EX_Count];
struct StepDef {
    int exit; const char* name;
    const char* item[3];                                        // any of them; none: something to do by hand
    const char* place[4];                                       // fields of HandlePuzzles; "@Name": an object of the level
    const char* flag; float need;                               // need 0: a bool, otherwise a number that has to be reached
    int after;                                                  // 0 any time, 1 after the step before, 2 after all the others of this exit
    bool extra;                                                 // not counted: it is not certain that the exit needs it
};
extern const StepDef kSteps[];
extern const int kStepCount;
inline constexpr int kMaxEscape = 64;
struct Spot { P3 p; bool has = false, active = false; };
struct Facts {
    bool live = false, doorFree = false;
    int el = 0, version = 0, diff = 0;                          // settings of the run that decide what the door needs
    bool known[kMaxEscape] = {}, done[kMaxEscape] = {};
    Spot place[kMaxEscape][4];
};
bool Needed(const Facts& f, int step);                          // has to be done for this exit in this run
void Count(const Facts& f, int exit, int& done, int& all);
bool Ready(const Facts& f, int step);                           // what comes before it is done
bool Fits(int step, int item);
bool PlaceOf(const Facts& f, int step, P3 me, P3& out);         // the nearest one, those that are switched on first
int BestExit(const Facts& f);                                   // where the most is done
std::vector<int> UsesOf(const Facts& f, int item);              // steps that wait for this item
enum AdviceKind { AD_None, AD_Take, AD_Use, AD_Do, AD_Search, AD_Done };
struct Advice { int kind = AD_None, step = -1, item = -1, exit = -1; bool has = false; P3 p; };
Advice Advise(const Facts& f, int exit, int held, const std::vector<guide::Thing>& things, P3 me);     // exit < 0: the best one
std::string AdviceText(const Advice& a);

// ---- the ghost: a run that walks next to the player
struct Pose { P3 p; float yaw = 0; };
inline constexpr float kPose = 0.1f;
inline constexpr int kMostPoses = 24000, kMostGhosts = 30;
inline constexpr const char* kLastGhost = "ghost_last.txt";     // the last run, always overwritten
struct Ghost {
    std::string name; int scene = 0; long long when = 0;
    std::vector<Pose> s;
    float Metres() const;
};
struct GhostInfo { std::string file, name; int scene = 0; long long when = 0; float time = 0, metres = 0; };
std::string GhostText(const Ghost& g);
bool GhostParse(const std::string& text, Ghost& out);
bool GhostSave(const std::string& file, const Ghost& g);        // file: a name inside Dir()
bool GhostLoad(const std::string& file, Ghost& out);
bool GhostDelete(const std::string& file);
std::vector<GhostInfo> GhostList();
class Recorder {
public:
    void Clear() { s.clear(); wait = 0; }
    void Push(float dt, P3 p, float yaw);
    std::vector<Pose> s;
private:
    float wait = 0;
};
class Replay {
public:
    void Set(Ghost g);
    void Start(float at = 0) { t = at; }
    void Step(float dt) { t += dt; }
    bool Has() const { return ghost.s.size() > 1; }
    bool Over() const { return t > (ghost.s.size() - 1) * kPose; }
    Pose Now() const { return At(t); }
    Pose At(float when) const;
    std::vector<P3> Trail(float seconds) const;                 // behind it, the newest first; ends at a teleport
    int NearestTo(P3 me, float reach) const;                    // a sample, -1
    bool Ahead(P3 me, float& metres) const;                     // > 0: the player is ahead of the ghost
    Ghost ghost;
    float t = 0;
private:
    std::vector<float> way;
};

// ---- what the enemies do
enum FoeState { FS_None, FS_Idle, FS_Patrol, FS_Sound, FS_Search, FS_Chase, FS_Blind, FS_Down, FS_Count };
extern const char* const kFoeStates[FS_Count];
struct FoeView { P3 p; float yaw = 0, dist = 0; int type = 0, state = FS_None; std::string label; bool goes = false; P3 to; std::vector<P3> path; };

// ---- what the interface sees
enum PathState { PS_None, PS_Search, PS_Found, PS_NoWay };
struct Shared {
    std::mutex m;
    bool live = false, building = false, mesh = false;          // mesh: the game answers questions about its floor
    int nodes = 0, floorRev = 0; std::vector<P3> floor;
    Camera cam;
    int state = PS_None; std::vector<P3> path; float metres = 0; Turn turn; std::string goal; int from = 0;      // from: GoalFrom
    std::vector<FoeView> foes;
    std::vector<P3> hides; bool hiding = false; std::vector<guide::Thing> things;
    Facts facts; Advice advice; int held = -1; std::vector<int> uses;
    bool ghostOn = false, ghostOver = false, aheadOk = false; Pose ghost; std::vector<P3> trail; float ahead = 0;
    bool ghostHas = false; std::string ghostName; float recorded = 0;
    std::vector<GhostInfo> ghosts;
};
extern Shared g_nav;
enum GoalFrom { GF_None, GF_Find, GF_Route, GF_Escape, GF_Hide };

} // namespace nav
