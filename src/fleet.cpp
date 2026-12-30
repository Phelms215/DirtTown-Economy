#include "fleet.h"
#include "api.h"
#include "game/game.h"
#include "host.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace fleet {
using namespace economy;
static const MLApi* ml; static const char* MOD;
static std::map<uintptr_t, uint32_t> known; static bool first = true; static unsigned ticks = 0;
static std::set<std::string> failed;                              // could not be set down on this map: not tried again until it is opened anew
struct Coming { std::string asset; bool depot; std::string item; };      // item: goods, which are not in the books
static std::vector<Coming> coming;
struct Set { uintptr_t m; double at[3]; unsigned when; int tries; float yaw; int late = 0; }; static std::vector<Set> laid;      // what was just set down, until it stands
static struct { uintptr_t machine; Data cargo; double at[3]; float yaw; unsigned when; } unload = {};

void Init(const MLApi* a, const char* mod) { ml = a; MOD = mod; }
void Site() { known.clear(); first = true; ticks = 0; failed.clear(); coming.clear(); unload = {}; laid.clear(); }

struct Here { uintptr_t m; int i; std::string item; double at[3]; };
static std::string Item(const char* name) { const catalog::Item* i = catalog::Of(name); return i ? i->id : ""; }
static bool Goods(const std::string& item) { const catalog::Item* i = catalog::Find(item); return i && i->sort == catalog::Sort::piece; }
static std::string NameOf(const std::string& item) { const catalog::Item* i = catalog::Find(item); return i ? i->title : item; }
static std::vector<Here> Standing(uintptr_t site) {
    std::vector<Here> v; char n[128];
    for (size_t i = 0; i < game::Machines(site); i++) {
        Here h{ game::Machine(site, i), (int)i, "", {} };
        if (h.m && game::Name(h.m, n, sizeof n) && !(h.item = Item(n)).empty() && game::Where(h.m, h.at)) v.push_back(h);
    }
    return v;
}
static uint32_t NewTag(const Here& h) {
    economy::Tag t; t.item = h.item; for (int k = 0; k < 3; k++) t.at[k] = h.at[k];
    t.site = first || !host::Company().Founded();                 // it was there before the company
    return known[h.m] = host::Record().Add(t);
}
static economy::Tag* TagOf(uintptr_t m) { const auto k = known.find(m); return k == known.end() ? nullptr : host::Record().Get(k->second); }
uint32_t Tag(uintptr_t m) {
    if (first || host::Map().empty()) return 0;
    if (const economy::Tag* t = TagOf(m)) return t->id;
    char n[128]; Here h{ m, 0, "", {} };
    return m && game::Name(m, n, sizeof n) && !(h.item = Item(n)).empty() && game::Where(m, h.at) ? NewTag(h) : 0;
}
void Paid(uintptr_t m) { if (economy::Tag* t = host::Record().Get(Tag(m))) t->paid = true; }

