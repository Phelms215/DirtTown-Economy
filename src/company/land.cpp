#include "land.h"
#include "company.h"
#include "web.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace economy {
// All of the balance is here, and none of it in the company's file
static constexpr double HECTARE = 8000, USUAL = 600000;            // dollars; m2 of a map nobody knows the size of
static constexpr double SHARE = .01, MOST = 4, PRIZED = 60;        // what part of the worth of its ore is paid for, up to so many times the land itself; dollars a t from which something is worth digging for. The game pays 40 for gravel and 50 for rock, and every map is full of those
static constexpr double LOW = .85, HIGH = 1.2, SWING = 40;         // the market, and the hours from one turn to the next
static constexpr double BUILT = .9;                                // of what its material costs
static constexpr double EVERY = 5, LEAST = .86, TOP = 1.08;        // hours from one bidder to the next, and what part of its worth they pay
static constexpr int SLOTS = 4;                                    // no bidder waits for longer than that many times EVERY

// ---- names of maps. One from the Workshop is "<number>/<name>"
static std::string Number(const std::string& m) { const size_t k = m.find('/'); return k == std::string::npos || !k || m.find_first_not_of("0123456789") != k ? "" : m.substr(0, k); }
static std::string Tail(const std::string& m) { return m.substr(m.rfind('/') + 1); }
bool SameLand(const std::string& a, const std::string& b) { if (a == b) return true; const std::string x = Number(a), y = Number(b); return x.empty() != y.empty() ? Tail(a) == Tail(b) : !x.empty() && x == y; }
std::string LandKey(const std::string& id, const std::string& guess, uint64_t workshop, bool alone, const Company& c) {
    const std::string n = Number(id), own = workshop ? std::to_string(workshop) : ""; if (!own.empty()) for (const Holding& l : c.estate.all) if (Number(l.map) == own) return l.map;
    if (own.empty()) return n.empty() ? id : guess; if (n == own) return id;
    return n.empty() && alone && (c.home == id || c.estate.Find(id)) ? id : own + "/" + guess;      // a home chosen by its title before anyone had been there
}
double M2Of(const std::string& s) {
    double v[2] = {}; int n = 0; size_t i = 0; const bool km = s.size() > 2 && s.compare(s.size() - 2, 2, "km") == 0; if (!km && (s.empty() || s.back() != 'm')) return 0;
    while (i < s.size()) {
        if (!(s[i] >= '0' && s[i] <= '9')) { i++; continue; } if (n == 2) return 0; double x = 0, part = 0;
        for (; i < s.size(); i++) { if (s[i] >= '0' && s[i] <= '9') { if (part > 0) { x += (s[i] - '0') * part; part /= 10; } else x = x * 10 + (s[i] - '0'); } else if ((s[i] == '.' || s[i] == ',') && part == 0 && i + 1 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '9') part = .1; else break; } v[n++] = x;
    }
    if (!n) return 0; const double m2 = v[0] * (n == 2 ? v[1] : v[0]) * (km ? 1e6 : 1); return m2 > 0 && m2 < 1e12 ? m2 : 0;
}
std::string SizeText(double m2) { char b[32]; const double ha = m2 / 10000; snprintf(b, sizeof b, ha < 9.95 ? "%.1f ha" : "%.0f ha", ha); return b; }

