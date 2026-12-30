// ZenClient - the timer of a run: records and splits. The time itself is always the game's own (PlayerStatus.TimerCurrentRun).
// The game side is features_timer.inl, the widget and the list of records are ui_timer.inl.
#pragma once
#include <mutex>
#include <string>
#include <vector>

namespace tmr {

struct Split { int step = 0; float t = 0; };                    // step: index in nav::kSteps
struct Run {
    int exit = 0, diff = 0; float time = 0; long long when = 0;  // exit: nav::Exit, diff: the game's difficulty
    std::vector<Split> s;
    const Split* At(int step) const;
};

std::string Clock(float t, int digits);                         // "12:34.56", "1:02:03.4"; cut, not rounded, like the game's timer
std::string Gap(float d, int digits);                           // "+3.21", "–0.50", "+1:02.33"

// The best run of every exit on every difficulty.
class Book {
public:
    bool Parse(const std::string& text);                        // broken lines are left out; false: not such a file
    std::string Text() const;
    const Run* Find(int exit, int diff) const;
    const Run* Fastest(int diff) const;
    bool Add(const Run& r);                                     // true: the best one now
    bool Remove(int exit, int diff);
    std::vector<Run> best;
};
std::string BookPath();

// One run, from the game's numbers.
enum Event { EV_None, EV_New, EV_Done };
struct Watch {
    bool on = false, done = false, dirty = false;               // dirty: something made the run easier, no record
    float time = 0;
    std::vector<Split> s;
    int Step(float t, bool stopped);
    void Passed(int step);
    void Clear() { *this = Watch(); }
};

struct Shared {
    std::mutex m;
    bool live = false, done = false, dirty = false, record = false, hasBase = false;
    float time = 0; int exit = -1, diff = 0;                    // exit: known when the run is over
    std::vector<Split> s; Run base;                             // base: what the run is compared with
    std::vector<Run> best; int bestRev = 0;
};
extern Shared g_timer;

} // namespace tmr
