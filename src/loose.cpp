#include "loose.h"
#include "api.h"
#include "catalog.h"
#include "company/heap.h"
#include "game/game.h"
#include "help.h"
#include "host.h"
#include "hq.h"
#include "ui.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace loose {
using namespace economy;
static const MLApi* ml; static const char* MOD; static std::string folder;
static bool placing = false; static Loose what; static double much = 0; static double flag[2]; static std::string no;      // no: why it cannot go there
constexpr double PI = 3.14159265358979, REACH = 45, LEAD = 3; constexpr int STEP = 6;      // LEAD: s until the first of it comes. STEP: ticks
struct Live { double clock = 0; bool stuck = false, asked = false; uint32_t order = 0; }; static std::vector<Live> live;      // order: another mod is bringing it

void Init(const MLApi* a, const char* m, const char* f) { ml = a; MOD = m; folder = f; }
void Site() { placing = false; live.clear(); }
void Stop() { placing = false; }
void Start(const Loose& l, double m3) { what = l; much = std::clamp(m3, LEAST, MOST); placing = true; no = "Look at the ground"; }
bool Placing() { return placing; }
double Price(uintptr_t site, const Loose& l) {
    const double named = catalog::Price(l.id), own = named > 0 ? named : l.price, part = host::Company().GoodsPart();
    return std::ceil(std::max(own * part, site ? game::Worth(site, game::Material(site, l.id.c_str())) * 1.1 : 0));      // or one would order it only to sell it
}
static Cents Bill(uintptr_t site) { return std::llround(Price(site, what) * much) * 100; }

struct Ground : Land {
    uintptr_t site; explicit Ground(uintptr_t s) : site(s) { cell = game::CellSize(s); }
    bool Get(double x, double z, Sheet out[4], float* base) override { return game::Cell(site, x, z, out, base); }
    bool Set(double x, double z, const Sheet in[4]) override { return game::SetCell(site, x, z, in); }
};
struct Box { double x, z, s, c; float e[4]; };                      // a machine, seen from above
static std::vector<Box> Standing(uintptr_t site, double x, double z, double within) {
    std::vector<Box> v; double p[3]; char n[96];
    for (size_t i = 0; i < game::Machines(site); i++) {
        const uintptr_t m = game::Machine(site, i); if (!m || !game::Where(m, p) || std::hypot(p[0] - x, p[2] - z) > within + 12 || (game::Name(m, n, sizeof n) && (strstr(n, "walker") || strstr(n, "avatar")))) continue;
        Box b{ p[0], p[2], 0, 1, {} }; float yaw = 0; const float r = std::clamp(game::Radius(site, i), .3f, 9.f); if (game::Yaw(site, i, &yaw) && game::Footprint(site, i, b.e)) { b.s = std::sin(yaw); b.c = std::cos(yaw); } else { b.e[0] = b.e[2] = -r; b.e[1] = b.e[3] = r; }
        v.push_back(b);
    }
    return v;
}
static double Away(const Box& b, double x, double z) { const double dx = x - b.x, dz = z - b.z, u = dx * b.c - dz * b.s, v = dx * b.s + dz * b.c; return std::hypot(std::max({ b.e[0] - u, u - b.e[1], 0. }), std::max({ b.e[2] - v, v - b.e[3], 0. })); }

static bool Aim(uintptr_t site, const double me[3]) {               // the spot on the ground one looks at
    float h = 0, yaw = 0, look = 0; if (!game::Look(site, &h, &yaw, &look)) { no = "Get out of the machine first"; return false; }
    const float under = game::Ground(site, (float)me[0], (float)me[2]); if (!std::isfinite(under)) { no = "Look at the ground"; return false; }
    const double fx = std::sin(-yaw - PI), fz = std::cos(-yaw - PI), eye = under + 1.65, t = std::tan(std::clamp((double)look, -1.5, 1.5)); double at = REACH;
    for (double d = .5; d < REACH; d += .25) { const float g = game::Ground(site, (float)(me[0] + fx * d), (float)(me[2] + fz * d)); if (!std::isfinite(g)) { at = std::max(.5, d - .25); break; } if (eye + t * d <= g) { at = d; break; } }
    flag[0] = me[0] + fx * at; flag[1] = me[2] + fz * at; return true;
}
void Tick(uintptr_t site, const double me[3]) {
    if (!placing) return; const bool key = ml->KeyPressed(MOD, "mark") != 0; const double r = HeapRadius(much); Company& c = host::Company();
    if (!c.Founded()) { placing = false; return; }
    if (Aim(site, me)) {
        no.clear(); if (std::hypot(flag[0] - me[0], flag[1] - me[2]) < r + 1) no = "Too close to you: look further away";
        for (const Box& b : Standing(site, flag[0], flag[1], r)) if (Away(b, flag[0], flag[1]) < r + .3) no = "A machine stands there";
        if (!std::isfinite(game::Ground(site, (float)flag[0], (float)flag[1]))) no = "That is off the map";
        if (Bill(site) > c.Money()) no = "The company is " + Dollars(Bill(site) - c.Money()) + " short";
        if (game::Material(site, what.id.c_str()) < 0) no = "This map has no " + what.title;
    }
    if (!key) return; if (!no.empty()) { ml->Toast(no.c_str()); return; }
    const Cents bill = Bill(site); if (!c.Goods(what.title + ", " + ui::Count(much) + " m3", bill, host::Map())) { ml->Toast("The company cannot pay for that"); return; }
    host::Changed(); Record& rec = host::Record(); if (live.size() != rec.pours.size()) live.assign(rec.pours.size(), {}); { Ground land(site); rec.pours.push_back({ what.id, flag[0], flag[1], much, 0, Lying(land, flag[0], flag[1], game::Material(site, what.id.c_str()), HeapReach(much)) }); } live.push_back({}); placing = false;
    ml->Toast((ui::Count(much) + " m3 of " + what.title + " is on its way, " + Dollars(bill)).c_str()); { const int m = game::Material(site, what.id.c_str()); ml->Log(MOD, "%.0f m3 of %s ordered to %.1f %.1f. It weighs %.0f kg a m3, and the game buys it for %.2f", much, what.id.c_str(), flag[0], flag[1], game::Weight(site, m), game::Worth(site, m)); }
}