// ---- the list
static std::string Id(int deal, const char* what, const std::string& map) { return "land:" + std::to_string(deal) + ":" + what + ":" + map; }
int Estate::Next(const std::set<std::string>& done) const {
    int n = 0; for (const Holding& l : all) n = std::max(n, l.deal); n++;
    for (;; n++) { const std::string with = "land:" + std::to_string(n) + ":"; const auto i = done.lower_bound(with); if (i == done.end() || i->rfind(with, 0) != 0) return n; }
}
void Estate::Give(const std::string& map, double hour, std::set<std::string>* done) {
    if (map.empty() || Find(map)) return; Holding l; l.map = map; l.how = "founded"; l.at = hour; l.deal = Next(*done); done->insert(Id(l.deal, "home", map)); all.push_back(l);
}
bool Estate::Stands(const std::string& map, const Part& p) {
    Holding* l = Get(map); if (!l || !l->Mine() || p.id.empty() || !std::isfinite(p.n) || p.n < 0) return false;
    const auto i = std::find_if(l->parts.begin(), l->parts.end(), [&](const Part& o) { return o.by == p.by && o.id == p.id; });
    if (i == l->parts.end()) { if (p.n <= 0) return false; l->parts.push_back(p); return true; }
    if (p.n <= 0) { l->parts.erase(i); return true; } if (std::fabs(i->n - p.n) <= .002 * i->n && i->covers == p.covers) return false; *i = p; return true;
}
bool Estate::Stood(const std::string& map, const std::string& metric, double n) {
    Holding* l = Get(map); if (!l || !l->Mine() || metric.empty() || !std::isfinite(n) || n < 0) return false;
    for (const Part& p : l->parts) if (p.id == metric && (p.by == "was" || p.by == "count")) return false; l->parts.push_back({ "was", metric, "", n }); return true;
}
bool Estate::Arrive(const std::string& map, const std::string& guess, bool alone, std::set<std::string>* done) {
    if (map.empty() || Find(map)) return false; const std::string n = Number(map);
    for (Holding& l : all) if (n.empty() ? l.map == guess : Number(l.map) == n || (l.map == guess && alone)) { l.map = map; done->insert(Id(l.deal, "map", map)); return true; } return false;
}
void Estate::Save(Data* d) const {
    for (const Holding& l : all) {
        d->Add("land").Set("map", l.map).Set("how", l.how).Set("state", l.state).Set("deal", l.deal).Set("paid", (double)l.paid).Set("at", l.at).Set("got", (double)l.got).Set("left", l.left).Set("asked", l.asked).Set("asks", l.asks).Set("m2", l.m2);
        for (const Part& p : l.parts) d->Add("stands").Set("map", l.map).Set("by", p.by).Set("id", p.id).Set("n", p.n).Set("covers", p.covers);
    }
}
void Estate::Load(const Data& d) {
    all.clear(); auto Sane = [](double v, double most) { return std::isfinite(v) ? std::clamp(v, 0., most) : 0; };
    for (const Table* t : d.All("land")) {
        Holding l; l.map = t->Text("map"); if (l.map.empty() || Find(l.map)) continue; l.how = t->Text("how"); l.state = t->Text("state", "owned"); l.deal = (int)Sane(t->Number("deal"), 1e9); l.paid = std::llround(Sane(t->Number("paid"), 9e15)); l.got = std::llround(Sane(t->Number("got"), 9e15));
        l.at = Sane(t->Number("at"), 1e9); l.left = Sane(t->Number("left"), 1e9); l.asked = Sane(t->Number("asked"), 1e9); l.asks = (int)Sane(t->Number("asks"), 1e9); l.m2 = Sane(t->Number("m2"), 1e12); all.push_back(l);
    }
    for (const Table* t : d.All("stands")) if (Holding* l = Get(t->Text("map")); l && !t->Text("id").empty()) l->parts.push_back({ t->Text("by"), t->Text("id"), t->Text("covers"), Sane(t->Number("n"), 1e12) });
}
void Estate::Mend(const std::string& home, double hour, std::set<std::string>* done, const std::vector<Entry>& ledger) {
    if (!all.empty()) return; std::map<int, Holding> deals;
    for (auto i = done->lower_bound("land:"); i != done->end() && i->rfind("land:", 0) == 0; ++i) {
        int n = 0; size_t k = 5; while (k < i->size() && (*i)[k] >= '0' && (*i)[k] <= '9' && n < 100000000) n = n * 10 + ((*i)[k++] - '0'); const size_t cut = i->find(':', k + 1); if (!n || cut == std::string::npos || (*i)[k] != ':') continue;
        const std::string what = i->substr(k + 1, cut - k - 1), map = i->substr(cut + 1); if (map.empty()) continue; Holding& l = deals[n]; l.deal = n; const Entry* paid = nullptr; for (const Entry& e : ledger) if (e.id == *i) paid = &e;
        if (what == "map" || l.map.empty()) l.map = map;           // in the order of the letters, "map" comes after "buy" and "home", and "sold" last: that one has the name it had then
        if (what == "home") l.how = "founded"; if (what == "buy") { l.how = "bought"; if (paid) { l.paid = -paid->amount; l.at = paid->hour; } } if (what == "sold") { l.state = "sold"; if (paid) { l.got = paid->amount; l.left = paid->hour; } }
    }
    for (const auto& [n, l] : deals) if (Holding* had = Get(l.map)) *had = l; else all.push_back(l);      // the later deal counts
    if (all.empty()) Give(home, hour, done);
}

