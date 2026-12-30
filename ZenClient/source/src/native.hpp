// ZenClient - when a screen of the main menu is shown in the game's own look, this decides when the custom one returns.
// A screen is the sorted list of its controls (addresses). Used by features.cpp; plain logic, tested without the game.
#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <vector>

struct NativeWatch {
    using Ids = std::vector<uintptr_t>;
    std::vector<Ids> path;        // screens from the first one to the current one
    Ids last;                     // seen at the previous look: a screen counts when it stays for two of them
    bool on = false, seen = false, manual = false;
    float t = 0.f;

    // The same screen. After a visit a control may be missing (something was bought), but never a new one:
    // that is a window opened above the screen.
    static bool Same(const Ids& now, const Ids& old) {
        if (now.empty() || old.empty()) return false;
        if (now == old) return true;
        return now.size() < old.size() && now.size() * 10 >= old.size() * 7 && std::includes(old.begin(), old.end(), now.begin(), now.end());
    }
    int Find(const Ids& ids) const { for (int i = (int)path.size() - 1; i >= 0; --i) if (Same(ids, path[i])) return i; return -1; }
    void Push(const Ids& ids) {
        if (ids.empty()) return;
        if (int i = Find(ids); i >= 0) path.resize(i + 1);
        else { path.push_back(ids); if (path.size() > 16) path.erase(path.begin()); }
    }
    // The custom menu shows this.
    void See(const Ids& ids) { if (ids == last) Push(ids); last = ids; }
    // byHand: until Stop, otherwise until the screen it was started on (or one before it) is back.
    void Start(const Ids& ids, bool byHand) { Push(ids); on = true; seen = false; manual = byHand; t = 0.f; }
    void Stop() { on = false; last.clear(); }
    void Reset() { *this = NativeWatch{}; }
    // The game's own menu shows this. True: the custom one takes over again.
    bool Step(const Ids& ids, float dt) {
        if (!on || manual) return false;
        t += dt;
        if (ids.empty()) { seen = true; return false; }
        const int i = Find(ids);
        if (i < 0) { seen = true; return false; }
        if (seen || i + 1 < (int)path.size() || t > 3.f) { Stop(); return true; }      // 3 s: the button has opened nothing
        return false;
    }
};
