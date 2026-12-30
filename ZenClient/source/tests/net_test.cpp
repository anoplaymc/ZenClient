// g++ -std=c++20 -I../src net_test.cpp ../src/net.cpp ../src/nav.cpp ../src/world.cpp -static -o net_test.exe
// Two, three and four players over a fake network that loses, delays and mixes up the messages.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include "net.hpp"
using namespace net;
static int bad = 0, n = 0;
#define T(x) do { ++n; if (!(x)) { ++bad; printf("FAIL %d: %s\n", __LINE__, #x); } } while (0)

struct Net {
    struct Item { double at; Id from, to; std::string d; bool sure; };
    std::vector<Item> q; std::vector<Id> in; Id host = 0; double now = 0, delay = 0.06; int loss = 0;
    std::map<std::pair<Id, Id>, double> last;                   // the certain ones come in order
};
struct Fake : Wire {
    Net& net; Id me; Fake(Net& a, Id i) : net(a), me(i) {}
    bool In() const { return std::find(net.in.begin(), net.in.end(), me) != net.in.end(); }
    Id Me() const override { return me; }
    Id Host() const override { return In() ? net.host : 0; }
    std::vector<Id> Members() const override { return net.in; }
    std::string NameOf(Id i) const override { return "p" + std::to_string(i); }
    void Send(Id to, const std::string& d, bool sure) override {
        if (!sure && rand() % 100 < net.loss) return;
        double at = net.now + net.delay * (0.5 + (rand() % 100) / 100.0);
        if (sure) { double& l = net.last[{me, to}]; at = std::max(at, l + 1e-6); l = at; }
        net.q.push_back({at, me, to, d, sure});
    }
    bool Take(Packet& o) override {
        int best = -1;
        for (size_t i = 0; i < net.q.size(); ++i) if (net.q[i].to == me && net.q[i].at <= net.now && (best < 0 || net.q[i].at < net.q[best].at)) best = (int)i;
        if (best < 0) return false;
        o = {net.q[best].from, net.q[best].d}; net.q.erase(net.q.begin() + best);
        return true;
    }
};
struct Man {
    Fake wire; Session s; std::vector<Note> notes; std::map<int, float> flags; std::vector<Event> got;
    Man(Net& net, Id i) : wire(net, i), s(wire) { s.version = "3.1.6"; s.name = "Игрок " + std::to_string(i); }
    void Tick(double t) { s.Tick(t); for (auto& x : s.TakeNotes()) { if (x.kind == NK_Event) { got.push_back(x.e); if (x.e.kind == WE_Flag) flags[x.e.idx] = x.e.v; } notes.push_back(x); } }
    int Count(int kind) const { int c = 0; for (auto& x : notes) c += x.kind == kind; return c; }
};
static void Go(Net& net, std::vector<Man*> all, double sec) { for (double e = net.now + sec; net.now < e;) { net.now += 1 / 60.0; for (auto* m : all) m->Tick(net.now); } }
static Event Flag(int i, float v) { Event e; e.kind = WE_Flag; e.idx = i; e.v = v; return e; }
static Run MakeRun(uint32_t id) { Run r; r.id = id; r.seed = 4242; r.prefs = {{"Diff", 2}, {"Granny", 1}}; return r; }

