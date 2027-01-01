#include "trade.h"
#include "web.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace economy {
std::string Spoken(const std::string& m) {
    static const std::pair<const char*, const char*> NAMES[] = { { "rusty_ore", "iron ore" }, { "blue_ore", "azurite" }, { "duff", "forest litter" }, { "moraine", "glacial till" }, { "roadmix", "road mix" } };
    std::string n = m; if (const size_t cut = n.rfind('_'); cut != std::string::npos && cut + 1 < n.size() && n.find_first_not_of("0123456789", cut + 1) == std::string::npos) n.resize(cut);      // the game numbers what looks a little different
    for (const auto& [id, name] : NAMES) if (n == id) return name; std::replace(n.begin(), n.end(), '_', ' '); return n;
}
std::string Figure(double n) { char s[40]; const double r = n < 9.95 ? std::round(n * 10) / 10 : std::round(n); snprintf(s, sizeof s, r == std::floor(r) ? "%.0f" : "%.1f", r); return s; }
std::string Amount(const Good& g, double n) { const std::string s = Figure(n); return s + " " + (s == "1" ? g.one : g.many); }

Good& Market::Know(const std::string& id, double price) {
    Good& g = goods[id]; if (g.id.empty()) { g.id = id; g.name = Spoken(id); } if (price >= 0 && std::isfinite(price)) g.price = price; return g;
}
void Market::Name(const std::string& id, const std::string& name, const std::string& one, const std::string& many) { Good& g = Know(id, -1); if (!name.empty()) g.name = name; if (!one.empty()) g.one = one; if (!many.empty()) g.many = many; }
bool Market::Lies(const std::string& map, const std::map<std::string, double>& tons) {
    bool news = false; for (auto& [id, g] : goods) if (!tons.count(id)) news |= g.maps.erase(map) != 0;
    for (const auto& [id, t] : tons) { double& had = Know(id, -1).maps[map]; if (std::fabs(had - t) > .02 * std::max(had, t)) { had = t; news = true; } } return news;
}
double Drift(const std::string& key, const std::string& id, double hour, double low, double high, double swing) {
    const double at = std::max(0., hour) / swing + (double)(Seed(key + id, 0) % 1000) / 1000, n = std::floor(at), f = at - n, s = f * f * (3 - 2 * f);      // not all goods turn in the same hour
    auto Knot = [&](double k) { Dice d(Seed(key + "/" + id, (uint64_t)k + 1)); return low + (high - low) * d.One(); }; return Knot(n) * (1 - s) + Knot(n + 1) * s;
}
double Market::Own(const std::string& id, double hour) const { return Drift(key, id, hour, LOW, HIGH, SWING); }
double Market::Left(const Good& g, double hour) const { return g.left * std::exp2(-std::max(0., hour - g.at) / HALF); }
double Market::Demand(const std::string& id, double hour) const {
    const Good* g = Find(id); const double own = g && g->fixed > 0 ? g->fixed : Own(id, hour); return own * std::exp(-(g ? Left(*g, hour) : 0));
}
Cents Market::Each(const std::string& id, double hour) const { const Good* g = Find(id); if (!g) return 0; const double full = g->price * Demand(id, hour); return (Cents)std::llround((g->top > 0 ? std::min(full, g->top) : full) * (1 - LESS) * 100); }
int Market::Trend(const std::string& id, double hour) const { const double a = Demand(id, hour), b = Demand(id, hour + 8); return b > a * 1.03 ? 1 : b < a * .97 ? -1 : 0; }
void Market::Sold(const std::string& id, double amount, double hour) {       // a buyer has only so much room, and only so much money
    if (!(amount > 0)) return; Good& g = Know(id, -1); g.left = std::min(.9, Left(g, hour) + (g.one == "t" ? amount / 2400 : 0) + amount * g.price / 240000); g.at = hour;
}
void Market::Set(const std::string& id, double demand, double hour) { Good& g = Know(id, -1); g.fixed = demand > 0 && std::isfinite(demand) ? std::clamp(demand, .1, 5.) : 0; g.left = 0; g.at = hour; }
void Market::Save(Data* d) const {
    if (next > 0) d->top.Set("next_buyer", next);
    for (const auto& [id, g] : goods) {
        d->Add("good").Set("id", id).Set("name", g.name).Set("one", g.one).Set("many", g.many).Set("price", g.price).Set("left", g.left).Set("at", g.at).Set("fixed", g.fixed).Set("top", g.top);
        for (const auto& [map, t] : g.maps) d->Add("ground").Set("good", id).Set("map", map).Set("tons", std::round(t));
    }
}
void Market::Load(const Data& d) {
    goods.clear(); next = d.top.Number("next_buyer"); auto Sane = [](double v, double most) { return std::isfinite(v) ? std::clamp(v, 0., most) : 0; };
    for (const Table* t : d.All("good")) { const std::string id = t->Text("id"); if (id.empty()) continue; Name(id, t->Text("name"), t->Text("one"), t->Text("many")); Good& g = goods[id]; g.price = Sane(t->Number("price"), 1e7); g.left = Sane(t->Number("left"), .9); g.at = Sane(t->Number("at"), 1e9); g.fixed = Sane(t->Number("fixed"), 5); g.top = Sane(t->Number("top"), 1e7); }
    for (const Table* t : d.All("ground")) if (const auto g = goods.find(t->Text("good")); g != goods.end() && !t->Text("map").empty()) g->second.maps[t->Text("map")] = Sane(t->Number("tons"), 1e12);
}
}