// ---- what lies on a machine: wheelbarrows of Hand Tools, what other mods have there, and loose pieces of any mod, by their place on it
struct Frame { double at[3], s, c; float e[4], yaw; };
static bool FrameOf(uintptr_t site, const Here& h, Frame* f) {
    if (!game::Footprint(site, (size_t)h.i, f->e) || !game::Yaw(site, (size_t)h.i, &f->yaw)) return false;
    if (f->e[0] > f->e[1]) std::swap(f->e[0], f->e[1]); if (f->e[2] > f->e[3]) std::swap(f->e[2], f->e[3]);
    for (int k = 0; k < 3; k++) f->at[k] = h.at[k]; f->s = std::sin(f->yaw); f->c = std::cos(f->yaw); return true;
}
static bool On(const Frame& f, const double at[3], double* x, double* z) { const double dx = at[0] - f.at[0], dz = at[2] - f.at[2]; *x = dx * f.c - dz * f.s; *z = dx * f.s + dz * f.c; return *x >= f.e[0] && *x <= f.e[1] && *z >= f.e[2] && *z <= f.e[3]; }
static EconomyTruck TruckOf(const Here& h, const Frame& f) { EconomyTruck t{}; t.machine = h.m; t.tag = known.count(h.m) ? known[h.m] : 0; for (int k = 0; k < 3; k++) t.at[k] = h.at[k]; t.yaw = f.yaw; for (int k = 0; k < 4; k++) t.covers[k] = f.e[k]; return t; }
static void Loads(uintptr_t site, const Here& h, Frame f, Data* out) {     // takes them off the map. out: null when it was sold or belongs to another save, then its load goes with it
    double x, z;
    if (const HandToolsApi* hand = host::HandTools()) {           // before the loose pieces: to the game a wheelbarrow is one of those
        std::vector<HandBarrow> all(256); all.resize((size_t)std::clamp(hand->Barrows(all.data(), 256), 0, 256));
        for (const HandBarrow& b : all) if (On(f, b.at, &x, &z) && b.at[1] - game::Ground(site, (float)b.at[0], (float)b.at[2]) > .7 && hand->RemoveBarrow(site, b.id) && out)      // its own middle is 33 cm up
            out->Add("barrow").Set("x", x).Set("y", b.at[1] - h.at[1]).Set("z", z).Set("yaw", (double)(b.yaw - f.yaw)).Set("material", b.load.material).Set("m3", b.load.m3).Set("age", b.load.age).Set("set", b.load.set);
    }
    api::Take(site, TruckOf(h, f), out);
    for (size_t i = game::Rocks(site); i-- > 0;) {
        game::Half half; float kg; Pose p; if (!game::PieceOf(site, i, &half, &kg) || !game::RockAt(site, i, &p) || !On(f, p.at, &x, &z)) continue;
        if (p.at[1] - half.y - game::Ground(site, (float)p.at[0], (float)p.at[2]) < 0.35) continue;      // on the ground under it, not on it
        if (game::RemoveRock(site, i) && out) out->Add("loose").Set("w", half.x).Set("h", half.y).Set("l", half.z).Set("kg", kg).Set("x", x).Set("y", p.at[1] - h.at[1]).Set("z", z).Set("yaw", std::atan2(p.z[0], p.z[2]) - f.yaw);
    }
}
static void Loads(uintptr_t site, const Here& h, Data* out) { Frame f; if (FrameOf(site, h, &f)) Loads(site, h, f, out); }
static void Beds(uintptr_t site, const Here& h, Data* out) {
    int n = 0; for (size_t b = 0; b < game::Beds(site); b++) if (game::BedOwner(site, b) == h.m) { Bed bed; if (game::ReadBed(site, b, &bed) && Volume(bed) > .0005) { Table& t = out->Add("bed").Set("n", n); economy::Write(bed, [&](int m) { return game::MaterialName(site, m); }, &t); } n++; }
}
static void LayBeds(uintptr_t site, const Here& h, const Data& from) {
    int plain = -1; for (const char* n : { "dirt", "topsoil", "sand", "gravel" }) if (plain < 0) plain = game::Material(site, n);
    for (const Table* t : from.All("bed")) {
        Bed bed; std::vector<std::string> lost; std::string why; bool ok = false; int n = 0;
        if (!economy::Read(*t, [&](const std::string& s) { return game::Material(site, s.c_str()); }, plain, &bed, &lost, &why)) { ml->Log(MOD, "a load could not be read: %s", why.c_str()); continue; }
        for (size_t b = 0; b < game::Beds(site) && !ok; b++) if (game::BedOwner(site, b) == h.m) { if (n++ == (int)t->Number("n")) ok = game::LayBed(site, b, bed); }
        if (!lost.empty()) ml->Toast(("There is no " + lost[0] + " on this map: it came back as " + game::MaterialName(site, plain)).c_str());
        if (!ok) { ml->Toast("The load could not be put back in its bed"); ml->Log(MOD, "a load of %.2f m3 of %s could not be laid", t->Number("m3"), h.item.c_str()); }
    }
}
static std::string Cargo(uintptr_t site, const Here& h, const economy::Tag& tag) {
    Data d; Table& t = d.Add("notes"); for (const auto& [k, v] : tag.notes) t.Set(k, v);
    Beds(site, h, &d); Loads(site, h, &d); return Write(d);
}