// ---- what it is worth
std::vector<Lode> InGround(const Company& c, const std::string& map) {
    std::vector<std::pair<double, Lode>> v; for (const auto& [id, g] : c.market.Goods()) if (const auto i = g.maps.find(map); i != g.maps.end() && g.price > 0) v.push_back({ g.price, { g.name, i->second, g.price >= PRIZED } });
    std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first > b.first; }); std::vector<Lode> out;
    for (auto& [price, f] : v) { const auto same = std::find_if(out.begin(), out.end(), [&](const Lode& o) { return o.name == f.name; }); if (same == out.end()) out.push_back(f); else same->tons += f.tons, same->prized |= f.prized; } return out;      // the game has some under two numbers
}
static std::string Place(const std::string& map) { const std::string n = Number(map); return "land/" + (n.empty() ? map : n); }      // so that a Workshop map keeps its market when it gets its real name
static double Going(const Company& c, const std::string& map, double hour) { return Drift(c.market.key, Place(map), hour, LOW, HIGH, SWING); }
static Cents Whole(double dollars) { return (Cents)std::llround(std::clamp(dollars, 0., 1e12) / 100) * 10000; }      // to $100
Worth ValueOf(const Company& c, const Web& w, const std::string& map, double m2, double hour) {
    const Holding* l = c.estate.Find(map); if (l && l->m2 > 0) m2 = l->m2; if (!(m2 > 0)) m2 = USUAL; Worth o; o.market = Going(c, map, hour); const double size = m2 / 10000 * HECTARE; double ore = 0, built = 0;
    for (const auto& [id, g] : c.market.Goods()) if (const auto i = g.maps.find(map); i != g.maps.end() && g.price >= PRIZED) ore += i->second * g.price;
    if (l) {
        std::string covered = " "; for (const Part& p : l->parts) if (p.by == "mod") { built += p.n; covered += p.covers + " "; }
        for (const Part& p : l->parts) if (p.by == "count" && covered.find(" " + p.id + " ") == std::string::npos) { double was = 0; for (const Part& q : l->parts) if (q.by == "was" && q.id == p.id) was = q.n; built += std::max(0., p.n - was) * w.Each(p.id); }
    }
    o.size = Whole(size * o.market); o.ground = Whole(std::min(ore * SHARE, size * MOST) * o.market); o.built = Whole(built * BUILT); o.all = std::max<Cents>(10000, o.size + o.ground + o.built); return o;
}
int LandTrend(const Company& c, const std::string& map) { const double a = Going(c, map, c.hour), b = Going(c, map, c.hour + 2 * DAY); return b > a * 1.02 ? 1 : b < a * .98 ? -1 : 0; }

