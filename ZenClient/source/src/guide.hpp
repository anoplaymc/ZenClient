// ZenClient - routes, the pointer to the next goal, saved moments: pure logic, no engine and no UI.
// The game side is features_guide.inl, the tabs and the overlay are ui_guide.inl.
#pragma once
#include <mutex>
#include <string>
#include <vector>
#include "world.hpp"

namespace guide {
using world::P3;

int ItemOfObject(const std::string& label);         // name of an object lying in the level -> index in kGameItems, -1 unknown
int ItemOfKey(const std::string& key);

// ---- routes
enum StepKind { SK_Item, SK_Place, SK_Note };       // take an item; come to a place; read and go on by hand
struct Step { int kind = SK_Note; std::string item, text; P3 p; };      // item: the key of kGameItems
struct Route { std::string name; std::vector<Step> steps; };
inline constexpr int kMaxSteps = 60, kMaxRoutes = 40;
std::string StepName(const Step& s);
std::string Clean(std::string s, size_t most);      // one line, no control characters, whole UTF-8 letters
std::string RouteText(const Route& r);
std::vector<Route> RoutesParse(const std::string& text);       // always valid routes; what cannot be read is left out
bool RoutesSave(const std::string& path, const std::vector<Route>& r);
int TemplateCount();
Route Template(int i);
// Order in which the places are visited with a short way; stairs count more than metres.
std::vector<int> ShortWay(P3 from, const std::vector<P3>& at);

// How far the player has come along a route.
struct Rules { bool automatic = true, early = true; float reach = 2.f; };     // early: an item taken before its turn counts
class Walk {
public:
    void Set(const Route& r, bool keep);
    void Reset();
    int Step(int held, P3 me, bool control, const Rules& u);    // steps done now
    void Jump(int i);                                           // by hand
    const guide::Step* Now() const { return cur < (int)route.steps.size() ? &route.steps[cur] : nullptr; }
    Route route;
    int cur = 0;
private:
    std::vector<char> taken;                                    // by item: picked up, its step is still ahead
    int last = -1;
    bool used = false, armed = true;
};

// ---- what the interface sees and what it asks for
struct Thing { int item = -1; std::string label; int cat = 0; P3 p; float dist = 0; };      // something lying in the level
struct Target {
    bool has = false, missing = false, manual = false, front = false;       // missing: the item is not in sight of the game now
    std::string name;
    float dist = 0, dy = 0, rx = 0, rz = 1, sx = 0, sy = 0;     // rx, rz: relative to the camera; sx, sy: 0..1 of the screen
};
struct Kit { bool on = false, day = false; int item = -1; std::string mark; };      // what a run begins with
struct Shared {
    std::mutex m;
    bool live = false;
    int cur = 0, held = -1;
    float speed = 0, top = 0;
    Target target;
    std::vector<Thing> things;
    bool moment[3] = {}; int momentItem[3] = {-1, -1, -1};
};
extern Shared g_guide;

} // namespace guide