void Run(uintptr_t site, const double me[3]) {
    static int n = 0; auto& all = host::Record().pours; if (all.empty()) { live.clear(); return; } if (++n % STEP) return; Ground land(site); if (!(land.cell > 0)) return;
    const auto near_ = [](const Pour& a, const Pour& b) { return a.material == b.material && std::hypot(a.x - b.x, a.z - b.z) < HeapReach(a.m3) + HeapReach(b.m3); };
    if (live.size() != all.size()) {                              // a save was opened. What is noted beside it can be a moment older than the save: what lies there counts
        live.assign(all.size(), {});
        for (Pour& p : all) { int same = 0; for (const Pour& o : all) same += near_(p, o); const int m = game::Material(site, p.material.c_str()); if (p.had < 0 || same > 1 || m < 0) continue;
            p.there = std::clamp(Lying(land, p.x, p.z, m, HeapReach(p.m3)) - p.had, 0., p.m3); ml->Log(MOD, "%.1f of %.0f m3 of %s have come, the rest is on its way", p.there, p.m3, p.material.c_str()); if (p.m3 - p.there < .05) p.there = p.m3; }
    }
    for (size_t i = 0; i < all.size(); i++) {
        Pour& p = all[i]; Live& l = live[i]; const double dt = STEP / 60.;
        if (!l.asked && p.there < p.m3) { l.asked = true; std::string title = p.material; for (const Loose& w : host::Web().loose) if (w.id == p.material) title = w.title; l.order = api::Offer(site, p.material, title, ECONOMY_LOOSE, p.m3 - p.there, game::Weight(site, game::Material(site, p.material.c_str())) * (p.m3 - p.there), p.x, p.z); }
        if (l.order) continue; l.clock += dt;
        if (p.there < p.m3 && l.clock > LEAD) {
            const double by = std::min(p.m3 - p.there, p.m3 * dt / PourSeconds(p.m3)), r = HeapRadius(p.there + by); const int material = game::Material(site, p.material.c_str());
            if (material < 0) { ml->Log(MOD, "%s is not on this map any more", p.material.c_str()); p.there = p.m3; }
            else if (std::hypot(me[0] - p.x, me[2] - p.z) < r + .8) { if (!l.stuck) { l.stuck = true; ml->Toast("Step back: the material comes down here"); } }
            else {
                const auto boxes = Standing(site, p.x, p.z, r * 2 + 1); const double got = Tip(land, p.x, p.z, material, p.there, by, [&](double x, double z) { for (const Box& b : boxes) if (Away(b, x, z) < .3) return true; return false; });
                if (got <= 0 && !l.stuck) { l.stuck = true; ml->Toast("Nothing can be tipped at the flag: clear the spot"); } if (got > 0) l.stuck = false;
                p.there = got > by * .999 && p.m3 - p.there - got < 1e-4 ? p.m3 : p.there + got; if (p.there >= p.m3) ml->Toast((ui::Count(p.m3) + " m3 of " + p.material + " delivered").c_str());
            }
        }
    }
    for (size_t i = all.size(); i-- > 0;) if (all[i].there >= all[i].m3) { for (Pour& o : all) if (&o != &all[i] && o.had >= 0 && near_(all[i], o)) o.had += all[i].m3; all.erase(all.begin() + (ptrdiff_t)i); live.erase(live.begin() + (ptrdiff_t)i); }
}