// ---- deals
std::string Keeps(const Company& c, const std::string& map) {
    if (SameLand(c.home, map)) return "To sell this land, first move your headquarters to another map.";
    int n = 0; for (const Asset& a : c.Fleet()) n += (a.where == Where::map && SameLand(a.map, map)) || (a.where == Where::road && SameLand(a.to, map)); const Contract* k = nullptr; for (const Contract& x : c.Contracts()) if (!x.Supply() && x.stage == Stage::active && SameLand(x.map, map)) k = &x;
    const std::string machines = n == 1 ? "one of your machines has to leave" : std::to_string(n) + " of your machines have to leave", work = "the contract \"" + (k ? k->name : "") + "\" has to be finished or given up"; if (!n && !k) return "";
    return "Before you can hand it over, " + (n ? machines : "") + (n && k ? ", and " : "") + (k ? work : "") + ".";
}
bool BuyLand(Company& c, const Web& w, const std::string& map, double m2, std::string* why) {
    auto no = [&](const std::string& t) { if (why) *why = t; return false; }; if (!c.Founded() || map.empty()) return no("There is no such land"); if (c.estate.Owns(map)) return no("It is yours already");
    const Cents price = ValueOf(c, w, map, m2, c.hour).all; if (price > c.Money()) return no("The company is " + Dollars(price - c.Money()) + " short"); Holding* l = c.estate.Get(map); const int deal = c.estate.Next(c.Done());
    if (!c.Spend(Id(deal, "buy", map), price, "Bought land", map)) return no("That did not go through");
    if (!l) { c.estate.all.push_back({}); l = &c.estate.all.back(); l->map = map; } l->how = "bought"; l->state = "owned"; l->deal = deal; l->paid = price; l->at = c.hour; l->got = 0; l->left = 0; l->asked = 0; if (l->m2 <= 0) l->m2 = m2; return true;      // what stood there when it was sold is there still
}
bool Offer(Company& c, const std::string& map, std::string* why) {
    auto no = [&](const std::string& t) { if (why) *why = t; return false; }; Holding* l = c.estate.Get(map); if (!l || !l->Mine()) return no("It is not yours"); if (SameLand(c.home, map)) return no(Keeps(c, map)); if (l->state != "owned") return no("It is up for sale already");
    l->state = "for sale"; l->asked = c.hour; l->asks++; return true;
}
bool TakeOff(Company& c, const std::string& map) { Holding* l = c.estate.Get(map); if (!l || !l->ForSale()) return false; l->state = "owned"; return true; }
std::vector<Bidder> Bidders(const Company& c, const Web& w, const std::string& map, double hour) {
    static const char* const NAMES[] = { "Two Rivers Ranch", "Hollis Timber", "Stonebridge Homes", "Marta Keene", "Old Mill Partners", "Fairview Farms", "Gus Lindqvist", "Copper Creek Mining", "The Harlan Family", "Lowland Grazing Co-op", "Bram & Otis Storage", "Ridgeback Hunting Club" };
    std::vector<Bidder> v; const Holding* l = c.estate.Find(map); if (!l || !l->ForSale() || hour < l->asked) return v; const double since = std::floor((hour - l->asked) / EVERY);
    for (double k = std::max(0., since - SLOTS); k <= since; k++) {
        Dice d(Seed(c.market.key + "/" + Place(map) + "/" + std::to_string(l->deal) + "/" + std::to_string(l->asks), (uint64_t)k + 1)); Bidder b; b.no = (int)k + 1; b.from = l->asked + k * EVERY + .5 + (EVERY - 1) * d.One(); b.until = b.from + 6 + 9 * d.One(); b.name = NAMES[((size_t)k * 5 + (size_t)(Seed(Place(map), (uint64_t)l->asks) % std::size(NAMES))) % std::size(NAMES)];      // nobody twice at once
        const double part = LEAST + (TOP - LEAST) * d.One(); if (hour < b.from || hour >= b.until) continue; b.price = Whole((double)ValueOf(c, w, map, 0, b.from).all / 100 * part); v.push_back(b);
    }
    std::stable_sort(v.begin(), v.end(), [](const Bidder& a, const Bidder& b) { return a.price > b.price; }); return v;
}
bool SellLand(Company& c, const Web& w, const std::string& map, int bidder, std::string* why) {
    auto no = [&](const std::string& t) { if (why) *why = t; return false; }; Holding* l = c.estate.Get(map); if (!l || !l->ForSale()) return no("It is not for sale"); if (const std::string k = Keeps(c, map); !k.empty()) return no(k);
    for (const Bidder& b : Bidders(c, w, map, c.hour)) if (b.no == bidder) { c.Take(Id(l->deal, "sold", map), b.price, "Sold land", map); l->state = "sold"; l->got = b.price; l->left = c.hour; return true; } return no("That offer does not stand any more");
}
}