// ---- each two seconds: what came, what went, what has to be paid
static void Match(uintptr_t site, const std::vector<Here>& here) { // after loading: the tag nearest to a machine of its sort is its own
    std::vector<std::tuple<double, uint32_t, uintptr_t>> pairs; std::set<uint32_t> used;
    for (const auto& [id, t] : host::Record().Tags()) for (const Here& h : here) if (t.item == h.item) {
        const double d = std::hypot(t.at[0] - h.at[0], t.at[1] - h.at[1], t.at[2] - h.at[2]); if (d < 40 || !t.asset.empty()) pairs.push_back({ d, id, h.m });      // one of the company's may have been driven far since
    }
    std::sort(pairs.begin(), pairs.end());
    for (const auto& [d, id, m] : pairs) if (!used.count(id) && !known.count(m)) { used.insert(id); known[m] = id; }
    Company& c = host::Company(); char why[128];
    for (size_t k = here.size(); k-- > 0;) {                      // from the last on: taking one away may move those behind it
        const Here& h = here[k]; const economy::Tag* t = TagOf(h.m); if (!t || !c.Founded() || t->asset.empty()) continue;
        const std::string id = t->asset;
        const Asset* a = c.Find(id);
        if (a && a->where == Where::road && a->to == host::Map()) { c.Arrive(id, nullptr); host::Changed(); }       // saved with the map, but the game ended before the company heard
        else if (!a || a->where == Where::road || (a->where == Where::map && a->map != host::Map())) {           // an older save: it has been sold or sent away since
            Loads(site, h, nullptr); const bool gone = game::SendBack(site, h.i, why, sizeof why);
            ml->Log(MOD, "%s is elsewhere by now: %s", id.c_str(), gone ? "taken off this map" : why);
            if (gone) { host::Record().Remove(t->id); known.erase(h.m); }
        }
    }
}
static bool Parks(const catalog::Item& i) { return i.sort == catalog::Sort::vehicle || i.sort == catalog::Sort::trailer; }
static void See(uintptr_t site) {
    std::vector<Here> here = Standing(site); Company& c = host::Company(); economy::Record& record = host::Record(); char why[128];
    if (first) { Match(site, here); here = Standing(site); }
    std::set<uintptr_t> there; for (const Here& h : here) there.insert(h.m);
    std::erase_if(known, [&](const auto& k) { return !there.count(k.first); });
    std::set<uint32_t> tags; for (const Here& h : here) { if (!TagOf(h.m)) NewTag(h); economy::Tag* t = TagOf(h.m); tags.insert(t->id); for (int k = 0; k < 3; k++) t->at[k] = h.at[k]; }
    std::vector<uint32_t> old; for (const auto& [id, t] : record.Tags()) if (!tags.count(id)) old.push_back(id);
    for (uint32_t id : old) record.Remove(id);
    first = false;
    if (!c.Founded()) return;
    const Cents had = c.Money(); const std::vector<Asset> before = c.Fleet(); int refused = -1; uint32_t gone_id = 0; std::string what;
    std::vector<Seen> seen; std::vector<size_t> of;
    for (size_t i = 0; i < here.size(); i++) {
        economy::Tag* t = TagOf(here[i].m); const std::string asset = t->asset; const bool paid = t->paid;
        if (!t->with.empty()) {      // the bucket it came with goes when it goes
            if (const Asset* a = c.Find(t->with); (!a || a->where != economy::Where::map || a->map != host::Map()) && ml->Controlled(site) != here[i].m) gone_id = t->id, refused = here[i].i;
            continue;
        }
        if (t->site || (paid && asset.empty())) continue;        // the site's own
        if (!asset.empty() && !c.Find(asset)) { if (ml->Controlled(site) != here[i].m) gone_id = t->id, refused = here[i].i; continue; }      // sold, given back or taken by the bank
        const catalog::Item* it = catalog::Find(here[i].item); if (!it) continue;
        if (it->sort != catalog::Sort::piece) { Seen s; s.id = asset; s.item = it->id; s.name = it->title; s.parks = Parks(*it); if (s.id.empty() && host::ShopPaid() > 0) { s.paid = host::ShopPaid(); host::ShopPaid() = 0; } seen.push_back(s); of.push_back(i); }
        else if (!paid) { if (host::ShopPaid() > 0) { host::ShopPaid() = 0; t->paid = true; } else if (c.Goods(it->title, host::Cost(it->id), host::Map())) t->paid = true; else refused = here[i].i, what = it->title + ": the company cannot pay for that"; }
    }
    host::ShopPaid() = 0; std::map<std::string, Cents> prices; for (const Seen& s : seen) if (s.id.empty()) prices[s.item] = host::Cost(s.item);
    c.See(host::Map(), &seen, prices);
    for (size_t k = 0; k < seen.size(); k++) if (seen[k].id.empty()) { refused = here[of[k]].i; gone_id = 0; what = seen[k].name + (seen[k].parks && c.Parked() >= c.Spaces() ? ": no space in the garage" : ": the company cannot pay for that"); } else { economy::Tag* t = TagOf(here[of[k]].m); t->asset = seen[k].id; t->paid = true; }
    if (refused >= 0) { for (const Here& h : here) if (h.i == refused && gone_id) Loads(site, h, nullptr); const bool gone = game::SendBack(site, refused, why, sizeof why); if (!what.empty()) ml->Toast(what.c_str()); if (!gone) ml->Log(MOD, "the game would not take away %s: %s", what.c_str(), why); if (gone && gone_id) record.Remove(gone_id); }     // one at a time: the numbers of the others may have moved
    if (c.Money() < had) ml->Toast(("Bought for " + Dollars(had - c.Money())).c_str());
    if (c.Money() != had || c.Fleet() != before) host::Changed();      // nothing else of the company changes in here
}
void Saved() {                                                    // only now has it truly arrived: before, a map left without saving would lose it
    Company& c = host::Company();
    for (const auto& [id, t] : host::Record().Tags()) if (const Asset* a = c.Find(t.asset); a && a->where == Where::road && a->to == host::Map()) { c.Arrive(a->id, nullptr); host::Changed(); }
}