double Tipped(uint32_t order, double m3) {
    auto& all = host::Record().pours; for (size_t i = 0; order && i < live.size() && i < all.size(); i++) if (live[i].order == order) { Pour& p = all[i]; p.there = std::min(p.m3, p.there + std::max(0., m3)); if (p.m3 - p.there < .05) { p.there = p.m3; live[i].order = 0; ml->Toast((ui::Count(p.m3) + " m3 of " + p.material + " delivered").c_str()); } return p.m3 - p.there; }
    return 0;
}
void GiveBack(uint32_t order) { for (Live& l : live) if (order && l.order == order) { l.order = 0; l.clock = 0; } }

static void Flag(uintptr_t site, double x, double z, bool bad, double r) {
    const float g = game::Ground(site, (float)x, (float)z); if (!std::isfinite(g)) return; const double t = (double)(GetTickCount64() % 1000000) / 1000, a = .35 * std::sin(t * 1.7); 
    const int m = game::LoadModel(site, (folder + "economy_models/delivery_flag" + (bad ? "_no" : "") + ".mesh").c_str()), line = game::LoadModel(site, (folder + "economy_models/area_" + (bad ? "no" : "drop") + ".mesh").c_str());
    if (m >= 0) { Pose p{}; p.x[0] = (float)std::cos(a); p.x[2] = (float)-std::sin(a); p.y[1] = 1; p.z[0] = (float)std::sin(a); p.z[2] = (float)std::cos(a); p.at[0] = x; p.at[1] = g; p.at[2] = z; game::Draw(site, m, p); }
    if (line >= 0 && r > 0) for (int i = 0, n = 24; i < n; i++) { const double u = 2 * PI * i / n, v = 2 * PI * (i + 1) / n; hq::Line(site, line, x + r * std::cos(u), z + r * std::sin(u), x + r * std::cos(v), z + r * std::sin(v)); }
}
void Draw(uintptr_t site) {
    if (placing && no != "Look at the ground" && no != "Get out of the machine first") Flag(site, flag[0], flag[1], !no.empty(), HeapRadius(much));
    const auto& all = host::Record().pours; const double t = (double)(GetTickCount64() % 1000000) / 1000;
    for (size_t i = 0; i < all.size() && i < live.size(); i++) {
        const Pour& p = all[i]; if (p.there >= p.m3) continue; Flag(site, p.x, p.z, false, live[i].order || live[i].clock < LEAD ? HeapRadius(p.m3) : 0); if (live[i].order || live[i].clock < LEAD - .8 || live[i].stuck) continue;
        std::string look = "dirt"; for (const Loose& l : host::Web().loose) if (l.id == p.material) look = l.look; const float top = game::Ground(site, (float)p.x, (float)p.z); const int m = game::LoadModel(site, (folder + "economy_models/loose_" + look + ".mesh").c_str()); if (m < 0 || !std::isfinite(top)) continue;
        const auto Any = [](int k, double salt) { const double v = std::sin(k * 12.9898 + salt) * 43758.5453; return v - std::floor(v); }; for (int k = 0; k < 64; k++) {                              // what falls onto the heap
            const double f = std::fmod(t * 1.1 + Any(k, 1), 1.), a = 2 * PI * Any(k, 2), out = .75 * std::sqrt(Any(k, 3)) * (.6 + .6 * f), size = .05 + .13 * Any(k, 4) * Any(k, 5), h = 5 * (1 - f * f); Pose q{};
            q.x[0] = q.y[1] = q.z[2] = (float)size; q.at[0] = p.x + out * std::cos(a); q.at[1] = top + h; q.at[2] = p.z + out * std::sin(a); game::Draw(site, m, q);
        }
    }
}
void Frame(uintptr_t site) {
    MLImGui g; if (!placing || !ml->ImGui(&g)) return;
    paper::Begin(g); const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize; const std::string key = help::Key("mark");
    ImGui::SetNextWindowSize(ImVec2(430 * k, 0), ImGuiCond_Always); ImGui::SetNextWindowPos(ImVec2(all.x * .5f, all.y * .72f), ImGuiCond_Always, ImVec2(.5f, 0));
    if (ImGui::Begin("##economy_loose", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_AlwaysAutoResize)) {
        const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); paper::Paper(ImGui::GetWindowDrawList(), a, ImVec2(a.x + s.x, a.y + s.y));
        ui::Text(paper::fBold, paper::kSection, "Where does it go?"); ui::Row(what.title + ", " + ui::Count(much) + " m3", Dollars(Bill(site)));
        if (no.empty()) ui::Note("Look at the spot. " + key + " puts the flag there, pays, and it is tipped at the flag."); else ui::Note(no + ".", paper::kRed);
        ui::Note(help::Key("company") + " goes back to the order. Nothing is paid until you put the flag down.");
    }
    ImGui::End();
}
}
