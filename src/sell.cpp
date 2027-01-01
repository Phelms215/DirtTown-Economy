#include "sell.h"
#include "border.h"
#include "catalog.h"
#include "company/edge.h"
#include "fleet.h"
#include "game/game.h"
#include "host.h"
#include "loose.h"
#include "pages.h"
#include "ui.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace sell {
using namespace economy;
static const MLApi* ml; static const char* MOD;
struct Ware { std::string id, name, one, many; double price = -1; float half[3] = {}; double (*has)(uintptr_t, const EconomyTruck*) = nullptr; double (*take)(uintptr_t, const EconomyTruck*, double) = nullptr; bool Piece() const { return half[0] > 0; } };
static std::vector<Ware> wares;                                    // what other mods have named
struct Ear { std::string mod; void (*heard)(uintptr_t, const EconomyDelivery*); }; static std::vector<Ear> ears;
static std::string T(const char* s) { return s ? s : ""; }
template <class F> static bool Safely(const char* who, F f) { __try { f(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(MOD, "%s failed when it was called", who); return false; } }

void Init(const MLApi* a, const char* m) { ml = a; MOD = m; }
static void Names() { Market& m = host::Company().market; for (const Ware& w : wares) { m.Know(w.id, w.price); m.Name(w.id, w.name, w.one, w.many); } }

// ---- the truck, what is mounted on it, and what is hitched to those. Not what rides on a lowboy: that is no load of material
struct Stand { uintptr_t m; size_t i; const catalog::Item* item; Plan p; double y = 0; bool plan = false; };
static std::vector<Stand> Train(uintptr_t site, uintptr_t machine) {
    std::vector<Stand> all, out; char n[128];
    for (size_t i = 0; i < game::Machines(site); i++) {
        Stand s{ game::Machine(site, i), i, nullptr, {} }; double at[3]; float e[4], yaw; if (!s.m || !game::Name(s.m, n, sizeof n) || !game::Where(s.m, at)) continue; s.item = catalog::Of(n); if (!s.item) continue;
        s.y = at[1]; s.p.x = at[0]; s.p.z = at[2]; if (game::Footprint(site, i, e) && game::Yaw(site, i, &yaw)) { s.plan = true; s.p.yaw = yaw; for (int k = 0; k < 4; k += 2) { s.p.e[k] = std::min(e[k], e[k + 1]); s.p.e[k + 1] = std::max(e[k], e[k + 1]); } } all.push_back(s);
    }
    std::vector<char> in(all.size(), 0); std::vector<size_t> todo; for (size_t i = 0; i < all.size(); i++) if (all[i].m == machine) { todo.push_back(i); in[i] = 1; }
    while (!todo.empty()) {
        const size_t i = todo.back(); todo.pop_back(); out.push_back(all[i]); uintptr_t on[16]; const int count = game::Mounted(site, all[i].m, on); const bool pulls = all[i].item->sort <= catalog::Sort::trailer && all[i].plan;
        for (size_t k = 0; k < all.size(); k++) if (!in[k] && all[k].item->sort != catalog::Sort::piece && (std::find(on, on + count, all[k].m) != on + count || (pulls && all[k].plan && all[k].item->sort == catalog::Sort::trailer && Hitched(all[i].p, all[k].p)))) { in[k] = 1; todo.push_back(k); }
    }
    return out;
}
static EconomyTruck Truck(const Stand& s) { EconomyTruck t{}; t.machine = s.m; t.tag = fleet::Tag(s.m); t.at[0] = s.p.x; t.at[1] = s.y; t.at[2] = s.p.z; t.yaw = (float)s.p.yaw; for (int k = 0; k < 4; k++) t.covers[k] = (float)s.p.e[k]; return t; }
static void Weigh(const Bed& b, double sign, std::map<int, double>* m3) { for (const BedCell& c : b.cells) for (int k = 0; k < 4; k++) if (c.thick[k] > 0 && std::isfinite(c.thick[k])) (*m3)[c.mat[k] & 31] += sign * c.thick[k] * b.cell; for (size_t k = 0; k < b.dust.size(); k++) if (b.dust[k] > 0 && std::isfinite(b.dust[k])) (*m3)[(int)k] += sign * b.dust[k]; }
// What is on it, or, with `take`, what has really been taken off: both by the same way, so what is paid for is what was shown
static std::vector<Portion> Sweep(uintptr_t site, uintptr_t machine, bool take) {
    constexpr double BED = 3;                                      // m2. What is smaller is the bucket of a digger
    std::map<std::string, double> by; std::map<int, double> m3; const std::vector<Stand> train = Train(site, machine); if (train.empty()) return {}; Market& market = host::Company().market;
    for (const Ware& w : wares) if (w.has) for (const Stand& s : train) {
        const EconomyTruck t = Truck(s); double n = 0; if (!Safely(w.id.c_str(), [&] { n = w.has(site, &t); }) || !(n > 0) || !std::isfinite(n)) continue;
        if (take) { const double had = n; n = 0; if (!Safely(w.id.c_str(), [&] { n = w.take(site, &t, had); }) || !(n > 0)) continue; n = std::min(n, had); } by[w.id] += n;
    }
    std::vector<size_t> beds; for (size_t b = 0; b < game::Beds(site); b++) { const uintptr_t m = game::BedOwner(site, b); Bed bed; if (m && std::any_of(train.begin(), train.end(), [&](const Stand& s) { return s.m == m; }) && game::ReadBed(site, b, &bed) && bed.cell * bed.nx * bed.nz >= BED) beds.push_back(b); }
    const int carried = game::Carried(site);
    for (size_t i = game::Rocks(site); i-- > 0;) {                // from the last on: taking one away may move those behind it
        Pose at; game::Half half; float kg; if ((int)i == carried) continue;
        if (game::PieceOf(site, i, &half, &kg)) {                 // a mod's own piece, as a bale. One nobody has named stays where it is
            const Ware* w = nullptr; for (const Ware& k : wares) if (k.Piece() && std::fabs(k.half[0] - half.x) < .002 && std::fabs(k.half[1] - half.y) < .002 && std::fabs(k.half[2] - half.z) < .002) w = &k; if (!w || !game::RockAt(site, i, &at)) continue;
            if (std::any_of(train.begin(), train.end(), [&](const Stand& s) { return s.plan && Covers(s.p, at.at[0], at.at[2]); }) && at.at[1] - std::min({ half.x, half.y, half.z }) - game::Ground(site, (float)at.at[0], (float)at.at[2]) > .35 && (!take || game::RemoveRock(site, i))) by[w->id] += 1;
            continue;
        }
        game::Rubble st; if (beds.empty() || !game::StoneOf(site, i, &st) || !game::RockAt(site, i, &at)) continue; const float most = std::max({ st.half[0], st.half[1], st.half[2] });
        if (std::any_of(beds.begin(), beds.end(), [&](size_t b) { return game::InBed(site, b, at.at, most); }) && (!take || game::RemoveRock(site, i))) m3[st.material] += st.m3;
    }
    for (size_t b : beds) {
        Bed bed; if (!game::ReadBed(site, b, &bed) || Volume(bed) < .0005) continue; if (!take) { Weigh(bed, 1, &m3); continue; }
        Bed none; none.nx = bed.nx; none.nz = bed.nz; none.cell = bed.cell; none.cells.resize(bed.cells.size()); if (!game::LayBed(site, b, none) || !game::ReadBed(site, b, &none)) { ml->Log(MOD, "a load of %.2f m3 could not be taken off", Volume(bed)); continue; }
        Weigh(bed, 1, &m3); Weigh(none, -1, &m3);
    }
    for (const auto& [number, v] : m3) { const std::string name = game::MaterialName(site, number); const double t = v * game::Loose(site, number) / 1000; if (name.empty() || t < .01) continue; by[name] += t; market.Know(name, -1); if (std::none_of(wares.begin(), wares.end(), [&](const Ware& w) { return w.id == name && w.price >= 0; })) market.Know(name, game::TonPrice(site, number)); }
    std::vector<Portion> out; for (const auto& [id, n] : by) out.push_back({ id, n }); return out;
}
static bool Open() { return host::Company().Founded() && host::Usable(nullptr) && !host::Map().empty() && !host::Record().world.empty(); }
std::vector<Lot> Look(uintptr_t site, uintptr_t machine, bool deliver) {
    if (!machine || !Open()) return {}; const Company& c = host::Company(); const auto what = Sweep(site, machine, false); bool any = false;
    for (const Portion& p : what) { const economy::Good* g = c.market.Find(p.good); any |= g && g->price > 0 && p.amount >= (g->one == "t" ? .5 : .999); } if (!any) return {};      // not for what stuck to the floor of the bed
    return c.Ask(host::Record().world, host::Record().shipped, std::llround(host::Record().sold), what, deliver);
}
bool Do(uintptr_t site, uintptr_t machine, bool deliver, std::string* said) {
    if (!machine || !Open()) { *said = "There is nothing to sell here"; return false; } Company& c = host::Company(); economy::Record& r = host::Record();
    const auto gone = Sweep(site, machine, true); if (gone.empty()) { *said = "The load could not be taken off, so nothing was paid"; return false; }
    Cents sold = std::llround(r.sold); const std::vector<Lot> lots = c.Ship(r.world, &r.shipped, &sold, gone, deliver, host::Map()); r.sold = (double)sold; host::Changed(); *said = Told(c, lots);
    for (const Lot& l : lots) {
        const Contract* k = nullptr; for (const Contract& x : c.Contracts()) if (x.id == l.contract) k = &x; const std::string client = k ? k->client : ""; const EconomyDelivery d{ l.good.c_str(), l.contract.c_str(), client.c_str(), l.amount, (double)l.sum / 100, k && k->stage == Stage::done };
        const auto hear = ears;                                    // one of them may ask for more while it is told
        for (const Ear& e : hear) Safely(e.mod.c_str(), [&] { e.heard(site, &d); });
    }
    return true;
}

// ---- what lies on this map: a look at each few meters of the ground, a few hundred in each tick
static struct { double e[4] = {}, step = 0, x = 0, z = 0; bool on = false; unsigned next = 0; std::map<int, double> m3; } scan; static unsigned ticks = 0;
void Site() { scan = {}; scan.next = 600; ticks = 0; }
static void Scan(uintptr_t site) {
    if (!scan.on) {
        if (ticks < scan.next) return; scan.next = ticks + 30 * 60 * 60; if (game::CellSize(site) <= 0 || !game::Extents(site, scan.e)) return;
        const double area = (scan.e[2] - scan.e[0]) * (scan.e[3] - scan.e[1]); if (!(area > 0)) return; scan.step = std::max(2., std::sqrt(area / 250000)); scan.x = scan.e[0] + scan.step / 2; scan.z = scan.e[1] + scan.step / 2; scan.m3.clear(); scan.on = true;
    }
    for (int i = 0; i < 400; i++) {
        Sheet s[4]; float base; if (game::Cell(site, scan.x, scan.z, s, &base)) for (const Sheet& k : s) if (k.thick > 0 && k.thick < 1000) scan.m3[k.material] += k.thick * scan.step * scan.step;
        if ((scan.x += scan.step) < scan.e[2]) continue; scan.x = scan.e[0] + scan.step / 2; if ((scan.z += scan.step) < scan.e[3]) continue;
        scan.on = false; std::map<std::string, double> t; Market& m = host::Company().market;
        for (const auto& [number, v] : scan.m3) { const std::string n = game::MaterialName(site, number); const double tons = v * game::Weight(site, number) / 1000, price = game::TonPrice(site, number); if (n.empty() || tons < 5 || !(price > 0)) continue; t[n] = tons; if (!m.Find(n) || m.Find(n)->price <= 0) m.Know(n, price); }
        std::string list; for (const auto& [n, v] : t) list += (list.empty() ? "" : ", ") + n + " " + std::to_string((long long)v) + " t"; if (m.Lies(host::Map(), t)) { host::Changed(); ml->Log(MOD, "this map has %s", list.empty() ? "nothing that is bought" : list.c_str()); } return;
    }
}
static bool Reach(const std::string& map) {                        // one can get there: it is installed, and the company has been on it
    if (map == host::Map()) return true; const auto& all = host::Places(); return all.empty() || std::any_of(all.begin(), all.end(), [&](const host::Place& p) { return host::Is(p, map); });
}
static void Clients() {
    Company& c = host::Company(); int open = 0; std::set<std::string> taken; for (const Contract& k : c.Contracts()) if (k.Supply() && (k.stage == Stage::offered || k.stage == Stage::active)) { open += k.stage == Stage::offered; taken.insert(k.wants); }
    if (open >= 2 || c.hour < c.market.next || c.market.Goods().empty()) return; Contract k; const uint64_t no = c.NextTender(); c.market.next = c.hour + 1;
    if (MakeWant(c.market, host::Web().buyers, no, c.hour, c.reputation, Reach, taken, &k) && c.Want(k)) { c.market.next = c.hour + 3 + (double)(no % 5); if (c.reputation >= k.needs) host::Tell(k.client + " wants " + k.name + ", " + EachText(k.each) + " a t. It is on BidBoard, under To sign", "BidBoard"); }
    host::Changed();
}
void Tick(uintptr_t site) {
    if (!Open()) return; Scan(site); if (ticks++ % 600) return; Names(); Market& m = host::Company().market;
    for (const economy::Loose& l : host::Web().loose) if (const int n = game::Material(site, l.id.c_str()); n >= 0 && game::Loose(site, n) > 0) m.Top(l.id, loose::Price(site, l) * 1000 / game::Loose(site, n));      // or one would order it only to sell it
    if (ticks > 1) Clients();
}

// ---- pages
static std::string Big(std::string s) { if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 32); return s; }
static std::string Unit(const economy::Good& g) { return " a " + g.one; }
void Page(uintptr_t site) {
    static std::vector<Lot> lots, free_; static uintptr_t machine = 0; static ULONGLONG next = 0; const Company& c = host::Company();
    if (GetTickCount64() >= next) { next = GetTickCount64() + 400; machine = border::Loaded(site); lots = Look(site, machine, true); free_ = lots.empty() || lots[0].contract.empty() ? std::vector<Lot>() : Look(site, machine, false); } if (lots.empty()) return;
    const Prompt p = Say(c, lots, false); ui::Sub("What is on your truck");
    for (const Lot& l : lots) { const economy::Good* g = c.market.Find(l.good); if (!g) continue; const Contract* k = nullptr; for (const Contract& x : c.Contracts()) if (x.id == l.contract) k = &x; ui::Row(Big(WantName(*g, l.amount)) + (k ? " for " + k->client : ""), l.sum ? EachText(l.each) + Unit(*g) + ", " + Dollars(l.sum) : l.each ? "paid already" : "nobody pays for it"); }
    if (p.deliver) ui::Note(p.state, paper::kInk); if (!p.hint.empty()) ui::Note(p.hint); std::string said; int go = -1;
    if (ui::Button(p.first, true)) go = 1; if (p.deliver) { pages::Next(); if (ui::Button("Sell it instead, for " + Dollars(Sum(free_)))) go = 0; }
    if (go >= 0) { Do(site, machine, go == 1, &said); pages::Say(said); next = 0; lots.clear(); } ui::Gap();
}
void Prices() {
    const Company& c = host::Company(); std::vector<const economy::Good*> here, there; ui::Note("Drive a loaded truck slowly to the edge of any map, and a card asks whether you want to sell. We pay the price of the day, less ten percent for picking it up there. Sell a lot of one thing and its price drops for some hours."); ui::Gap(2);
    for (const auto& [id, g] : c.market.Goods()) if (g.price > 0) (g.maps.empty() ? there : here).push_back(&g); for (auto* v : { &here, &there }) std::stable_sort(v->begin(), v->end(), [&](const economy::Good* a, const economy::Good* b) { return c.market.Each(a->id, c.hour) > c.market.Each(b->id, c.hour); });
    if (ImGui::BeginChild("##buys")) {
        if (here.empty() && there.empty()) ui::Note("We have no prices yet. They come once you have been on a map for a moment: we only buy what we have seen.");
        for (auto* v : { &here, &there }) if (!v->empty()) {
            ui::Sub(v == &here ? "What lies on the maps you know" : "Other things we buy");
            for (const economy::Good* g : *v) {
                const int way = c.market.Trend(g->id, c.hour); ui::Row(Big(g->name), EachText(c.market.Each(g->id, c.hour)) + Unit(*g) + (way > 0 ? ", going up" : way < 0 ? ", going down" : ", steady"));
                std::string on; int n = 0; for (const auto& [map, t] : g->maps) { if (++n > 3) { on += " and others"; break; } on += (on.empty() ? "On " : ", ") + host::MapName(map); } if (way) on += (on.empty() ? "" : ". ") + std::string("In 8 hours of work about ") + EachText(c.market.Each(g->id, c.hour + 8)); if (!on.empty()) ui::Dim(on);
            }
        }
    }
    ImGui::EndChild();
}