// ---- arriving
// Room for what covers e (across from, to, along from, to), near `me` and at the start at least that far from it: level enough, inside the site, clear of machines, rocks and trees.
static std::vector<game::Trunk> trees;                             // round the place, looked up once for each delivery
struct Stand { double x, z, r; int i; uintptr_t m; }; static std::vector<Stand> stands; static std::vector<std::pair<double, double>> rocks;      // the machines and the loose rocks, once as well: a thousand places may be tried
static void LookRound(uintptr_t site) {
    stands.clear(); rocks.clear(); double p[3]; Pose r;
    for (size_t i = 0; i < game::Machines(site); i++) if (const uintptr_t m = game::Machine(site, i); m && game::Where(m, p)) stands.push_back({ p[0], p[2], std::clamp(game::Radius(site, i), 1.f, 9.f) + .3, (int)i, m });
    for (size_t i = 0; i < game::Rocks(site); i++) if (game::RockAt(site, i, &r)) rocks.push_back({ r.at[0], r.at[2] });
}
static float way_out = 0;                                          // m that stay free in front of it as well: for the truck that tows it, or to drive off
static bool Fits(uintptr_t site, const double me[3], const float e[4], int self, double x, double z, double t, double near_me, float* top, uintptr_t in = 0) {      // in: the machine it is laid in front of
    const double s = std::sin(t), c = std::cos(t); float lo = 1e9f, hi = -1e9f; const float len = std::max(e[1] - e[0], e[3] - e[2]);
    for (int q = 0; q < 45; q++) { const double a = e[0] + (e[1] - e[0]) * (q % 5) / 4, b = e[2] + (e[3] - e[2]) * (q / 5) / 8; const float g = game::Ground(site, (float)(x + a * c + b * s), (float)(z - a * s + b * c)); if (!std::isfinite(g)) return false; lo = std::fmin(lo, g); hi = std::fmax(hi, g); }
    if (hi - lo > .1f * len + .15f) return false;                 // a nose inside a slope is pushed through the ground
    auto Clear = [&](double px, double pz, double r) { const double dx = px - x, dz = pz - z, a = dx * c - dz * s, b = dx * s + dz * c; return std::hypot(a - std::clamp(a, (double)e[0], (double)e[1]), b - std::clamp(b, (double)e[2], (double)e[3])) > r; };
    if (!Clear(me[0], me[2], near_me)) return false;
    auto Out = [&](double px, double pz, double r) { const double dx = px - x, dz = pz - z, a = dx * c - dz * s, b = dx * s + dz * c; return std::hypot(a - std::clamp(a, (double)e[0], (double)e[1]), b - std::clamp(b, (double)e[2], (double)e[3] + way_out)) > r; };      // clear of that too
    for (const game::Trunk& k : trees) if (!Out(k.x, k.z, .7)) return false;
    for (const Stand& k : stands) if (k.i != self && k.m != in && !Out(k.x, k.z, k.r)) return false;
    const double reach = std::hypot(std::max(std::fabs(e[0]), std::fabs(e[1])), std::max(std::fabs(e[2]), std::fabs(e[3]))) + .6;
    for (const auto& [px, pz] : rocks) if ((px - x) * (px - x) + (pz - z) * (pz - z) < reach * reach && !Clear(px, pz, .5)) return false;
    *top = hi; return true;
}
static bool Room(uintptr_t site, const double me[3], const float cover[4], int self, double at[3], float* yaw, float start, const float* facing = nullptr) {      // facing: something one can lift, set down close by and that way first
    const float pad = facing ? .2f : .4f, half = facing ? .3f : 1, e[4] = { std::min(cover[0], -half) - pad, std::max(cover[1], half) + pad, std::min(cover[2], -half) - pad, std::max(cover[3], half) + pad };
    for (float away = start; away < start + 70; away += facing ? .7f : 3) for (int k = 0; k < 16; k++) for (int turn = 0; turn < 4; turn++) {
        const double way = facing ? *facing + (k % 2 ? 1 : -1) * ((k + 1) / 2) * .3927 : k * .3927, x = me[0] + away * std::sin(way), z = me[2] + away * std::cos(way), t = turn * .785398; float top;
        if (Fits(site, me, e, self, x, z, t, facing ? .9 : start == 0 ? 1.5 : 7, &top)) { at[0] = x; at[1] = top; at[2] = z; *yaw = (float)t; return true; }      // not over the player, nor over the camera behind
    }
    return false;
}
// What goes on a machine: straight ahead of that one and turned the same way, so that one only has to drive up to it.
static bool Ahead(uintptr_t site, uintptr_t in, const float cover[4], int self, double at[3], float* yaw) {
    double me[3]; float own[4], top; if (!in || !game::Where(in, me)) return false;
    size_t i = 0; while (i < game::Machines(site) && game::Machine(site, i) != in) i++;
    if (i >= game::Machines(site) || !game::Yaw(site, i, yaw) || !game::Footprint(site, i, own)) return false;
    const float e[4] = { cover[0] - .3f, cover[1] + .3f, cover[2] - .3f, cover[3] + .3f };
    for (float gap = 2; gap < 8; gap += .5f) { const double away = own[3] - cover[2] + gap, x = me[0] + away * std::sin(*yaw), z = me[2] + away * std::cos(*yaw); if (Fits(site, me, e, self, x, z, *yaw, 0, &top, in)) { at[0] = x; at[1] = top; at[2] = z; return true; } }
    return false;
}
static std::string Whereabouts(uintptr_t site, const double me[3], const double at[3]) {      // "4 m in front of you", as the camera looks
    const double far_ = std::hypot(at[0] - me[0], at[2] - me[2]); float y, look, down; char t[80]; const char* side = "from you";
    if (game::Look(site, &y, &look, &down)) { const double d = std::remainder(std::atan2(at[0] - me[0], at[2] - me[2]) + look + 3.14159265, 6.28318531); side = std::fabs(d) < .8 ? "in front of you" : std::fabs(d) > 2.35 ? "behind you" : d > 0 ? "to your left" : "to your right"; }
    snprintf(t, sizeof t, "%.0f m %s", far_, side); return t;
}
static std::string Carrier(const Asset& a) { Data d; std::string bad; const Table* t = !a.cargo.empty() && Parse(a.cargo, &d, &bad) ? d.One("on") : nullptr; return t ? t->Text("asset") : ""; }      // what it was hitched to when it left
static void SetDown(uintptr_t site, const double me[3], const Coming& next) {
    Company& c = host::Company(); const Asset* a = c.Find(next.asset); Asset piece; if (!a) { if (next.item.empty()) return; piece.item = next.item; piece.name = NameOf(next.item); a = &piece; }
    const catalog::Item* it = catalog::Find(a->item); const Cents fee = !it ? 0 : a == &piece ? host::Cost(it->id) : next.depot && !host::AtHome() ? catalog::Freight(*it) : 0;
    auto no = [&](const std::string& w) { if (a != &piece) failed.insert(a->id); ml->Toast((a->name + ": " + w).c_str()); ml->Log(MOD, "%s did not come: %s", a->item.c_str(), w.c_str()); };
    if (fee > c.Money()) { no("the company cannot pay " + Dollars(fee)); return; }
    if (it && Parks(*it) && game::Vehicles(site) >= MOST) { no("the site is full, with " + std::to_string(MOST) + " vehicles"); return; }
    const size_t had = game::Machines(site);
    double from[3] = { me[0], me[1], me[2] }; bool garage = false; if (host::AtHome() && next.depot) for (const Area& g : c.Areas()) if (!garage && g.kind == (a == &piece ? "yard" : "garage")) { from[0] = g.x; from[2] = g.z; garage = true; }
    const int i = game::Make(site, a->item.c_str()); const uintptr_t m = i < 0 ? 0 : game::Machine(site, (size_t)i); char why[128]; double at[3];
    if (!m) { no("the game will not make it here"); return; }
    if (game::Machines(site) > had + 1) {
        for (const Here& h : Standing(site)) if (h.i >= (int)had && h.i != i && !TagOf(h.m)) { economy::Tag* t = host::Record().Get(NewTag(h)); if (a == &piece) t->site = true; else t->with = a->id; }
    }
    float e[4] = {}, yaw = 0; const float r = std::clamp(game::Radius(site, (size_t)i), 2.f, 12.f); if (!game::Footprint(site, (size_t)i, e)) e[0] = e[2] = -r, e[1] = e[3] = r;
    float h_ = 0, look = 0, down = 0, front = 0; const bool small = a == &piece && it && it->kg > 0 && it->kg < 700 && !Parks(*it) && !garage && game::Look(site, &h_, &look, &down); if (small) front = -look - 3.1415927f;      // what the camera sees
    uintptr_t puller = 0; if (!next.depot) if (const std::string on = Carrier(*a); !on.empty()) for (const Here& k : Standing(site)) if (const economy::Tag* t = TagOf(k.m); t && t->asset == on) puller = k.m;
    way_out = 0; LookRound(site); trees = game::Trees(site, me, 95);
    if (garage) { const auto more = game::Trees(site, from, 95); trees.insert(trees.end(), more.begin(), more.end()); }
    const bool ahead = it && it->sort == catalog::Sort::attachment && Ahead(site, puller ? puller : ml->Controlled(site), e, i, at, &yaw);
    way_out = it && it->sort == catalog::Sort::trailer ? 11.f : it && Parks(*it) ? 4.f : 0.f;
    if (way_out > 0 && !ahead) { float turned; double there[3]; if (!Room(site, from, e, i, there, &turned, garage ? 0.f : 5.f)) way_out = 0; }      // no such place: then any will do
    if (!ahead && !(small && Room(site, me, e, i, at, &yaw, 1.8f, &front)) && (!Room(site, from, e, i, at, &yaw, garage ? 0.f : 5.f) && !Room(site, me, e, i, at, &yaw, 5))) { game::SendBack(site, i, why, sizeof why); no("no room near you"); return; }
    if (!game::Put(site, i, (float)at[0], (float)at[1] + .05f, (float)at[2], yaw)) { game::SendBack(site, i, why, sizeof why); no("no room near you"); return; }
    Here h{ m, i, a->item, { at[0], at[1], at[2] } }; economy::Tag* t = host::Record().Get(NewTag(h)); t->paid = true; if (a != &piece) t->asset = a->id;
    laid.push_back({ m, { at[0], at[1], at[2] }, ticks + 20, 6, yaw });
    ml->Log(MOD, "%s set down at %.2f %.2f %.2f turned %.0f, from %.2f %.2f, %d trees looked at, %.0f m free ahead", a->item.c_str(), at[0], at[1], at[2], yaw * 57.29578, from[0], from[2], (int)trees.size(), way_out);
    if (fee) { c.Charge((a == &piece ? "Bought " : "Delivery of ") + a->name, fee, host::Map()); host::Changed(); }
    const std::string place = " is here, " + (ahead ? puller ? "in front of the machine it was on" : "straight ahead of your machine" : Whereabouts(site, me, at));
    if (a == &piece) { ml->Toast((a->name + place).c_str()); return; }
    unload = {}; std::string bad;
    if (!a->cargo.empty()) {
        if (!Parse(a->cargo, &unload.cargo, &bad)) ml->Log(MOD, "cargo of %s: %s", a->id.c_str(), bad.c_str());
        if (const Table* n = unload.cargo.One("notes")) for (const auto& [k, v] : n->keys) t->notes[k] = n->Text(k);
        unload.machine = m; unload.when = ticks + 90;             // it has to stand before its load is put on it
    }
    ml->Toast((a->name + place).c_str());
}
static void Watch(uintptr_t site) {
    for (Set& s : laid) if (ticks >= s.when) {
        double p[3]; int i = -1; for (size_t k = 0; k < game::Machines(site); k++) if (game::Machine(site, k) == s.m) i = (int)k;
        if (i < 0 || !game::Where(s.m, p)) { s.tries = 0; continue; }
        if (p[1] < game::Ground(site, (float)p[0], (float)p[2]) - 1.5 && s.tries > 0) { game::Put(site, i, (float)s.at[0], (float)s.at[1] + 1.5f - .4f * (float)s.tries, (float)s.at[2], s.yaw); s.tries--; } else s.tries -= s.late++ > 12 ? 2 : 0;
        s.when = ticks + 20;
    }
    std::erase_if(laid, [](const Set& s) { return s.tries <= 0; });
}
static void Unload(uintptr_t site) {
    const auto here = Standing(site); const auto h = std::find_if(here.begin(), here.end(), [](const Here& k) { return k.m == unload.machine; }); Frame f;
    if (h == here.end() || !FrameOf(site, *h, &f)) { ml->Log(MOD, "a load was lost: its truck is gone"); unload = {}; return; }
    auto Spot = [&](const Table* t, double at[3]) { const double x = t->Number("x"), z = t->Number("z"); at[0] = h->at[0] + x * f.c + z * f.s; at[1] = h->at[1] + t->Number("y") + .02; at[2] = h->at[2] - x * f.s + z * f.c; };
    LayBeds(site, *h, unload.cargo); int lost = 0; double at[3];
    for (const Table* t : unload.cargo.All("loose")) { Spot(t, at); lost += !game::AddPiece(site, { (float)t->Number("w"), (float)t->Number("h"), (float)t->Number("l") }, (float)t->Number("kg"), at, (float)t->Number("yaw") + f.yaw); }
    for (const Table* t : unload.cargo.All("barrow")) {
        Spot(t, at); HandLoad l{}; snprintf(l.material, sizeof l.material, "%s", t->Text("material").c_str()); l.m3 = t->Number("m3"); l.age = t->Number("age"); l.set = (int)t->Number("set");
        const HandToolsApi* hand = host::HandTools(); const float yaw = (float)t->Number("yaw") + f.yaw; if (!hand) { lost++; continue; }
        if (!hand->AddBarrow(site, at, yaw, &l)) { if (hand->AddBarrow(site, at, yaw, nullptr)) ml->Toast(("There is no " + t->Text("material") + " on this map: the wheelbarrow came empty").c_str()); else lost++; }
    }
    api::Put(site, TruckOf(*h, f), unload.cargo);
    if (lost) { ml->Toast((std::to_string(lost) + (lost == 1 ? " thing" : " things") + " of the load could not be put back").c_str()); ml->Log(MOD, "%d things of the load of %s could not be put back", lost, h->item.c_str()); }
    unload = {};
}
void Tick(uintptr_t site, const double me[3]) {
    ticks++;
    if (ticks % 120 == 0) See(site);
    if (first) return; Watch(site);
    if (ticks % 60 == 15) host::Prepare(site);
    if (unload.machine && ticks >= unload.when) Unload(site);
    if (unload.machine || ticks % 60) return;
    if (coming.empty()) for (const Asset& a : host::Company().Fleet()) if (a.where == Where::road && a.to == host::Map() && !failed.count(a.id)) {
        bool here = false; for (const auto& [id, t] : host::Record().Tags()) here |= t.asset == a.id;
        if (const Asset* on = here ? nullptr : host::Company().Find(Carrier(a)); on && on->where == Where::road && on->to == a.to && !failed.count(on->id)) { bool there = false; for (const auto& [id, t] : host::Record().Tags()) there |= t.asset == on->id; if (!there) continue; }      // that one first
        if (!here) { coming.push_back({ a.id, false, "" }); break; }
    }
    if (!coming.empty()) { const Coming next = coming.front(); coming.erase(coming.begin()); SetDown(site, me, next); }
}