int main() {
    // ---- bytes
    { Writer w; w.U8(7); w.U16(65000); w.U32(4000000000u); w.U64(1ull << 60); w.I32(-5); w.F(1.5f); w.Str("Привет"); w.P({1, 2, 3});
      Reader r(w.s); T(r.U8() == 7); T(r.U16() == 65000); T(r.U32() == 4000000000u); T(r.U64() == 1ull << 60); T(r.I32() == -5); T(r.F() == 1.5f); T(r.Str() == "Привет"); T(r.P().z == 3); T(r.End());
      for (size_t i = 0; i < w.s.size(); ++i) { std::string cut = w.s.substr(0, i); Reader q(cut); q.U8(); q.U16(); q.U32(); q.U64(); q.I32(); q.F(); q.Str(); q.P(); T(!q.End()); } }
    { Writer w; w.F(NAN); w.F(1e30f); Reader r(w.s); r.F(); T(!r.ok); }
    T(CleanText("  a\nb\x01 \xFF\xC3 ", 50) == "a b"); T(CleanText("Привет", 3) == "При"); T(CleanText("a\xE2\x80\xAE" "b", 9) == "ab"); T(CleanText("\xF0\x9F\x98\x80", 9).size() == 4); T(CleanText("   ", 9).empty());
    // ---- code
    for (int i = 0; i < 2000; ++i) { Id v = 0x0186000000000000ull | (uint32_t)(rand() * 65536u + rand() + 1); std::string c = CodeOf(v); T(c.size() == 9 && RoomOf(c) == v); }
    { std::string c = CodeOf(0x0186000012345678ull), low = c; for (char& x : low) x = (char)tolower(x); T(RoomOf(low) == 0x0186000012345678ull);
      int missed = 0; for (size_t i = 0; i < c.size(); ++i) if (c[i] != '-') { std::string d = c; d[i] = d[i] == '7' ? '8' : '7'; missed += RoomOf(d) != 0 && RoomOf(d) != 0x0186000012345678ull; } T(missed <= 1); }
    T(!RoomOf("")); T(!RoomOf("абв")); T(!RoomOf("ZZZZ-ZZZZ")); T(CodeOf(5).empty());
    // ---- movement
    { Track t; for (int i = 0; i < 20; ++i) t.Push(i * 0.066, (uint32_t)(i * 66), {i * 0.2f, 0, 0}, 3.1f + i * 0.02f);
      P3 p; float y, prev = -1; bool smooth = true; for (double q = 0.2; q < 1.3; q += 0.016) { t.At(q, p, y); if (p.x < prev || (prev >= 0 && p.x - prev > 0.12f)) smooth = false; prev = p.x; } T(smooth); T(std::fabs(t.Speed() - 3.f) < 0.3f);
      t.Push(2, 2000, {50, 0, 0}, 0); t.At(2, p, y); T(p.x == 50); }
    // an enemy at 6 units a second over a bad line: messages come 20 to 170 ms late, every tenth is lost. No jumps, no steps back
    for (int seed = 1; seed < 6; ++seed) { srand(seed); Track t; Glide g; std::vector<std::pair<double, int>> q; for (int i = 0; i < 400; ++i) if (rand() % 10) q.push_back({i * 0.05 + 0.02 + (rand() % 150) / 1000.0, i}); std::sort(q.begin(), q.end());
      size_t at = 0; int last = -1; float prev = -1, most = 0, back = 0; for (double n = 0; n < 19; n += 1 / 60.0) { for (; at < q.size() && q[at].first <= n; ++at) if (q[at].second > last) { last = q[at].second; t.Push(n, (uint32_t)(last * 50 + 4000000000u), {last * 0.3f, 0, 0}, 0); }
        P3 p; float y; if (!t.At(n, p, y)) continue; g.To(p, y, 1 / 60.f); if (n > 4 && prev >= 0) { most = std::max(most, p.x - prev); back = std::max(back, prev - p.x); } prev = p.x; }
      T(most < 0.16f && back <= 0.001f && t.Lag() < 0.5 - 4000000000.0 / 1000 * 0); if (most >= 0.16f || back > 0.001f) printf("  step %.3f back %.3f\n", most, back); }
    { Glide g; P3 p{0, 0, 0}; float y = 0; g.To(p, y, 0.016f); p = {1, 0, 0}; g.To(p, y, 0.016f); T(p.x < 0.2f); for (int i = 0; i < 60; ++i) { p = {1, 0, 0}; g.To(p, y, 0.016f); } T(std::fabs(p.x - 1) < 0.01f); p = {30, 0, 0}; g.To(p, y, 0.016f); T(p.x == 30); }
    // ---- two players, a bad network
    srand(5);
    { Net net; net.in = {1, 2}; net.host = 1; net.loss = 25; net.delay = 0.12;
      Man a(net, 1), b(net, 2); Go(net, {&a, &b}, 3);
      T(a.s.members.size() == 1 && a.s.members[2].hello && a.s.members[2].name == "Игрок 2"); T(b.s.members[1].hello); T(a.Count(NK_Joined) == 1 && b.Count(NK_Joined) == 1);
      T(a.s.members[2].ping > 60 && a.s.members[2].ping < 500); T(a.s.IsHost() && !b.s.IsHost());
      a.s.Chat("Привет!"); b.s.Ping({1, 2, 3}); Go(net, {&a, &b}, 1); T(b.Count(NK_Chat) == 1); T(a.Count(NK_Ping) == 1);
      for (int i = 0; i < 40; ++i) b.s.Chat("флуд"); Go(net, {&a, &b}, 1); T(a.Count(NK_Chat) < 10);
      b.s.Begin(MakeRun(9)); T(!b.s.run.id);                    // only the host
      a.s.Begin(MakeRun(77)); a.s.Ready(77); a.s.Tell(Flag(3, 1)); a.s.Tell(Flag(4, 1)); a.s.Tell(Flag(4, 0)); Go(net, {&a, &b}, 1);
      T(b.Count(NK_Start) == 1 && b.s.run.id == 77 && b.s.run.seed == 4242 && b.s.run.prefs.size() == 2); T(b.got.empty());        // his house is not loaded
      b.s.Ready(77); Go(net, {&a, &b}, 1); T(b.flags[3] == 1 && b.flags.count(4) && b.flags[4] == 0); T(b.got.size() == 2); T(a.s.members[2].ready); T(a.s.log.size() == 2 && b.s.log.size() == 2);
      b.s.Tell(Flag(5, 1)); Event it; it.kind = WE_ItemGone; it.name = "SafeKey"; it.p = {1, 1, 1}; b.s.Tell(it); Go(net, {&a, &b}, 1); T(a.flags[5] == 1); T(a.got.size() == 2 && a.got[1].name == "SafeKey");
      Pose p; for (int i = 0; i < 120; ++i) { p.p = {i * 0.05f, 0, 0}; p.flags = PF_Moving; b.s.Move(p); FoeState f[kFoes]; f[0].on = true; f[0].p = {5, 0, i * 0.02f}; f[0].anim = "Walk"; f[0].target = 2; f[2].on = true; f[2].p = {1, 2, 3}; f[2].anim = "Crawl"; a.s.Foes(f); Go(net, {&a, &b}, 1 / 60.0); }
      T(a.s.members[2].hasPose && a.s.members[2].pose.p.x > 4); T(b.s.foes[0].on && b.s.foes[0].anim == "Walk" && b.s.foes[0].target == 2 && !b.s.foes[1].on); T(b.s.foes[2].on && b.s.foes[2].p.z == 3 && b.s.foes[2].anim == "Crawl"); T(net.now - b.s.foesAt < 0.6);
      // his house again: the same run from the morning on, with everything that has been done
      b.got.clear(); b.s.Ready(0); a.s.Tell(Flag(6, 1)); Go(net, {&a, &b}, 0.5); T(b.got.empty()); b.s.Ready(77); Go(net, {&a, &b}, 1); T(b.got.size() == a.s.log.size()); T(b.flags[6] == 1);
      a.s.Stop(); Go(net, {&a, &b}, 1); T(b.Count(NK_Stop) == 1 && !b.s.run.id);
      // ---- the third comes in the middle
      a.s.Begin(MakeRun(78)); a.s.Ready(78); Go(net, {&a, &b}, 1); b.s.Ready(78); a.s.Tell(Flag(1, 1)); b.s.Tell(Flag(2, 1)); Go(net, {&a, &b}, 1);
      net.in.push_back(3); Man c(net, 3); Go(net, {&a, &b, &c}, 3); T(c.s.run.id == 78); c.s.Ready(78); Go(net, {&a, &b, &c}, 1); T(c.flags[1] == 1 && c.flags[2] == 1);
      // ---- the host goes away: another one is the host, the run goes on
      net.in = {2, 3}; net.host = 2; Go(net, {&b, &c}, 1); T(b.s.IsHost() && b.s.run.id == 78 && b.Count(NK_Left) == 1 && b.Count(NK_Host) == 1);
      b.s.Tell(Flag(7, 1)); FoeState f[kFoes]; f[1].on = true; for (int i = 0; i < 8; ++i) { b.s.Foes(f); Go(net, {&b, &c}, 0.12); } T(c.flags[7] == 1); T(c.s.foes[1].on);
      net.in = {2}; Go(net, {&b, &c}, 1); T(b.s.members.empty() && c.s.members.empty() && !c.s.run.id); }
    // ---- strangers and damaged messages
    { Net net; net.in = {1, 2}; net.host = 1; Man a(net, 1), b(net, 2); Go(net, {&a, &b}, 2); a.s.Begin(MakeRun(5)); a.s.Ready(5); b.s.Ready(5); Go(net, {&a, &b}, 1);
      Fake x(net, 66); Writer w; w.U8(3); w.Str("я чужой"); x.Send(1, w.s, true); Go(net, {&a, &b}, 1); T(!a.Count(NK_Chat)); T(a.s.bad == 1);
      Writer st; st.U8(5); st.U32(99); st.I32(1); st.U8(31); st.U8(0); b.wire.Send(1, st.s, true); Go(net, {&a, &b}, 1); T(a.s.run.id == 5);       // a guest cannot start a run
      Writer pr; pr.U8(5); pr.U32(100); pr.I32(1); pr.U8(31); pr.U8(2); pr.Str("Coins"); pr.I32(9999); pr.Str("Diff"); pr.I32(3); a.wire.Send(2, pr.s, true); Go(net, {&a, &b}, 1); T(b.s.run.id == 100 && b.s.run.prefs.size() == 1 && b.s.run.prefs[0].first == "Diff");
      for (int i = 0; i < 60000; ++i) { std::string d; int len = rand() % 70; d += (char)(2 + rand() % 14); for (int k = 0; k < len; ++k) d += (char)rand(); net.q.push_back({net.now, i & 1 ? Id(1) : Id(2), i & 1 ? Id(2) : Id(1), d, true}); if (i % 500 == 0) Go(net, {&a, &b}, 0.02); }
      Go(net, {&a, &b}, 1); T(a.s.bad > 10000); }
    { Net net; net.in = {1, 2}; net.host = 1; Man a(net, 1), b(net, 2); Writer w; w.U8(1); w.U16(9); w.Str("9.9"); b.wire.Send(1, w.s, true); a.Tick(0.5); net.now = 1; a.Tick(1); T(a.Count(NK_Version) == 1 && !a.s.members[2].fits); }
    // ---- the flood of a whole log and four players who all change the same thing
    { Net net; net.in = {1, 2, 3, 4}; net.host = 1; std::vector<std::unique_ptr<Man>> m; std::vector<Man*> all; for (int i = 1; i <= 4; ++i) { m.push_back(std::make_unique<Man>(net, i)); all.push_back(m.back().get()); }
      Go(net, all, 2); m[0]->s.Begin(MakeRun(1)); m[0]->s.Ready(1); Go(net, all, 1); for (int i = 0; i < 1500; ++i) { Event e; e.kind = WE_ItemDrop; e.p = {(float)i, 0, 0}; m[0]->s.Tell(e); }
      Go(net, all, 1); for (int i = 1; i < 4; ++i) m[i]->s.Ready(1); Go(net, all, 2); for (int i = 1; i < 4; ++i) T(m[i]->got.size() == 1500);
      for (int i = 0; i < 4; ++i) m[i]->s.Tell(Flag(9, 1)); Go(net, all, 1); for (auto& x : m) T(x->s.log.size() == 1501); }
    // ---- tables, names
    for (int i = 0; i < kFlagCount; ++i) { const auto& f = kFlags[i]; T(strchr("bngv", f.type)); T(f.type != 'v' || f.gate); }
    T(kFlagCount < 250 && kCallCount < 250);
    { std::vector<std::pair<std::string, P3>> v = {{"Key(Clone)", {0, 0, 0}}, {"Key", {5, 0, 0}}, {"Gas", {30, 0, 0}}}; T(NearestNamed(v, "Key", {4, 0, 0}) == 1); T(NearestNamed(v, "Gas", {0, 0, 0}) == 2); T(NearestNamed(v, "Key", {90, 0, 0}) == -1); T(NearestNamed(v, "No", {}) == -1); }
    printf("net: %d checks, %d failed\n", n, bad);
    return bad != 0;
}
