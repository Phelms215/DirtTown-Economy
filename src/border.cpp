#include "border.h"
#include "company/edge.h"
#include "fleet.h"
#include "game/game.h"
#include "host.h"
#include "hq.h"
#include "loose.h"
#include "screen.h"
#include "sell.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace border {
static const MLApi* ml; static const char* MOD;
static economy::Edge& edge = *new economy::Edge; static unsigned ticks = 0; static bool on = true, known = false; static double was[2], here[2]; static bool seated = false, fresh = true;
static economy::Wall& wall = *new economy::Wall; static std::vector<economy::Plan>& train = *new std::vector<economy::Plan>; static bool stops = true, near_ = false, loose_ = false, stopped = false; static double last[2]; static uintptr_t lately = 0; static int shut = 0;      // train: what the player drives and pulls. lately: what they were in a tick ago. shut: ticks since the window went
static uintptr_t sat = 0;                                          // the machine the player sits in, or sat in last
static char key[32] = "", mark[32] = ""; static std::vector<economy::Lot>& load = *new std::vector<economy::Lot>; static economy::Prompt& ask = *new economy::Prompt;      // load: what is on the truck, while the card is up
constexpr int LOOK = 30; constexpr double CLOSE = 25;              // ticks between two looks; m the player may have walked from the machine since