// ---- a machine that a contract leaves on its site
bool Leave(uintptr_t site, const std::string& item, double x, double z, float yaw) {
    const float g = game::Ground(site, (float)x, (float)z); if (!std::isfinite(g)) return false;
    const size_t had = game::Machines(site); const int i = game::Make(site, item.c_str()); const uintptr_t m = i < 0 ? 0 : game::Machine(site, (size_t)i); if (!m) return false;
    float e[4] = {}, hi = g; const bool known_size = game::Footprint(site, (size_t)i, e); const double ox = x, oz = z;
    auto Rise = [&](double px, double pz) {                       // the highest ground under it
        hi = -1e9f; for (int q = 0; q < 45; q++) { const double a = e[0] + (e[1] - e[0]) * (q % 5) / 4, b = e[2] + (e[3] - e[2]) * (q / 5) / 8; const float k = game::Ground(site, (float)(px + a * std::cos(yaw) + b * std::sin(yaw)), (float)(pz - a * std::sin(yaw) + b * std::cos(yaw))); if (!std::isfinite(k)) return false; hi = std::fmax(hi, k); } return true;
    };
    auto Room = [&](double px, double pz) {                       // nothing stands within its walls or against them: the map's own machines, or one somebody parked
        for (size_t k = 0; k < had; k++) { double q[3]; char n[96]; const uintptr_t o = game::Machine(site, k); if (!o || !game::Where(o, q) || !game::Name(o, n, sizeof n) || strstr(n, "walker") || strstr(n, "avatar")) continue; const double dx = q[0] - px, dz = q[2] - pz, u = dx * std::cos(yaw) - dz * std::sin(yaw), v = dx * std::sin(yaw) + dz * std::cos(yaw);
            if (std::hypot(std::max({ e[0] - u, u - e[1], 0. }), std::max({ e[2] - v, v - e[3], 0. })) < game::Radius(site, k) * .9 + .3) return false; } return Rise(px, pz);
    };
    if (known_size && !Room(x, z)) { bool found = false; for (int r = 2; r <= 24 && !found; r += 2) for (int k = 0; k < 16 && !found; k++) { const double px = ox + r * std::sin(k * .3927), pz = oz + r * std::cos(k * .3927); if (Room(px, pz)) x = px, z = pz, found = true; } if (!found) Rise(x, z); ml->Log(MOD, "%s: no room at %.0f %.0f, %s %.0f %.0f", item.c_str(), ox, oz, found ? "so it went to" : "nor anywhere near", x, z); }
    game::Put(site, i, (float)x, hi + .05f, (float)z, yaw);
    for (const Here& h : Standing(site)) if (h.i >= (int)had && !TagOf(h.m)) host::Record().Get(NewTag(h))->site = true;
    return true;
}
// ---- leaving
std::vector<std::string> Maps() {
    std::set<std::string> all = host::Company().maps; all.insert(host::Company().home);
    for (const Contract& c : host::Company().Contracts()) if (c.stage == Stage::offered || c.stage == Stage::active) all.insert(c.map);
    all.erase(host::Map()); all.erase(""); return { all.begin(), all.end() };
}
bool Send(uintptr_t site, const std::string& asset, const std::string& to, std::string* why) {
    Company& c = host::Company(); auto no = [&](const char* w) { *why = w; return false; };
    if (first || unload.machine) return no("Wait a moment");
    for (const Here& h : Standing(site)) {
        const economy::Tag* t = TagOf(h.m); if (!t || t->asset != asset) continue;
        if (ml->Controlled(site) == h.m) return no("Get out of it first");
        if (const Asset* a = c.Find(asset); a && a->where == Where::road) c.Arrive(asset, nullptr);              // came just now
        const Asset* own = c.Find(asset); const catalog::Item* it = own ? catalog::Find(own->item) : nullptr; const Cents fee = it && to != c.home ? catalog::Freight(*it) : 0;
        if (fee > c.Money()) { *why = "Taking it there costs " + Dollars(fee); return false; }
        if (!c.Depart(asset, to, "")) return no("It cannot leave");
        struct Hitched { Here h; Frame f; std::string asset; uint32_t tag; Data d; }; std::vector<Hitched> near_;      // the game takes away what is hitched to it as well: which that was shows afterwards
        for (const Here& k : Standing(site)) if (const economy::Tag* o = k.m == h.m ? nullptr : TagOf(k.m); o && !o->asset.empty() && std::hypot(k.at[0] - h.at[0], k.at[2] - h.at[2]) < 40) {
            Hitched n{ k, {}, o->asset, o->id, {} }; if (!FrameOf(site, k, &n.f)) continue; Table& notes = n.d.Add("notes"); for (const auto& [key, v] : o->notes) notes.Set(key, v); n.d.Add("on").Set("asset", asset); Beds(site, k, &n.d); near_.push_back(std::move(n));
        }
        const uint32_t tag = t->id; const std::string cargo = Cargo(site, h, *t); c.Load_(asset, cargo);
        if (!host::Write()) { Data back; std::string bad; c.Stay(asset); Parse(cargo, &back, &bad); unload.cargo = back; unload.machine = h.m; unload.when = ticks + 1; return no("The company could not be saved, so it stays"); }     // the company knows first: if the game ends here, the map's save still has it and it is taken off there
        char bad[128]; int now = -1; for (const Here& k : Standing(site)) if (k.m == h.m) now = k.i;
        if (now < 0 || !game::SendBack(site, now, bad, sizeof bad)) {
            Data back; std::string e; Parse(cargo, &back, &e); c.Stay(asset); host::Write(); unload.cargo = back; unload.machine = h.m; unload.when = ticks + 1;
            *why = *bad ? bad : "The game will not let it go"; return false;
        }
        if (fee) { c.Charge("Transport of " + c.Find(asset)->name, fee, to); host::Changed(); }
        known.erase(h.m); host::Record().Remove(tag);
        const std::vector<Here> left = Standing(site);
        for (Hitched& n : near_) if (std::none_of(left.begin(), left.end(), [&](const Here& k) { return k.m == n.h.m; })) {
            if (const Asset* a = c.Find(n.asset); a && a->where == Where::road) c.Arrive(n.asset, nullptr);
            if (!c.Depart(n.asset, to, "")) continue;             // then it is at the depot, as anything that is gone from a map
            Loads(site, n.h, n.f, &n.d); c.Load_(n.asset, Write(n.d)); known.erase(n.h.m); host::Record().Remove(n.tag); host::Changed();
        }
        return true;
    }
    return no("It is not on this map");
}
bool Home(uintptr_t site, const std::string& asset, std::string* why) {
    auto no = [&](const char* w) { *why = w; return false; }; char bad[128] = ""; Company& c = host::Company();
    if (first || unload.machine) return no("Wait a moment");
    for (const Here& h : Standing(site)) {
        const economy::Tag* t = TagOf(h.m); if (!t || t->asset != asset) continue;
        if (ml->Controlled(site) == h.m) return no("Get out of it first");
        const uint32_t tag = t->id; Data d; Frame f; Table& notes = d.Add("notes"); for (const auto& [key, v] : t->notes) notes.Set(key, v);
        if (FrameOf(site, h, &f)) api::Take(site, TruckOf(h, f), &d);      // what is loose stays here. What other mods have mounted on it goes along
        int now = -1; for (const Here& k : Standing(site)) if (k.m == h.m) now = k.i;
        if (now < 0 || !game::SendBack(site, now, bad, sizeof bad)) { unload.cargo = d; unload.machine = h.m; unload.when = ticks + 1; *why = *bad ? bad : "The game will not let it go"; return false; }
        known.erase(h.m); host::Record().Remove(tag); c.ToDepot(asset); c.Load_(asset, Write(d)); host::Changed(); return true;
    }
    return no("It is not on this map");
}
bool Bring(uintptr_t site, const std::string& asset, std::string* why) {
    const Asset* a = host::Company().Find(asset);
    if (!a || a->where != Where::depot || first) { *why = "It is not at the depot"; return false; }
    for (const Coming& k : coming) if (k.asset == asset) return true;
    if (const catalog::Item* i = catalog::Find(a->item)) {
        const Cents fee = host::AtHome() ? 0 : catalog::Freight(*i); if (fee > host::Company().Money()) { *why = "Its delivery costs " + Dollars(fee); return false; }
        if (Parks(*i) && game::Vehicles(site) >= MOST) { *why = "The site is full: " + std::to_string(MOST) + " vehicles is the most"; return false; }
    }
    failed.erase(asset); coming.push_back({ asset, true, "" }); return true;
}
bool Free(uintptr_t site, const std::string& asset) { const uintptr_t in = ml->Controlled(site); const economy::Tag* t = in ? TagOf(in) : nullptr; return !t || t->asset != asset; }
std::map<std::string, int> Theirs() {
    std::map<std::string, int> v; for (const auto& [id, t] : host::Record().Tags()) if (t.asset.empty() && t.with.empty() && !Goods(t.item)) v[NameOf(t.item)]++; return v;
}
std::string Refuse(uintptr_t site, const catalog::Item& i, bool hire, bool bring, const Deal& d) {
    const Company& c = host::Company(); const Cents price = hire ? 0 : d.price >= 0 ? d.price : host::Cost(i.id), fee = bring && !host::AtHome() ? catalog::Freight(i) : 0;
    if (!hire && Parks(i) && c.Parked() >= c.Spaces()) return "all " + std::to_string(c.Spaces()) + " spaces of the garage are taken. Mark a larger garage at your headquarters";
    if (hire && c.Money() < catalog::Hire(i) * 8) return "you need a day's hire in hand, " + Dollars(catalog::Hire(i) * 8);
    if (price > c.Money()) return "the company is " + Dollars(price - c.Money()) + " short";
    if (price + fee > c.Money()) return "there is no money left for its delivery, " + Dollars(fee);
    if (bring && Parks(i) && game::Vehicles(site) >= MOST) return "the site is full: " + std::to_string(MOST) + " vehicles is the most";
    return "";
}
bool Order(uintptr_t site, const catalog::Item& i, bool hire, bool bring, std::string* why, const Deal& d) {
    Company& c = host::Company(); if (*why = Refuse(site, i, hire, bring, d); !why->empty()) return false; if (!d.once.empty() && c.Did(d.once)) { *why = "It is sold"; return false; }
    if (i.sort == catalog::Sort::piece) { coming.push_back({ "", true, i.id }); return true; }
    const std::string id = c.NewId(i.id); const bool ok = hire ? c.Rent(id, i.id, i.title, catalog::Hire(i), 0, Parks(i)) : c.Buy(id, i.id, i.title, d.price >= 0 ? d.price : host::Cost(i.id), Parks(i), d.upkeep);
    if (!ok) { *why = "That did not go through"; return false; } if (!d.once.empty()) c.Once(d.once); host::Changed(); return !bring || Bring(site, id, why);
}
}