// ---- other mods
int Good(const EconomyGood* g) {
    if (!g || !g->id || !*g->id) return 0; const bool piece = g->half[0] > 0 && g->half[1] > 0 && g->half[2] > 0; if ((g->has != nullptr) != (g->take != nullptr)) { ml->Log(MOD, "%s: what has an amount of its own needs both has and take", g->id); return 0; }
    Ware w{ T(g->id), T(g->name), T(g->one), T(g->many), std::isfinite(g->price) ? g->price : -1, {}, g->has, g->take }; if (piece) for (int k = 0; k < 3; k++) w.half[k] = g->half[k]; if (w.many.empty()) w.many = w.one == "t" || w.one.empty() ? w.one : w.one + "s";
    if (piece && w.one.empty()) { w.one = "piece"; w.many = "pieces"; } std::erase_if(wares, [&](const Ware& o) { return o.id == w.id; }); wares.push_back(w); if (Open()) Names(); return 1;
}
double Demand(const char* id) { return id && Open() && host::Company().market.Find(id) ? host::Company().market.Demand(id, host::Company().hour) : -1; }
int SetDemand(const char* id, double d) { Company& c = host::Company(); if (!id || !*id || !std::isfinite(d) || !Open() || !c.market.Find(id)) return 0; c.market.Set(id, d, c.hour); host::Changed(); return 1; }
double Price(const char* id) { const economy::Good* g = id && Open() ? host::Company().market.Find(id) : nullptr; return g && g->price > 0 ? (double)host::Company().market.Each(id, host::Company().hour) / 100 : -1; }
int Want(const EconomyWant* w) {
    Company& c = host::Company(); const economy::Good* g = w && w->good && Open() ? c.market.Find(w->good) : nullptr; if (!g || !(w->amount > 0) || !(w->each > 0) || !std::isfinite(w->amount) || !std::isfinite(w->each) || w->amount * w->each > 1e9) return 0;
    auto Sane = [](double v) { return std::isfinite(v) && v > 0 ? std::min(v, 1e6) : 0; }; Contract k; k.id = T(w->id); k.client = T(w->client); k.text = T(w->text); k.wants = g->id; k.name = WantName(*g, w->amount); k.each = std::llround(w->each * 100); k.hours = Sane(w->hours); k.late = std::llround(Sane(w->late_per_hour) * 100); k.reputation = Sane(w->reputation); k.needs = Sane(w->needs_reputation); k.closes = w->open_hours > 0 ? c.hour + Sane(w->open_hours) : 0;
    k.goals.push_back({ SUPPLY, "Brought to the edge of a map, in " + g->many, w->amount }); if (!c.Want(k)) return 0; host::Changed(); return 1;
}
int OnDelivery(const char* mod, void (*heard)(uintptr_t, const EconomyDelivery*)) { if (!mod || !*mod) return 0; std::erase_if(ears, [&](const Ear& e) { return e.mod == mod; }); if (heard) ears.push_back({ mod, heard }); return 1; }
}