void Init(const MLApi* a, const char* m) { ml = a; MOD = m; }
void Site(uintptr_t site) {
    ticks = 0; sat = 0; fresh = true; load.clear(); game::Leave(0); wall.Open(); train.clear(); near_ = loose_ = stopped = false; lately = 0; shut = 0; double e[4]; economy::Plot p; known = game::Extents(site, e);
    if (known) p = { e[0], e[1], e[2], e[3], [site](double x, double z) { return std::isfinite(game::Ground(site, (float)x, (float)z)); } }; else ml->Log(MOD, "how large this map is cannot be read: nobody is asked at its edge"); edge.Open(std::move(p));
}
static uintptr_t Seat(uintptr_t site) { const uintptr_t m = ml->Controlled(site); char n[96]; return m && game::Name(m, n, sizeof n) && !strstr(n, "walker") && !strstr(n, "avatar") ? m : 0; }
static double Reach(uintptr_t site, uintptr_t m) { for (size_t i = 0; m && i < game::Machines(site); i++) if (game::Machine(site, i) == m) return 5 + std::clamp((double)game::Radius(site, i), 0., 9.); return 5; }      // its own place is in its middle, and its nose comes first
static bool Busy(bool hands = true) {                                               // a tool in the hands has a card of its own
    const PlannerApi* plan = host::Planner(); const HandToolsApi* hand = host::HandTools(); const char* held = hand && !seated ? hand->Held() : nullptr;
    return (hands && held && *held) || screen::IsOpen() || loose::Placing() || !hq::Marking().empty() || fleet::Packing() || (plan && plan->IsOpen());
}
static uintptr_t Machine(uintptr_t site) {                         // the one they sit in, or just got out of
    uintptr_t m = Seat(site); if (!m) { double p[3]; for (size_t i = 0; sat && i < game::Machines(site); i++) if (game::Machine(site, i) == sat && game::Where(sat, p) && std::hypot(p[0] - here[0], p[2] - here[1]) < CLOSE) m = sat; } return m;
}
uintptr_t Loaded(uintptr_t site) { double p[3]; const uintptr_t m = known ? Machine(site) : 0; return m && game::Where(m, p) && edge.Away(p[0], p[2], CLOSE) < CLOSE ? m : 0; }
static bool Onward() {                                             // there is another map to go to
    const auto& all = host::Places(); return game::CanLeave() && (all.empty() || std::any_of(all.begin(), all.end(), [](const host::Place& p) { return !host::Is(p, host::Map()); }));
}
bool Stopped() { return stopped; }
bool Turns() { return !loose_; }
constexpr double NEAR_ = 60; constexpr int AGAIN = 10, WAITS = 40;      // m; ticks between two looks at what hangs on what; until the player is turned round
static void Hold(uintptr_t site, const double me[3]) {
    const uintptr_t m = ml->Controlled(site), in = Seat(site); if (!m) { lately = 0; return; }
    if (ticks % AGAIN == 0 || m != lately) { near_ = edge.Away(me[0], me[2], NEAR_) < NEAR_; train.clear(); if (near_ && in) train = fleet::Train(site, in, &loose_); if (!in) loose_ = false; }
    const double u = m == lately ? me[0] - last[0] : 0, v = m == lately ? me[2] - last[1] : 0; last[0] = me[0]; last[1] = me[2]; lately = m;
    if (stopped && !screen::IsOpen()) {                           // the window is shut: they go to another map, or stay
        if (fleet::Leaving() || game::Going(site)) shut = 0;
        else if (++shut >= WAITS) { stopped = false; shut = 0; if (loose_) ml->Toast("This is the edge of the map: turn around"); else if (double to = 0; !fleet::Turn(site, m, edge, &to)) ml->Toast("There is no room to turn you around here"); else { wall.Open(); lately = 0; game::LookAt(site, (float)to); ml->Log(MOD, "turned around at the edge of the map"); } }
        return;
    }
    if (!near_) return; std::vector<economy::Plan> parts = train; float yaw = 0; bool known_yaw = false; for (size_t i = 0; i < game::Machines(site) && !known_yaw; i++) if (game::Machine(site, i) == m) known_yaw = game::Yaw(site, i, &yaw);
    if (parts.empty()) { float e[4] = { -.35f, .35f, -.35f, .35f }; if (in) for (size_t i = 0; i < game::Machines(site); i++) if (game::Machine(site, i) == m) game::Footprint(site, i, e); parts.resize(1); for (int k = 0; k < 4; k++) parts[0].e[k] = e[k]; } else for (size_t k = 1; k < parts.size(); k++) { parts[k].x += me[0] - parts[0].x; parts[k].z += me[2] - parts[0].z; }      // those were looked at a moment ago
    parts[0].x = me[0]; parts[0].z = me[2]; if (known_yaw) parts[0].yaw = yaw; if (!train.empty()) for (size_t k = 0; k < parts.size(); k++) { train[k].x = parts[k].x; train[k].z = parts[k].z; }
    economy::Plan back; if (!wall.Step(edge, m, parts, u, v, &back)) return;
    if (!fleet::Lay(site, m, back)) { static bool said = false; if (!said) { said = true; ml->Log(MOD, "the player could not be stopped at the edge of the map"); } return; }
    lately = 0; if (!stopped) ml->Log(MOD, "stopped at the edge of the map, %.1f %.1f", back.x, back.z);
    if (on && !stopped && host::Usable(nullptr) && !Busy(false)) { edge.Done(); stopped = true; shut = 0; screen::AtEdge(); stopped = screen::IsOpen(); }
}
void Keys(uintptr_t site) {
    if (load.empty() || !edge.Up() || Busy() || !ml->KeyPressed(MOD, "mark")) return; std::string said; sell::Do(site, Loaded(site), true, &said); ml->Toast(said.c_str()); load.clear(); edge.Done();
}
void Tick(uintptr_t site, const double me[3]) {
    if (!known) return; here[0] = me[0]; here[1] = me[2]; if (stops) Hold(site, me);
    if (ticks++ % LOOK == 0) {
        char s[16] = ""; on = !ml->Setting(MOD, "ask at the edge of the map", s, sizeof s) || (s[0] != 'n' && s[0] != 'N'); stops = !ml->Setting(MOD, "stop at the edge of the map", s, sizeof s) || (s[0] != 'n' && s[0] != 'N'); const uintptr_t m = Seat(site); seated = m != 0; if (m) sat = m;
        *key = *mark = 0; ml->KeyName(MOD, "company", key, sizeof key); ml->KeyName(MOD, "mark", mark, sizeof mark); const double speed = m && !fresh ? std::hypot(me[0] - was[0], me[2] - was[1]) * 60 / LOOK : 0; was[0] = me[0]; was[1] = me[2]; fresh = false;
        edge.Step(LOOK / 60., me[0], me[2], Reach(site, m), speed, (*key || *mark) && host::Usable(nullptr) && !Busy());
        load.clear(); if (edge.Up()) load = sell::Look(site, Loaded(site), true); if (!load.empty()) { ask = economy::Say(host::Company(), load, on && *key && Onward()); if (seated && speed < .3) edge.Stay(); }
    }
    if (!edge.Up() || Busy()) return;
    if (!load.empty()) {
        MLCard c{}; c.title = ask.title.c_str(); c.state = ask.state.c_str(); c.hint = ask.hint.c_str(); if (*mark) { c.key[c.keys] = mark; c.what[c.keys++] = ask.first.c_str(); } if (*key && !ask.second.empty()) { c.key[c.keys] = key; c.what[c.keys++] = ask.second.c_str(); } ml->Card(&c); return;
    }
    if (!on || !*key) return; MLCard c{}; c.title = "Edge of the map"; c.state = "You can go on to another map from here"; c.keys = 1; c.key[0] = key; c.what[0] = "Choose where to go"; if (seated && host::Company().Founded()) c.hint = "What you drive can come along"; ml->Card(&c);
}
bool Answer() { if ((!on && load.empty()) || !edge.Up()) return false; edge.Done(); return true; }
std::vector<std::string> Along(uintptr_t site, std::string* theirs) {
    const uintptr_t m = Machine(site); return m ? fleet::Along(site, m, theirs) : std::vector<std::string>();
}
}
